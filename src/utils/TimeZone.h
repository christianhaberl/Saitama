// Saitama — TimeZone.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Local time through the C library: the zone is a POSIX TZ rule in the "TZ"
// environment variable (setenv + tzset), so localtime_r() and mktime() follow
// it everywhere, daylight saving included. A plain UTC offset (Settings >
// Timezone) becomes a fixed rule such as "UTC-1" (POSIX counts west as
// positive). No zone database: any zone is given by its rule ("std offset
// dst,start,end" - see wiki/Terminal-Commands.md); on Linux the last line of
// /usr/share/zoneinfo/<Area>/<City> is that zone's rule.
//
// parsePosix(), fixedRule() and parseOffset() are pure; test/test_time_zone.cpp
// runs them, and utcOffsetSec(), on a desktop.

#pragma once

#include <cstddef>
#include <cstdint>
#include <ctime>

namespace ops {
namespace tz {

static constexpr size_t RULE_MAX = 48;   // incl. the terminating NUL

// True when `rule` is a POSIX TZ string: std offset [dst [offset]
// [,start[/time],end[/time]]], names as 3+ letters or <...>, dates as Jn, n
// or Mm.w.d. Fills *stdOffsetSec (east of UTC positive) when not null.
bool parsePosix(const char* rule, int32_t* stdOffsetSec);

// The rule for a fixed offset east of UTC in minutes: 60 -> "UTC-1",
// 330 -> "UTC-5:30", -210 -> "UTC+3:30", 0 -> "UTC0".
void fixedRule(int minutes, char* out, size_t outLen);

// A typed UTC offset in minutes east: "+1", "-3:30", "5:45" are hours[:mm];
// a bare number above 14 is minutes ("+60", "-210"). Must be a multiple of
// 15 within -12:00..+14:00. False when it isn't an offset.
bool parseOffset(const char* text, int* minutes);

// Sets TZ and calls tzset(). False when the C library read a different
// standard offset than parsePosix() did (it then fell back to UTC).
bool apply(const char* rule);

// Local time minus UTC at `t`, in seconds, under the current TZ.
int32_t utcOffsetSec(time_t t);

}  // namespace tz
}  // namespace ops
