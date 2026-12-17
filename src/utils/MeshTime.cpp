// Saitama — MeshTime.cpp
// Copyright 2026 Saitama — GPL-3.0-or-later

#include "MeshTime.h"
#include "Config.h"
#include "Log.h"
#include "TimeCheck.h"
#include "../hardware/Board.h"
#include <Arduino.h>
#include <sys/time.h>
#include <time.h>
#include <cstring>

namespace ops {
namespace meshtime {

static uint32_t s_lastSrcTime = 0;   // newest sender time seen from the source (replay guard)
static uint32_t s_lastSeenMs  = 0;
static uint32_t s_lastSetMs   = 0;
static int32_t  s_lastStepS   = 0;
static Via      s_lastVia     = Via::Advert;
static uint8_t  s_key[32]     = {};  // the source the state above belongs to

// Forget the state of a previous source when another one is configured.
static void _followSource()
{
    const uint8_t* k = config::get().timeSrcKey;
    if (memcmp(s_key, k, sizeof(s_key)) == 0) return;
    memcpy(s_key, k, sizeof(s_key));
    s_lastSrcTime = 0;
    s_lastSeenMs  = 0;
    s_lastSetMs   = 0;
    s_lastStepS   = 0;
}

bool configured()
{
    const uint8_t* k = config::get().timeSrcKey;
    for (int i = 0; i < 32; i++) if (k[i]) return true;
    return false;
}

static bool _gpsPriority()
{
    uint32_t g = Board::instance().gpsLastSyncMs();
    return g != 0 && millis() - g < GPS_PRIORITY_MS;
}

bool offer(const uint8_t pubKey[32], const char* name, uint32_t senderTime, Via via)
{
    if (!pubKey || !configured()) return false;
    _followSource();
    if (memcmp(pubKey, s_key, sizeof(s_key)) != 0) return false;
    const char* via_s = (via == Via::Advert) ? "advert" : "DM";
    if (!name) name = "?";

    if (!timecheck::plausibleEpoch(senderTime)) {
        OPS_LOG("Clock", "Time source %s: implausible time %lu in %s, ignored",
                name, (unsigned long)senderTime, via_s);
        return false;
    }
    if (senderTime <= s_lastSrcTime) return false;   // replay, DM retry, or out of order
    s_lastSrcTime = senderTime;
    s_lastSeenMs  = millis() | 1;

    if (_gpsPriority()) return false;

    int64_t diff = (int64_t)senderTime - (int64_t)time(nullptr);
    if (diff < FWD_STEP_MIN_S && diff > -BACK_STEP_MIN_S) return false;   // close enough

    struct timeval tv = { (time_t)senderTime, 0 };
    settimeofday(&tv, nullptr);
    s_lastSetMs = millis() | 1;
    s_lastStepS = (int32_t)diff;
    s_lastVia   = via;

    time_t t = (time_t)senderTime;
    struct tm u;
    gmtime_r(&t, &u);
    OPS_LOG("Clock", "Set from %s (%s): %+ld s -> %04d-%02d-%02d %02d:%02d:%02d UTC",
            name, via_s, (long)diff, u.tm_year + 1900, u.tm_mon + 1, u.tm_mday,
            u.tm_hour, u.tm_min, u.tm_sec);
    return true;
}

Status status()
{
    _followSource();
    Status s;
    s.lastSeenMs  = s_lastSeenMs;
    s.lastSetMs   = s_lastSetMs;
    s.lastStepS   = s_lastStepS;
    s.lastVia     = s_lastVia;
    s.gpsPriority = _gpsPriority();
    return s;
}

}  // namespace meshtime
}  // namespace ops
