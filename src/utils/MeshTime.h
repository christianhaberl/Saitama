// Saitama — MeshTime.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Clock from a trusted contact (Terminal: "set timesrc <name|hex>").
//
// Without a GPS fix the clock starts at the build time after every power-on
// and stays wrong. When a contact with a good clock (a companion on a
// mains-powered host, say) is set as the time source, the clock is taken
// from that contact's adverts and direct messages:
//   - only from that one public key, compared in full (32 bytes). Adverts
//     reach us only after MeshCore checked their Ed25519 signature, and a
//     DM only after its MAC checked out under our shared secret, so the
//     time can't be forged by another node;
//   - only a plausible time (ops::timecheck) that is newer than the last
//     one seen from the source, so a replayed or retried packet can't turn
//     the clock back to its old time;
//   - never while GPS has set the clock within GPS_PRIORITY_MS;
//   - forward by any step of FWD_STEP_MIN_S or more (a packet is always
//     older than the moment it arrives, so a clock behind it is slow), but
//     back only by BACK_STEP_MIN_S or more: flood hops and DM retries
//     delay a packet by seconds, sometimes about a minute.
// Channel messages never count: anyone with the channel key can send them
// under any name.

#pragma once

#include <cstdint>

namespace ops {
namespace meshtime {

static constexpr uint32_t GPS_PRIORITY_MS = 30UL * 60UL * 1000UL;
static constexpr int32_t  FWD_STEP_MIN_S  = 2;
static constexpr int32_t  BACK_STEP_MIN_S = 120;

enum class Via : uint8_t { Advert, Direct };

// Feed every verified advert (its timestamp) and every DM (its sender
// timestamp). Returns true when it set the clock.
bool offer(const uint8_t pubKey[32], const char* name, uint32_t senderTime, Via via);

// True when a time source is configured (config timeSrcKey not all zero).
bool configured();

struct Status {
    uint32_t lastSeenMs;    // millis() of the last fresh, plausible time from the source; 0 = none
    uint32_t lastSetMs;     // millis() when it last set the clock; 0 = never
    int32_t  lastStepS;     // the step applied then, in seconds
    Via      lastVia;
    bool     gpsPriority;   // GPS set the clock within GPS_PRIORITY_MS
};
Status status();

}  // namespace meshtime
}  // namespace ops
