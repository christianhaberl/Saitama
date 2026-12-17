// Saitama — TimeZone unit tests (host-side, no Arduino)
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Build and run on a desktop (utcOffsetSec() then runs on glibc, not newlib):
//   c++ -std=c++14 test/test_time_zone.cpp src/utils/TimeZone.cpp -o /tmp/tz && /tmp/tz

#include "../src/utils/TimeZone.h"
#include <cstdio>
#include <cstring>
#include <ctime>

using namespace ops::tz;

static int s_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static time_t utc(int y, int mo, int d, int h, int mi, int s)
{
    struct tm t = {};
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d;
    t.tm_hour = h; t.tm_min = mi; t.tm_sec = s;
    return timegm(&t);
}

static bool stdOff(const char* rule, int32_t want)
{
    int32_t got = 12345;
    return parsePosix(rule, &got) && got == want;
}

int main()
{
    // Valid rules and their standard offsets (east of UTC)
    CHECK(stdOff("UTC0", 0));
    CHECK(stdOff("CET-1CEST,M3.5.0,M10.5.0/3", 3600));
    CHECK(stdOff("EST5EDT,M3.2.0,M11.1.0", -5 * 3600));
    CHECK(stdOff("CST6CDT,M3.2.0,M11.1.0", -6 * 3600));
    CHECK(stdOff("GMT0BST,M3.5.0/1,M10.5.0", 0));
    CHECK(stdOff("IST-5:30", 19800));
    CHECK(stdOff("<+0530>-5:30", 19800));
    CHECK(stdOff("<-03>3", -3 * 3600));
    CHECK(stdOff("NZST-12NZDT,M9.5.0,M4.1.0/3", 12 * 3600));
    CHECK(stdOff("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0", 37800));
    CHECK(stdOff("<-02>2<-01>,M3.5.0/-1,M10.5.0/0", -2 * 3600));   // negative transition time
    CHECK(stdOff("EST5EDT", -5 * 3600));                            // DST without a rule
    CHECK(stdOff("XXX3YYY,J60/2,300/2:30:15", -3 * 3600));          // Jn and n dates

    // Invalid
    CHECK(!parsePosix("", nullptr));
    CHECK(!parsePosix(nullptr, nullptr));
    CHECK(!parsePosix("Area/City", nullptr));       // a zone name, not a rule
    CHECK(!parsePosix("CET", nullptr));             // offset missing
    CHECK(!parsePosix("C-1", nullptr));             // name too short
    CHECK(!parsePosix("CET-25", nullptr));
    CHECK(!parsePosix("CET-1:60", nullptr));
    CHECK(!parsePosix("CET-1CEST,M13.5.0,M10.5.0", nullptr));
    CHECK(!parsePosix("CET-1CEST,M3.6.0,M10.5.0", nullptr));
    CHECK(!parsePosix("CET-1CEST,M3.5.7,M10.5.0", nullptr));
    CHECK(!parsePosix("CET-1CEST,M3.5.0", nullptr));
    CHECK(!parsePosix("CET-1CEST,J0,J365", nullptr));
    CHECK(!parsePosix("CET-1 ", nullptr));
    CHECK(!parsePosix("+60", nullptr));
    CHECK(!parsePosix("<+05-5", nullptr));
    char longRule[64];
    memset(longRule, 'A', sizeof(longRule));
    longRule[63] = '\0';
    CHECK(!parsePosix(longRule, nullptr));

    // Fixed offsets -> rules
    char buf[RULE_MAX];
    struct { int min; const char* rule; } fx[] = {
        { 0, "UTC0" }, { 60, "UTC-1" }, { 330, "UTC-5:30" }, { -210, "UTC+3:30" },
        { -720, "UTC+12" }, { 840, "UTC-14" }, { 345, "UTC-5:45" },
    };
    for (auto& f : fx) {
        fixedRule(f.min, buf, sizeof(buf));
        CHECK(strcmp(buf, f.rule) == 0);
        CHECK(stdOff(buf, f.min * 60));
    }

    // Typed offsets
    int m = 0;
    CHECK(parseOffset("+1", &m) && m == 60);
    CHECK(parseOffset("-3:30", &m) && m == -210);
    CHECK(parseOffset("5:45", &m) && m == 345);
    CHECK(parseOffset("+60", &m) && m == 60);
    CHECK(parseOffset("-210", &m) && m == -210);
    CHECK(parseOffset("0", &m) && m == 0);
    CHECK(parseOffset("+14", &m) && m == 840);
    CHECK(parseOffset("-12", &m) && m == -720);
    CHECK(!parseOffset("+845", &m));
    CHECK(!parseOffset("-13", &m));
    CHECK(!parseOffset("+1:20", &m));
    CHECK(!parseOffset("+5:7", &m));
    CHECK(!parseOffset("+7.5", &m));
    CHECK(!parseOffset("CET-1", &m));
    CHECK(!parseOffset("", &m));

    // Applied rules: offsets around the switch-overs (glibc here)
    CHECK(apply("CET-1CEST,M3.5.0,M10.5.0/3"));
    CHECK(utcOffsetSec(utc(2026, 1, 15, 12, 0, 0)) == 3600);
    CHECK(utcOffsetSec(utc(2026, 3, 29, 0, 59, 59)) == 3600);
    CHECK(utcOffsetSec(utc(2026, 3, 29, 1, 0, 0)) == 7200);
    CHECK(utcOffsetSec(utc(2026, 10, 25, 0, 59, 59)) == 7200);
    CHECK(utcOffsetSec(utc(2026, 10, 25, 1, 0, 0)) == 3600);
    CHECK(utcOffsetSec(utc(2026, 12, 31, 23, 30, 0)) == 3600);   // local date is next year

    CHECK(apply("CST6CDT,M3.2.0,M11.1.0"));
    CHECK(utcOffsetSec(utc(2026, 3, 8, 7, 59, 59)) == -6 * 3600);
    CHECK(utcOffsetSec(utc(2026, 3, 8, 8, 0, 0)) == -5 * 3600);
    CHECK(utcOffsetSec(utc(2026, 1, 1, 3, 0, 0)) == -6 * 3600);  // local date is previous year

    CHECK(apply("UTC-5:30"));
    CHECK(utcOffsetSec(utc(2026, 6, 1, 0, 0, 0)) == 19800);
    CHECK(apply("<+0530>-5:30"));
    CHECK(utcOffsetSec(utc(2026, 6, 1, 0, 0, 0)) == 19800);
    CHECK(apply("UTC0"));
    CHECK(utcOffsetSec(utc(2026, 6, 1, 0, 0, 0)) == 0);
    CHECK(!apply("Area/City"));

    if (s_fail == 0) printf("All TimeZone tests passed.\n");
    return s_fail ? 1 : 0;
}
