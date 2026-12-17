#!/usr/bin/env python3
# Saitama — tests for remote_view.py (no device)
# Copyright 2026 Saitama — GPL-3.0-or-later
#
# Run: python3 scripts/test_remote_view.py
# With a stream written by test/test_remote_frame.cpp (C++ encoder), it is
# parsed too:
#   c++ -std=c++14 test/test_remote_frame.cpp -o /tmp/rf && /tmp/rf /tmp/rv_stream.bin
#   RV_STREAM=/tmp/rv_stream.bin python3 scripts/test_remote_view.py

import importlib.util
import os
import struct
import unittest
import zlib

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("remote_view", os.path.join(_here, "remote_view.py"))
rv = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(rv)


def make_frame(w, h, rows, bands, full=False):
    """bands: [(index, bytes)] -> one frame, as the firmware writes it."""
    payload = b"".join(struct.pack("<H", i) + d for i, d in bands)
    header = struct.pack("<HHHBBHI", w, h, rows, 1, 1 if full else 0, len(bands), len(payload))
    body = header + payload
    return rv.MAGIC + body + struct.pack("<I", zlib.crc32(body) & 0xFFFFFFFF)


W, H, R = 8, 5, 2      # 3 bands: 2 + 2 + 1 rows
BAND = [bytes([b]) * (min(R, H - b * R) * W * 2) for b in range(3)]


class Parser(unittest.TestCase):
    def frames(self, data, chunk=None):
        p = rv.FrameParser()
        out = []
        if chunk:
            for i in range(0, len(data), chunk):
                out += p.feed(data[i:i + chunk])
        else:
            out = p.feed(data)
        return out

    def test_full_frame_and_text(self):
        f = make_frame(W, H, R, list(enumerate(BAND)), full=True)
        ev = self.frames(b"log line\r\n" + f + b"OPS> ")
        kinds = [e[0] for e in ev]
        self.assertEqual(kinds[:2], ["text", "frame"])
        hdr, bands = ev[1][1], ev[1][2]
        self.assertTrue(hdr["full"])
        self.assertEqual([i for i, _ in bands], [0, 1, 2])
        self.assertEqual(len(bands[2][1]), 1 * W * 2)       # short last band
        self.assertIn(b"log line", b"".join(e[1] for e in ev if e[0] == "text"))

    def test_byte_by_byte(self):
        f = make_frame(W, H, R, [(1, BAND[1])])
        ev = self.frames(b"xx" + f + b"yy", chunk=1)
        self.assertEqual([e[0] for e in ev].count("frame"), 1)

    def test_corrupt_frame_is_skipped_then_resync(self):
        good = make_frame(W, H, R, [(0, BAND[0])])
        bad = bytearray(good)
        bad[25] ^= 0xFF                                     # inside the payload
        ev = self.frames(bytes(bad) + b"\r\n[OPS] text\r\n" + good)
        frames = [e for e in ev if e[0] == "frame"]
        self.assertEqual(len(frames), 1)

    def test_log_line_inside_a_frame(self):
        f = make_frame(W, H, R, [(0, BAND[0])])
        cut = f[:30] + b"[OPS] Mesh: Peer\r\n" + f[30:]
        ev = self.frames(cut + f)
        self.assertEqual([e[0] for e in ev].count("frame"), 1)

    def test_empty_frame_means_unchanged(self):
        ev = self.frames(make_frame(W, H, R, []))
        self.assertEqual(ev[0][0], "frame")
        self.assertEqual(ev[0][2], [])

    def test_magic_split_across_reads(self):
        f = make_frame(W, H, R, [(2, BAND[2])])
        p = rv.FrameParser()
        ev = p.feed(b"abc" + f[:3]) + p.feed(f[3:])
        self.assertEqual([e[0] for e in ev].count("frame"), 1)


class ScreenModel(unittest.TestCase):
    def test_rgb565_colours(self):
        s = rv.Screen()
        red, green, blue = 0xF800, 0x07E0, 0x001F
        row = struct.pack("<HHH", red, green, blue) + b"\x00\x00" * 5
        hdr = {"width": 8, "height": 1, "band_rows": 1, "full": True}
        s.apply(hdr, [(0, row)])
        img = s.image()
        self.assertEqual(img.getpixel((0, 0)), (255, 0, 0))
        self.assertEqual(img.getpixel((1, 0)), (0, 255, 0))
        self.assertEqual(img.getpixel((2, 0)), (0, 0, 255))
        self.assertTrue(s.complete)


class FakeSerial:
    def __init__(self, data):
        self.data, self.sent = data, b""

    def write(self, b):
        self.sent += b

    def read(self, n):
        out, self.data = self.data[:4096], self.data[4096:]
        return out


class Grab(unittest.TestCase):
    def test_grab_asks_and_returns_first_frame(self):
        f = make_frame(W, H, R, list(enumerate(BAND)), full=True)
        ser = FakeSerial(b"\r\n> rv full\r\n" + f)
        got = rv.grab(ser, True, 2.0)
        self.assertEqual(ser.sent, b"rv full\n")
        self.assertIsNotNone(got)
        self.assertTrue(got[0]["full"])


@unittest.skipUnless(os.environ.get("RV_STREAM"), "set RV_STREAM to a stream from test_remote_frame")
class CxxStream(unittest.TestCase):
    def test_stream_from_the_firmware_encoder(self):
        path = os.environ["RV_STREAM"]
        with open(path, "rb") as f:
            data = f.read()
        with open(path + ".ref", "rb") as f:
            ref = f.read()
        ev = rv.FrameParser().feed(data)
        frames = [e for e in ev if e[0] == "frame"]
        self.assertEqual(len(frames), 3)      # full, delta (the corrupt copy is dropped), empty
        self.assertEqual([len(f[2]) for f in frames], [15, 1, 0])
        s = rv.Screen()
        for f in frames:
            s.apply(f[1], f[2])
        self.assertEqual(bytes(s.pixels), ref)


if __name__ == "__main__":
    unittest.main()
