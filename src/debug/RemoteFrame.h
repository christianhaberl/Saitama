// Saitama — RemoteFrame.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Wire format of the remote-view debug build (OPS_REMOTE_DEBUG): the screen
// is sent over USB serial in horizontal bands, only the bands that changed
// since the previous frame. Header-only and free of Arduino, so
// test/test_remote_frame.cpp runs it on a desktop; scripts/remote_view.py is
// the receiving end.
//
// Frame (all integers little-endian):
//   magic    6 bytes  00 FF 'S' 'R' 'V' '1'   (log text never contains 00 FF)
//   header  14 bytes  u16 width, u16 height, u16 bandRows, u8 format
//                     (1 = RGB565 little-endian), u8 flags (bit 0 = all
//                     bands), u16 bandCount, u32 payloadLen
//   payload           bandCount x { u16 bandIndex, rows*width*2 pixel bytes }
//                     (the last band may have fewer rows)
//   crc32    4 bytes  CRC-32 (IEEE 802.3) over header and payload
// Log lines may arrive between frames; a frame cut by one fails its CRC and
// the receiver looks for the next magic.

#pragma once

#include <cstddef>
#include <cstdint>

namespace ops {
namespace rframe {

static constexpr uint8_t  MAGIC[6]    = { 0x00, 0xFF, 'S', 'R', 'V', '1' };
static constexpr size_t   HEADER_LEN  = 14;
static constexpr uint8_t  FORMAT_RGB565_LE = 1;
static constexpr uint8_t  FLAG_FULL   = 0x01;
static constexpr int      MAX_BANDS   = 32;

inline uint32_t crc32(uint32_t crc, const uint8_t* p, size_t n)
{
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

inline int bandCount(int height, int bandRows)
{
    return (height + bandRows - 1) / bandRows;
}

inline int bandRowsAt(int height, int bandRows, int index)
{
    int left = height - index * bandRows;
    return left < bandRows ? left : bandRows;
}

// CRCs of the bands as last sent, to find the ones that changed.
struct BandState {
    uint32_t crc[MAX_BANDS];
    bool     valid = false;
};

// Encodes one frame of `pixels` (width*height RGB565 values) into `sink`,
// which has write(const uint8_t*, size_t). Sends every band when `full` or
// when `state` is not valid yet, else only changed bands; updates `state`.
// Nothing changed still writes a frame, with no bands, so the receiver
// knows its request was answered. Returns the number of bands sent, or -1
// for unusable dimensions (height/bandRows over MAX_BANDS).
template <class Sink>
int encode(const uint16_t* pixels, int width, int height, int bandRows,
           bool full, BandState& state, Sink& sink)
{
    const int bands = bandCount(height, bandRows);
    if (bands > MAX_BANDS || bands <= 0 || width <= 0) return -1;
    full = full || !state.valid;

    bool send[MAX_BANDS];
    uint32_t crcNow[MAX_BANDS];
    int count = 0;
    uint32_t payloadLen = 0;
    for (int b = 0; b < bands; b++) {
        const uint8_t* p = (const uint8_t*)(pixels + (size_t)b * bandRows * width);
        size_t len = (size_t)bandRowsAt(height, bandRows, b) * width * 2;
        crcNow[b] = crc32(0, p, len);
        send[b] = full || crcNow[b] != state.crc[b];
        if (send[b]) { count++; payloadLen += 2 + (uint32_t)len; }
    }
    uint8_t hdr[HEADER_LEN];
    auto put16 = [&hdr](int at, uint32_t v) { hdr[at] = (uint8_t)v; hdr[at + 1] = (uint8_t)(v >> 8); };
    put16(0, (uint32_t)width);
    put16(2, (uint32_t)height);
    put16(4, (uint32_t)bandRows);
    hdr[6] = FORMAT_RGB565_LE;
    hdr[7] = full ? FLAG_FULL : 0;
    put16(8, (uint32_t)count);
    put16(10, payloadLen & 0xFFFF);
    put16(12, payloadLen >> 16);

    sink.write(MAGIC, sizeof(MAGIC));
    sink.write(hdr, sizeof(hdr));
    uint32_t crc = crc32(0, hdr, sizeof(hdr));
    for (int b = 0; b < bands; b++) {
        if (!send[b]) continue;
        uint8_t idx[2] = { (uint8_t)b, (uint8_t)(b >> 8) };
        const uint8_t* p = (const uint8_t*)(pixels + (size_t)b * bandRows * width);
        size_t len = (size_t)bandRowsAt(height, bandRows, b) * width * 2;
        sink.write(idx, 2);
        sink.write(p, len);
        crc = crc32(crc, idx, 2);
        crc = crc32(crc, p, len);
        state.crc[b] = crcNow[b];
    }
    uint8_t tail[4] = { (uint8_t)crc, (uint8_t)(crc >> 8), (uint8_t)(crc >> 16), (uint8_t)(crc >> 24) };
    sink.write(tail, 4);
    state.valid = true;
    return count;
}

}  // namespace rframe
}  // namespace ops
