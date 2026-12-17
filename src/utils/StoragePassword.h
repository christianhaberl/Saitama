// Saitama — StoragePassword.h
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Changes the storage password (ops::crypto) together with everything sealed
// under it. Settings > Storage Password and the terminal command
// "set storagepw" both go through change(), so they do exactly the same.

#pragma once

#include <cstdint>

namespace ops {
namespace storagepw {

enum class Result : uint8_t {
    Ok,
    NotReady,       // no storage key (crypto::init() failed)
    WrongCurrent,   // `current` is not the storage password
    TooShort,       // new one shorter than crypto::PASSWORD_MIN
    TooLong,        // new one longer than crypto::PASSWORD_MAX
    Unchanged,      // new one equals the current one
    SaveFailed,     // could not persist the new password; nothing changed
};

// The checks change() runs first, in the order Settings reports them.
Result validate(const char* current, const char* next);

// validate(), then: persist the new password, re-seal the remembered
// repeater passwords, rewrite settings.json (sealed channel PSKs) and the SD
// identity backup. `done`/`lost` (optional) count re-sealed repeater
// passwords and ones that could not be read and were forgotten.
Result change(const char* current, const char* next, int* done, int* lost);

}  // namespace storagepw
}  // namespace ops
