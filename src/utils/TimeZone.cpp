// Saitama — TimeZone.cpp
// Copyright 2026 Saitama — GPL-3.0-or-later

#include "TimeZone.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ops {
namespace tz {

// Name: 3+ letters, or <3+ of [A-Za-z0-9+-]>.
static bool _name(const char*& p)
{
    const char* s = p;
    if (*s == '<') {
        s++;
        const char* b = s;
        while (isalnum((unsigned char)*s) || *s == '+' || *s == '-') s++;
        if (*s != '>' || s - b < 3) return false;
        p = s + 1;
        return true;
    }
    while (isalpha((unsigned char)*s)) s++;
    if (s - p < 3) return false;
    p = s;
    return true;
}

// [+|-]hh[:mm[:ss]] with hh <= maxH; seconds east-negative as in POSIX.
static bool _hms(const char*& p, int maxH, int32_t* secs)
{
    const char* s = p;
    int sign = 1;
    if (*s == '+' || *s == '-') { if (*s == '-') sign = -1; s++; }
    if (!isdigit((unsigned char)*s)) return false;
    int h = 0, n = 0;
    while (isdigit((unsigned char)*s) && n < 3) { h = h * 10 + (*s - '0'); s++; n++; }
    if (isdigit((unsigned char)*s) || h > maxH) return false;
    int m = 0, sec = 0;
    for (int part = 0; part < 2 && *s == ':'; part++) {
        s++;
        if (!isdigit((unsigned char)s[0]) || !isdigit((unsigned char)s[1])) return false;
        int v = (s[0] - '0') * 10 + (s[1] - '0');
        if (v > 59) return false;
        if (part == 0) m = v; else sec = v;
        s += 2;
    }
    if (secs) *secs = sign * (h * 3600 + m * 60 + sec);
    p = s;
    return true;
}

static bool _num(const char*& p, int lo, int hi)
{
    if (!isdigit((unsigned char)*p)) return false;
    int v = 0, n = 0;
    while (isdigit((unsigned char)*p) && n < 4) { v = v * 10 + (*p - '0'); p++; n++; }
    return !isdigit((unsigned char)*p) && v >= lo && v <= hi;
}

// date[/time]: Jn (1-365), n (0-365) or Mm.w.d (m 1-12, w 1-5, d 0-6).
static bool _ruleDate(const char*& p)
{
    if (*p == 'J') {
        p++;
        if (!_num(p, 1, 365)) return false;
    } else if (*p == 'M') {
        p++;
        if (!_num(p, 1, 12) || *p++ != '.') return false;
        if (!_num(p, 1, 5)  || *p++ != '.') return false;
        if (!_num(p, 0, 6)) return false;
    } else if (!_num(p, 0, 365)) {
        return false;
    }
    if (*p == '/') {
        p++;
        if (!_hms(p, 167, nullptr)) return false;   // RFC 8536 allows -167..167 h
    }
    return true;
}

bool parsePosix(const char* rule, int32_t* stdOffsetSec)
{
    if (!rule || !*rule || strlen(rule) >= RULE_MAX) return false;
    const char* p = rule;
    int32_t off = 0;
    if (!_name(p) || !_hms(p, 24, &off)) return false;
    if (*p) {
        if (!_name(p)) return false;
        if (*p && *p != ',' && !_hms(p, 24, nullptr)) return false;
        if (*p == ',') {
            p++;
            if (!_ruleDate(p) || *p++ != ',' || !_ruleDate(p)) return false;
        }
        if (*p) return false;
    }
    if (stdOffsetSec) *stdOffsetSec = -off;
    return true;
}

void fixedRule(int minutes, char* out, size_t outLen)
{
    if (!out || outLen == 0) return;
    if (minutes == 0) { snprintf(out, outLen, "UTC0"); return; }
    int a = minutes < 0 ? -minutes : minutes;
    char sign = minutes > 0 ? '-' : '+';   // POSIX: west of UTC is positive
    if (a % 60) snprintf(out, outLen, "UTC%c%d:%02d", sign, a / 60, a % 60);
    else        snprintf(out, outLen, "UTC%c%d", sign, a / 60);
}

bool parseOffset(const char* text, int* minutes)
{
    if (!text) return false;
    const char* p = text;
    int sign = 1;
    if (*p == '+' || *p == '-') { if (*p == '-') sign = -1; p++; }
    if (!isdigit((unsigned char)*p)) return false;
    char* end = nullptr;
    long v = strtol(p, &end, 10);
    long m;
    if (*end == ':') {
        if (!isdigit((unsigned char)end[1]) || !isdigit((unsigned char)end[2]) || end[3]) return false;
        long mm = (end[1] - '0') * 10 + (end[2] - '0');
        if (mm > 59) return false;
        m = v * 60 + mm;
    } else if (*end == '\0') {
        m = (v <= 14) ? v * 60 : v;
    } else {
        return false;
    }
    m *= sign;
    if (m % 15 != 0 || m < -12 * 60 || m > 14 * 60) return false;
    if (minutes) *minutes = (int)m;
    return true;
}

bool apply(const char* rule)
{
    int32_t want = 0;
    if (!parsePosix(rule, &want)) return false;
    setenv("TZ", rule, 1);
    tzset();
    // Both libraries keep the standard offset in seconds west of UTC.
#if defined(_NEWLIB_VERSION)
    long west = _timezone;
#else
    long west = timezone;
#endif
    return -west == want;
}

int32_t utcOffsetSec(time_t t)
{
    struct tm lt, gt;
    localtime_r(&t, &lt);
    gmtime_r(&t, &gt);
    int32_t days = lt.tm_yday - gt.tm_yday;
    if (lt.tm_year != gt.tm_year) days = (lt.tm_year > gt.tm_year) ? 1 : -1;
    return days * 86400 + (lt.tm_hour - gt.tm_hour) * 3600
         + (lt.tm_min - gt.tm_min) * 60 + (lt.tm_sec - gt.tm_sec);
}

}  // namespace tz
}  // namespace ops
