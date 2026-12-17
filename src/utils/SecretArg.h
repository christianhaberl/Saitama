// Saitama — SecretArg.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Terminal commands whose arguments are secrets ("set storagepw ..."). The
// serial echo and the on-screen log (mirrored to USB serial) must not show
// them. Pure, header-only: test/test_secret_arg.cpp runs it on a desktop.

#pragma once

#include <cstring>

namespace ops {
namespace secretarg {

// Offset in `line` where the secret part starts — right after "storagepw",
// so a forgotten space can't leak it either — or -1 when `line` is not such
// a command. Matches as soon as "storagepw" is typed, so the serial console
// can echo '*' from there on. Accepts what the dispatcher accepts: leading
// spaces, an optional '/', and several spaces between the words.
inline int offset(const char* line)
{
    const char* p = line;
    while (*p == ' ') p++;
    if (*p == '/') p++;
    if (strncmp(p, "set ", 4) != 0) return -1;
    p += 4;
    while (*p == ' ') p++;
    if (strncmp(p, "storagepw", 9) != 0) return -1;
    return (int)(p + 9 - line);
}

}  // namespace secretarg
}  // namespace ops
