// Saitama — RemoteFrame unit tests (host-side, no Arduino)
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Build and run on a desktop; with a path it also writes a byte stream (log
// text, frames, a corrupted frame) that scripts/test_remote_view.py parses:
//   c++ -std=c++14 test/test_remote_frame.cpp -o /tmp/rf && /tmp/rf /tmp/rv_stream.bin

#include "../src/debug/RemoteFrame.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace ops::rframe;

static int s_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

struct VecSink {
    std::vector<uint8_t> v;
    void write(const uint8_t* p, size_t n) { v.insert(v.end(), p, p + n); }
};

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

// Checks magic, header and CRC; returns the band count, or -1.
static int checkFrame(const std::vector<uint8_t>& f, int w, int h, int rows)
{
    if (f.size() < sizeof(MAGIC) + HEADER_LEN + 4) return -1;
    if (memcmp(f.data(), MAGIC, sizeof(MAGIC)) != 0) return -1;
    const uint8_t* hdr = f.data() + sizeof(MAGIC);
    if (rd16(hdr) != w || rd16(hdr + 2) != h || rd16(hdr + 4) != rows || hdr[6] != FORMAT_RGB565_LE) return -1;
    uint32_t len = rd32(hdr + 10);
    if (f.size() != sizeof(MAGIC) + HEADER_LEN + len + 4) return -1;
    uint32_t crc = crc32(0, hdr, HEADER_LEN + len);
    if (crc != rd32(f.data() + f.size() - 4)) return -1;
    return rd16(hdr + 8);
}

int main(int argc, char** argv)
{
    // CRC-32 check value
    const uint8_t check[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    CHECK(crc32(0, check, sizeof(check)) == 0xCBF43926u);
    CHECK(bandCount(240, 16) == 15);
    CHECK(bandCount(135, 16) == 9);
    CHECK(bandRowsAt(135, 16, 8) == 7);

    const int W = 320, H = 240, R = 16;
    std::vector<uint16_t> px(W * H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) px[y * W + x] = (uint16_t)((x * 7) ^ (y * 13));

    BandState st;
    VecSink full;
    CHECK(encode(px.data(), W, H, R, false, st, full) == 15);        // first frame: all bands
    CHECK(checkFrame(full.v, W, H, R) == 15);
    CHECK(full.v.size() == 6 + 14 + 15 * (2 + R * W * 2) + 4);
    CHECK((full.v[6 + 7] & FLAG_FULL) != 0);

    VecSink same;
    CHECK(encode(px.data(), W, H, R, false, st, same) == 0);         // unchanged: empty frame
    CHECK(checkFrame(same.v, W, H, R) == 0);

    px[3 * R * W + 5] ^= 0xFFFF;                                     // one pixel in band 3
    VecSink delta;
    CHECK(encode(px.data(), W, H, R, false, st, delta) == 1);
    CHECK(checkFrame(delta.v, W, H, R) == 1);
    CHECK(rd16(delta.v.data() + 6 + 14) == 3);

    // Odd height: last band shorter (Cardputer 240x135)
    std::vector<uint16_t> small(240 * 135, 0x1234);
    BandState st2;
    VecSink s2;
    CHECK(encode(small.data(), 240, 135, R, true, st2, s2) == 9);
    CHECK(checkFrame(s2.v, 240, 135, R) == 9);
    CHECK(encode(small.data(), 240, 600, R, true, st2, s2) == -1);  // 38 bands > MAX_BANDS

    if (argc > 1) {
        // Stream: log text, full frame, text, corrupted copy of the delta,
        // the delta, an empty frame. The receiver must end with px.
        FILE* f = fopen(argv[1], "wb");
        if (!f) { printf("cannot write %s\n", argv[1]); return 1; }
        const char* t1 = "[OPS] Heap: internal free 12345\r\nOPS> ";
        const char* t2 = "\r\n> rv frame\r\n";
        std::vector<uint8_t> bad = delta.v;
        bad[40] ^= 0x55;
        fwrite(t1, 1, strlen(t1), f);
        fwrite(full.v.data(), 1, full.v.size(), f);
        fwrite(t2, 1, strlen(t2), f);
        fwrite(bad.data(), 1, bad.size(), f);
        fwrite(delta.v.data(), 1, delta.v.size(), f);
        fwrite(same.v.data(), 1, same.v.size(), f);
        fclose(f);
        // The expected final screen, raw RGB565 LE, for the Python test.
        std::string ref = std::string(argv[1]) + ".ref";
        f = fopen(ref.c_str(), "wb");
        fwrite(px.data(), 2, px.size(), f);
        fclose(f);
    }

    if (s_fail == 0) printf("All RemoteFrame tests passed.\n");
    return s_fail ? 1 : 0;
}
