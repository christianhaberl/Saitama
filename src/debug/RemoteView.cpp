// Saitama — RemoteView.cpp
// Copyright 2026 Saitama — GPL-3.0-or-later

#include "RemoteView.h"

#if defined(OPS_REMOTE_DEBUG) && OPS_REMOTE_DEBUG

#include "RemoteFrame.h"
#include "../hardware/Board.h"
#include "../ui/ScreenTerminal.h"
#include "../utils/Log.h"
#include "../utils/PsramAlloc.h"
#include <Arduino.h>
#include <lvgl.h>
#include <cstdlib>
#include <cstring>

namespace ops {
namespace remoteview {

static constexpr int      W         = OPS_SCREEN_W;
static constexpr int      H         = OPS_SCREEN_H;
static constexpr int      BAND_ROWS = 16;
static constexpr uint32_t SEND_TIMEOUT_MS = 3000;   // PC not reading: give the frame up

static rframe::BandState s_bands;
static lv_color_t*       s_screen = nullptr;   // W*H RGB565
static uint8_t*          s_top    = nullptr;   // W*H*3: top layer, RGB565 + alpha

static char    s_keys[64];
static uint8_t s_keyHead = 0, s_keyCount = 0;
static int16_t s_touchX = 0, s_touchY = 0;
static uint8_t s_touchReads = 0;   // >1: report pressed, 1: report the release

// Writes only what fits in the USB TX ring, so HWCDC::write() never waits;
// gives up when the PC has not taken anything for SEND_TIMEOUT_MS.
struct SerialSink {
    bool     ok = true;
    uint32_t lastProgress = millis();
    void write(const uint8_t* p, size_t n)
    {
        while (ok && n) {
            int room = Serial.availableForWrite();
            if (room <= 0) {
                if (millis() - lastProgress > SEND_TIMEOUT_MS) ok = false;
                else vTaskDelay(1);
                continue;
            }
            size_t w = Serial.write(p, n < (size_t)room ? n : (size_t)room);
            if (w) { p += w; n -= w; lastProgress = millis(); }
            else   vTaskDelay(1);
        }
    }
};

// Active screen plus the top layer (pop-ups, toasts) blended over it.
static bool _capture()
{
    const size_t px = (size_t)W * H;
    if (!s_screen) s_screen = (lv_color_t*)ops::psram::alloc(px * sizeof(lv_color_t));
    if (!s_screen) return false;
    lv_img_dsc_t dsc{};
    if (lv_snapshot_take_to_buf(lv_scr_act(), LV_IMG_CF_TRUE_COLOR, &dsc, s_screen,
                                px * sizeof(lv_color_t)) != LV_RES_OK)
        return false;

    lv_obj_t* top = lv_layer_top();
    if (!top || lv_obj_get_child_cnt(top) == 0) return true;
    const size_t topBytes = px * LV_IMG_PX_SIZE_ALPHA_BYTE;
    if (!s_top) s_top = (uint8_t*)ops::psram::alloc(topBytes);
    if (!s_top) return true;
    if (lv_snapshot_take_to_buf(top, LV_IMG_CF_TRUE_COLOR_ALPHA, &dsc, s_top, topBytes) != LV_RES_OK)
        return true;
    for (size_t i = 0; i < px; i++) {
        const uint8_t* t = s_top + i * LV_IMG_PX_SIZE_ALPHA_BYTE;
        uint8_t a = t[2];
        if (a == 0) continue;
        lv_color_t c;
        c.full = (uint16_t)(t[0] | (t[1] << 8));
        s_screen[i] = (a == 255) ? c : lv_color_mix(c, s_screen[i], a);
    }
    return true;
}

static void _sendFrame(bool full)
{
    if (!_capture()) {
        ui::ScreenTerminal::appendLine("rv: screen capture failed");
        return;
    }
    // Keep log lines out of the frame; a line from another task would only
    // cost this frame its CRC.
    bool logOn = ops::log::g_serialOn;
    ops::log::g_serialOn = false;
    SerialSink sink;
    rframe::encode((const uint16_t*)s_screen, W, H, BAND_ROWS, full, s_bands, sink);
    ops::log::g_serialOn = logOn;
    if (!sink.ok) s_bands.valid = false;   // the PC missed bands: next frame is full
}

static void _queueKey(char k)
{
    if (s_keyCount >= sizeof(s_keys)) return;
    s_keys[(s_keyHead + s_keyCount) % sizeof(s_keys)] = k;
    s_keyCount++;
}

bool pollKey(char& key)
{
    if (!s_keyCount) return false;
    key = s_keys[s_keyHead];
    s_keyHead = (uint8_t)((s_keyHead + 1) % sizeof(s_keys));
    s_keyCount--;
    return true;
}

bool pollTouch(int16_t& x, int16_t& y, bool& pressed)
{
    if (!s_touchReads) return false;
    x = s_touchX;
    y = s_touchY;
    pressed = s_touchReads > 1;
    s_touchReads--;
    return true;
}

static void _usage()
{
    ui::ScreenTerminal::appendLine("Usage: rv frame | rv full | rv key <code> | rv text <chars> |");
    ui::ScreenTerminal::appendLine("       rv ball up|down|left|right|click [n] | rv touch <x> <y>");
}

void command(const char* args)
{
    char sub[8] = {};
    const char* rest = "";
    const char* sp = strchr(args, ' ');
    size_t n = sp ? (size_t)(sp - args) : strlen(args);
    if (n >= sizeof(sub)) n = sizeof(sub) - 1;
    memcpy(sub, args, n);
    if (sp) { rest = sp + 1; while (*rest == ' ') rest++; }

    if (strcmp(sub, "frame") == 0 || strcmp(sub, "full") == 0) {
        _sendFrame(sub[1] == 'u');
    } else if (strcmp(sub, "key") == 0 && rest[0]) {
        long code = strtol(rest, nullptr, 10);
        if (code > 0 && code < 256) _queueKey((char)code);
    } else if (strcmp(sub, "text") == 0) {
        for (const char* c = rest; *c; c++) _queueKey(*c);
    } else if (strcmp(sub, "ball") == 0 && rest[0]) {
        const char* cnt = strchr(rest, ' ');
        int times = cnt ? atoi(cnt + 1) : 1;
        if (times < 1) times = 1;
        if (times > 50) times = 50;
        Board& b = Board::instance();
        if      (strncmp(rest, "up", 2) == 0)    b.addTrackballDelta(0, (int16_t)-times);
        else if (strncmp(rest, "down", 4) == 0)  b.addTrackballDelta(0, (int16_t)times);
        else if (strncmp(rest, "left", 4) == 0)  b.addTrackballDelta((int16_t)-times, 0);
        else if (strncmp(rest, "right", 5) == 0) b.addTrackballDelta((int16_t)times, 0);
        else if (strncmp(rest, "click", 5) == 0) b.signalTrackballPress();
        else _usage();
    } else if (strcmp(sub, "touch") == 0 && rest[0]) {
        char* end = nullptr;
        long x = strtol(rest, &end, 10);
        long y = end ? strtol(end, nullptr, 10) : -1;
        if (x < 0 || x >= W || y < 0 || y >= H) { _usage(); return; }
        s_touchX = (int16_t)x;
        s_touchY = (int16_t)y;
        s_touchReads = 3;   // two reads pressed, then the release
    } else {
        _usage();
    }
}

}  // namespace remoteview
}  // namespace ops

#endif
