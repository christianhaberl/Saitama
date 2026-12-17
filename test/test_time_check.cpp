// Saitama — TimeCheck unit tests (host-side, no Arduino)
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Build and run on a desktop (the second line tests the pre_build.py path):
//   c++ -std=c++14 test/test_time_check.cpp src/utils/TimeCheck.cpp -o /tmp/tc && /tmp/tc
//   c++ -std=c++14 -DOPS_BUILD_EPOCH=$(date +%s)UL test/test_time_check.cpp src/utils/TimeCheck.cpp -o /tmp/tc && /tmp/tc

#include "../src/utils/TimeCheck.h"
#include <cstdio>
#include <ctime>

using namespace ops::timecheck;

static int s_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

// Reference conversion through the C library (UTC, no TZ involved).
static uint32_t refEpoch(int y, int mo, int d, int h, int mi, int s)
{
    struct tm t = {};
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d;
    t.tm_hour = h; t.tm_min = mi; t.tm_sec = s;
    return (uint32_t)timegm(&t);
}

int main()
{
    // Known values
    CHECK(toEpoch(1970, 1, 1, 0, 0, 0) == 0);   // valid date, but 0 also means "rejected"
    CHECK(toEpoch(2026, 12, 17, 21, 52, 0) == 1797544320u);
    CHECK(toEpoch(2000, 2, 29, 12, 0, 0) == refEpoch(2000, 2, 29, 12, 0, 0));
    CHECK(toEpoch(2037, 12, 31, 23, 59, 59) == 2145916799u);

    // Matches timegm() over every day 1970-2037 at a few times of day
    int mismatches = 0;
    for (int y = 1970; y <= 2037; y++)
        for (int m = 1; m <= 12; m++)
            for (int d = 1; d <= 31; d++) {
                uint32_t e = toEpoch(y, m, d, 13, 7, 42);
                if (e == 0) continue;   // day beyond the month
                if (e != refEpoch(y, m, d, 13, 7, 42)) mismatches++;
            }
    CHECK(mismatches == 0);

    // What TinyGPS++ reports for empty RMC fields: 2000-00-00 00:00:00
    CHECK(toEpoch(2000, 0, 0, 0, 0, 0) == 0);
    CHECK(plausibleUtc(2000, 0, 0, 0, 0, 0) == 0);

    // Field ranges
    CHECK(toEpoch(2026, 13, 1, 0, 0, 0) == 0);
    CHECK(toEpoch(2026, 0, 1, 0, 0, 0) == 0);
    CHECK(toEpoch(2026, 4, 31, 0, 0, 0) == 0);    // April has 30 days
    CHECK(toEpoch(2026, 2, 29, 0, 0, 0) == 0);    // not a leap year
    CHECK(toEpoch(2028, 2, 29, 0, 0, 0) != 0);    // leap year
    CHECK(toEpoch(2100, 1, 1, 0, 0, 0) == 0);     // past MAX_YEAR
    CHECK(toEpoch(2026, 1, 1, 24, 0, 0) == 0);
    CHECK(toEpoch(2026, 1, 1, 0, 60, 0) == 0);
    CHECK(toEpoch(2026, 1, 1, 0, 0, 60) == 0);
    CHECK(toEpoch(2026, 1, 1, -1, 0, 0) == 0);
    CHECK(toEpoch(1969, 12, 31, 23, 59, 59) == 0);

    // Floor: nothing older than the floor, nothing past 2037
    const uint32_t floor2026 = toEpoch(2026, 12, 16, 0, 0, 0);
    CHECK(plausibleUtc(2026, 12, 17, 21, 52, 0, floor2026) == 1797544320u);
    CHECK(plausibleUtc(2026, 12, 15, 23, 59, 59, floor2026) == 0);
    CHECK(plausibleUtc(2019, 4, 7, 0, 0, 0, floor2026) == 0);    // GPS week rollover
    CHECK(plausibleUtc(2030, 6, 1, 0, 0, 0, floor2026) != 0);
    CHECK(plausibleEpoch(1797544320u, floor2026));
    CHECK(!plausibleEpoch(0, 0));
    CHECK(!plausibleEpoch(floor2026 - 1, floor2026));
    CHECK(plausibleEpoch(floor2026, floor2026));
    CHECK(!plausibleEpoch(2145916800u, floor2026));              // 2038-01-01

    // The build floor is one day before the build time, so a time taken
    // while this test runs (right after it was built) passes.
    const uint32_t bf = buildFloorEpoch();
    CHECK(bf >= toEpoch(2025, 1, 1, 0, 0, 0) - 86400u);
    CHECK(buildEpoch() - bf == 86400u);
    CHECK(plausibleEpoch((uint32_t)time(nullptr)));
    CHECK(!plausibleEpoch(bf - 1));
#ifdef OPS_BUILD_EPOCH
    CHECK(buildEpoch() == (uint32_t)OPS_BUILD_EPOCH);
#endif

    if (s_fail == 0) printf("All TimeCheck tests passed.\n");
    return s_fail ? 1 : 0;
}
