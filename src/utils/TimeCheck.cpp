// Saitama — TimeCheck.cpp
// Copyright 2026 Saitama — GPL-3.0-or-later

#include "TimeCheck.h"
#include <cstdio>
#include <cstring>

namespace ops {
namespace timecheck {

static bool _isLeap(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static int _daysInMonth(int y, int m)
{
    static const int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return (m == 2 && _isLeap(y)) ? 29 : kDays[m - 1];
}

// Days since 1970-01-01 of a proleptic Gregorian date (H. Hinnant's
// days_from_civil). Plain arithmetic: no mktime(), so no dependence on TZ.
static int32_t _daysFromCivil(int y, int m, int d)
{
    y -= (m <= 2) ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;                                   // [0, 399]
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;  // [0, 365]
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;           // [0, 146096]
    return (int32_t)era * 146097 + doe - 719468;
}

uint32_t toEpoch(int year, int month, int day, int hour, int minute, int second)
{
    if (year < 1970 || year > MAX_YEAR) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > _daysInMonth(year, month)) return 0;
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
        return 0;
    int32_t days = _daysFromCivil(year, month, day);
    return (uint32_t)days * 86400u + (uint32_t)(hour * 3600 + minute * 60 + second);
}

bool plausibleEpoch(uint32_t epoch, uint32_t floorEpoch)
{
    static const uint32_t kCeiling = toEpoch(MAX_YEAR, 12, 31, 23, 59, 59);
    return epoch != 0 && epoch >= floorEpoch && epoch <= kCeiling;
}

uint32_t plausibleUtc(int year, int month, int day, int hour, int minute, int second,
                      uint32_t floorEpoch)
{
    uint32_t e = toEpoch(year, month, day, hour, minute, second);
    return plausibleEpoch(e, floorEpoch) ? e : 0;
}

uint32_t buildFloorEpoch()
{
    static uint32_t s_floor = 0;
    if (s_floor) return s_floor;
    static const char* const kMonths[12] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    char mon[4] = {};
    int day = 0, year = 0, m = 0;
    if (sscanf(__DATE__, "%3s %d %d", mon, &day, &year) == 3) {
        for (int i = 0; i < 12; i++)
            if (strcmp(mon, kMonths[i]) == 0) { m = i + 1; break; }
    }
    uint32_t e = toEpoch(year, m, day, 0, 0, 0);
    // An unparsable __DATE__ must not switch the check off: fall back to
    // 2025-01-01, before any release of this firmware.
    s_floor = (e > 86400u) ? e - 86400u : toEpoch(2025, 1, 1, 0, 0, 0);
    return s_floor;
}

}  // namespace timecheck
}  // namespace ops
