#!/usr/bin/env python3
# Saitama — remote view: the device screen live on a PC, keys and mouse back
# Copyright 2026 Saitama — GPL-3.0-or-later
"""Remote view for Saitama's debug build.

Flash a firmware built with `pio run -e t-deck-remote`, connect USB, then:

    python3 scripts/remote_view.py --port COM5            # window
    python3 scripts/remote_view.py --port /dev/ttyACM0 --shot screen.png

Window: the screen, a few frames a second (only changed bands travel).
Typing goes to the device as keys; arrows = trackball, F2 or the middle
mouse button = trackball click, wheel = trackball up/down, a left click =
a tap on the touchscreen; F12 saves a PNG. Device log lines go to stdout.

--shot saves one PNG and exits (for scripts and agents): exit status 0 on
success, 1 when no frame arrived.

The port is opened with DTR and RTS off: toggling them resets an ESP32-S3
over its USB-Serial/JTAG. (On Linux the driver may still pulse DTR when the
port opens; there `stty -F /dev/ttyACM0 -hupcl` once helps.)

Needs pyserial and Pillow; the window also needs Tk (tkinter).
Wire format: src/debug/RemoteFrame.h.
"""

import argparse
import queue
import struct
import sys
import threading
import time
import zlib

MAGIC = b"\x00\xffSRV1"
HEADER = struct.Struct("<HHHBBHI")   # width, height, bandRows, format, flags, bandCount, payloadLen
FORMAT_RGB565_LE = 1
FLAG_FULL = 0x01
MAX_SIDE = 2048


class FrameParser:
    """Splits the serial byte stream into frames and text.

    feed() returns a list of events: ("text", bytes) or
    ("frame", header dict, [(band_index, pixel bytes), ...]). A frame whose
    header is implausible or whose CRC fails is skipped; parsing resumes at
    the next magic, so interleaved log lines cost at most that frame."""

    def __init__(self):
        self.buf = bytearray()

    def feed(self, data):
        self.buf += data
        events = []
        while True:
            i = self.buf.find(MAGIC)
            if i < 0:
                keep = len(MAGIC) - 1          # a magic may be split across reads
                if len(self.buf) > keep:
                    events.append(("text", bytes(self.buf[:-keep])))
                    del self.buf[:-keep]
                return events
            if i > 0:
                events.append(("text", bytes(self.buf[:i])))
                del self.buf[:i]
            if len(self.buf) < len(MAGIC) + HEADER.size:
                return events
            w, h, rows, fmt, flags, count, plen = HEADER.unpack_from(self.buf, len(MAGIC))
            bands_max = (h + rows - 1) // rows if rows else 0
            if (not (0 < w <= MAX_SIDE and 0 < h <= MAX_SIDE and 0 < rows <= h) or fmt != FORMAT_RGB565_LE
                    or count > bands_max or plen > w * h * 2 + 2 * bands_max):
                del self.buf[:1]                # not a frame after all
                continue
            total = len(MAGIC) + HEADER.size + plen + 4
            if len(self.buf) < total:
                return events
            body = bytes(self.buf[len(MAGIC):total - 4])
            crc, = struct.unpack_from("<I", self.buf, total - 4)
            if zlib.crc32(body) & 0xFFFFFFFF != crc:
                del self.buf[:1]                # cut by log output: resync
                continue
            bands = self._bands(body[HEADER.size:], w, h, rows, count)
            if bands is None:
                del self.buf[:1]
                continue
            hdr = {"width": w, "height": h, "band_rows": rows, "full": bool(flags & FLAG_FULL)}
            events.append(("frame", hdr, bands))
            del self.buf[:total]

    @staticmethod
    def _bands(payload, w, h, rows, count):
        bands, at = [], 0
        for _ in range(count):
            if at + 2 > len(payload):
                return None
            idx, = struct.unpack_from("<H", payload, at)
            n = min(rows, h - idx * rows) * w * 2
            if n <= 0 or at + 2 + n > len(payload):
                return None
            bands.append((idx, payload[at + 2:at + 2 + n]))
            at += 2 + n
        return bands if at == len(payload) else None


class Screen:
    """The device screen as RGB565 little-endian bytes."""

    def __init__(self):
        self.width = self.height = 0
        self.pixels = bytearray()
        self.complete = False

    def apply(self, hdr, bands):
        if (hdr["width"], hdr["height"]) != (self.width, self.height):
            self.width, self.height = hdr["width"], hdr["height"]
            self.pixels = bytearray(self.width * self.height * 2)
            self.complete = False
        stride = hdr["band_rows"] * self.width * 2
        for idx, data in bands:
            self.pixels[idx * stride:idx * stride + len(data)] = data
        if hdr["full"]:
            self.complete = True

    def image(self):
        from PIL import Image
        return Image.frombytes("RGB", (self.width, self.height), bytes(self.pixels), "raw", "BGR;16")


def open_port(port):
    import serial
    s = serial.Serial()
    s.port = port
    s.baudrate = 115200          # ignored by USB CDC
    s.timeout = 0.05
    s.dtr = False                # set before open(): no reset
    s.rts = False
    s.open()
    return s


def send(ser, line):
    ser.write((line + "\n").encode("latin-1", "replace"))


def grab(ser, full, timeout, on_text=None):
    """Asks for one frame and waits for it. Returns (header, bands) or None."""
    parser = FrameParser()
    send(ser, "rv full" if full else "rv frame")
    end = time.time() + timeout
    while time.time() < end:
        data = ser.read(65536)
        if not data:
            continue
        for ev in parser.feed(data):
            if ev[0] == "text":
                if on_text:
                    on_text(ev[1])
            else:
                return ev[1], ev[2]
    return None


def shot(port, path, timeout):
    ser = open_port(port)
    try:
        got = grab(ser, True, timeout, on_text=lambda t: sys.stderr.write(t.decode("utf-8", "replace")))
    finally:
        ser.close()
    if not got:
        print("no frame from the device (is it the t-deck-remote build?)", file=sys.stderr)
        return 1
    screen = Screen()
    screen.apply(*got)
    screen.image().save(path)
    print(f"saved {path} ({screen.width}x{screen.height})")
    return 0


def window(port, scale, fps):
    import tkinter as tk
    from PIL import ImageTk

    ser = open_port(port)
    lock = threading.Lock()
    events = queue.Queue()
    stop = threading.Event()

    def reader():
        parser = FrameParser()
        while not stop.is_set():
            try:
                data = ser.read(65536)
            except Exception as e:      # port gone
                events.put(("error", str(e)))
                return
            for ev in parser.feed(data) if data else ():
                events.put(ev)

    def tx(line):
        with lock:
            send(ser, line)

    screen = Screen()
    root = tk.Tk()
    root.title(f"Saitama remote view - {port}")
    canvas = tk.Label(root, bg="black")
    canvas.pack()
    status = tk.Label(root, anchor="w", text="waiting for the device ...")
    status.pack(fill="x")
    state = {"waiting": False, "asked": 0.0, "photo": None, "frames": 0, "t0": time.time(), "full": True}

    def ask():
        now = time.time()
        if not state["waiting"] or now - state["asked"] > 3.0:
            if state["waiting"]:
                state["full"] = True    # an answer was lost: bands may be missing
            tx("rv full" if state["full"] else "rv frame")
            state["full"] = False
            state["waiting"], state["asked"] = True, now
        root.after(max(20, int(1000 / fps)), ask)

    def pump():
        try:
            while True:
                ev = events.get_nowait()
                if ev[0] == "text":
                    sys.stdout.write(ev[1].decode("utf-8", "replace"))
                    sys.stdout.flush()
                elif ev[0] == "error":
                    status.config(text="port error: " + ev[1])
                else:
                    state["waiting"] = False
                    if ev[2] or not screen.complete:
                        screen.apply(ev[1], ev[2])
                        img = screen.image().resize((screen.width * scale, screen.height * scale))
                        state["photo"] = ImageTk.PhotoImage(img)
                        canvas.config(image=state["photo"])
                    state["frames"] += 1
                    rate = state["frames"] / max(0.001, time.time() - state["t0"])
                    status.config(text=f"{screen.width}x{screen.height}  {rate:.1f} frames/s  "
                                       "arrows=trackball  F2=click  F12=PNG")
        except queue.Empty:
            pass
        root.after(15, pump)

    keys = {"Up": "rv ball up", "Down": "rv ball down", "Left": "rv ball left", "Right": "rv ball right",
            "F2": "rv ball click", "Return": "rv key 13", "KP_Enter": "rv key 13",
            "BackSpace": "rv key 8", "Escape": "rv key 27", "Tab": "rv key 9"}

    def on_key(e):
        if e.keysym == "F12":
            name = time.strftime("saitama-%Y%m%d-%H%M%S.png")
            screen.image().save(name)
            status.config(text=f"saved {name}")
        elif e.keysym in keys:
            tx(keys[e.keysym])
        elif e.char and 32 <= ord(e.char) <= 255:
            tx(f"rv key {ord(e.char)}")

    def on_click(e):
        tx(f"rv touch {min(screen.width - 1, e.x // scale)} {min(screen.height - 1, e.y // scale)}")

    def on_wheel(e):
        up = getattr(e, "delta", 0) > 0 or getattr(e, "num", 0) == 4
        tx("rv ball up" if up else "rv ball down")

    root.bind("<Key>", on_key)
    canvas.bind("<Button-1>", on_click)
    canvas.bind("<Button-2>", lambda e: tx("rv ball click"))
    canvas.bind("<MouseWheel>", on_wheel)
    canvas.bind("<Button-4>", on_wheel)
    canvas.bind("<Button-5>", on_wheel)

    threading.Thread(target=reader, daemon=True).start()
    root.after(50, ask)
    root.after(15, pump)
    try:
        root.mainloop()
    finally:
        stop.set()
        ser.close()


def main():
    ap = argparse.ArgumentParser(description="Saitama remote view (debug build t-deck-remote)")
    ap.add_argument("--port", required=True, help="serial port, e.g. COM5 or /dev/ttyACM0")
    ap.add_argument("--shot", metavar="PNG", help="save one screenshot and exit")
    ap.add_argument("--timeout", type=float, default=10.0, help="seconds to wait for --shot")
    ap.add_argument("--scale", type=int, default=2, help="window zoom (default 2)")
    ap.add_argument("--fps", type=float, default=5.0, help="frames asked for per second (default 5)")
    args = ap.parse_args()
    if args.shot:
        return shot(args.port, args.shot, args.timeout)
    window(args.port, max(1, args.scale), max(0.5, args.fps))
    return 0


if __name__ == "__main__":
    sys.exit(main())
