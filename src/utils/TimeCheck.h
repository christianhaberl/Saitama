// Saitama — TimeCheck.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Plausibility checks for a UTC time before it may set the system clock.
// Pure functions without Arduino: test/test_time_check.cpp runs them on a
// desktop.
//
// Why: a GPS receiver without a fix still sends RMC sentences. With empty
// date/time fields TinyGPS++ reports them as valid and decodes 2000-00-00
// 00:00:00, which then set the clock (seen on a T-Deck Plus indoors).

#pragma once

#include <cstdint>

namespace ops {
namespace timecheck {

// Latest year accepted: the firmware's time_t is 32 bits and rolls over in
// January 2038.
static constexpr int MAX_YEAR = 2037;

// When this firmware was built, as a UTC epoch: OPS_BUILD_EPOCH from
// pre_build.py. Without it (host tests, other build systems) __DATE__ and
// __TIME__, which are the build machine's local time read as UTC.
uint32_t buildEpoch();

// One day before buildEpoch(). A real time can't be older than the firmware;
// the spare day covers a build machine whose clock is a little ahead.
uint32_t buildFloorEpoch();

// Seconds since 1970-01-01 00:00:00 UTC for a calendar date and time, or 0
// when a field is out of range: month 1-12, day 1 to the length of that
// month, hour 0-23, minute 0-59, second 0-59, year 1970-MAX_YEAR.
uint32_t toEpoch(int year, int month, int day, int hour, int minute, int second);

// True when `epoch` lies between `floorEpoch` and the end of MAX_YEAR.
bool plausibleEpoch(uint32_t epoch, uint32_t floorEpoch);

// toEpoch() of a GPS date and time, or 0 when it is out of range or older
// than `floorEpoch`.
uint32_t plausibleUtc(int year, int month, int day, int hour, int minute, int second,
                      uint32_t floorEpoch);

// The same against buildFloorEpoch() — what the firmware uses.
inline bool plausibleEpoch(uint32_t epoch) { return plausibleEpoch(epoch, buildFloorEpoch()); }
inline uint32_t plausibleUtc(int year, int month, int day, int hour, int minute, int second)
{
    return plausibleUtc(year, month, day, hour, minute, second, buildFloorEpoch());
}

}  // namespace timecheck
}  // namespace ops
