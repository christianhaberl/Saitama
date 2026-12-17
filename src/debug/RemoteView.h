// Saitama — RemoteView.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Remote view for development: the screen over USB serial, keys, trackball
// and touch from a PC (scripts/remote_view.py). Only in the debug build
// `pio run -e t-deck-remote` (-DOPS_REMOTE_DEBUG=1); the normal builds
// contain none of it. Terminal command "rv", see command().

#pragma once

#if defined(OPS_REMOTE_DEBUG) && OPS_REMOTE_DEBUG

#include <cstdint>

namespace ops {
namespace remoteview {

// "rv frame" | "rv full" | "rv key <code>" | "rv text <chars>" |
// "rv ball up|down|left|right|click [n]" | "rv touch <x> <y>"
void command(const char* args);

// Injected input, read by UIScreen where it reads the real devices.
bool pollKey(char& key);
bool pollTouch(int16_t& x, int16_t& y, bool& pressed);

}  // namespace remoteview
}  // namespace ops

#endif
