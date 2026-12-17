// Saitama — StoragePassword.cpp
// Copyright 2026 Saitama — GPL-3.0-or-later

#include "StoragePassword.h"
#include "Crypto.h"
#include "Config.h"
#include "Repeaters.h"
#include "Log.h"
#include "../mesh/MeshService.h"
#include <cstring>

namespace ops {
namespace storagepw {

Result validate(const char* cur, const char* nw)
{
    if (!cur) cur = "";
    if (!nw)  nw  = "";
    if (!crypto::ready())                     return Result::NotReady;
    if (!crypto::matchesStoragePassword(cur)) return Result::WrongCurrent;
    size_t nlen = strlen(nw);
    if (nlen < crypto::PASSWORD_MIN)          return Result::TooShort;
    if (nlen > crypto::PASSWORD_MAX)          return Result::TooLong;
    if (strcmp(nw, cur) == 0)                 return Result::Unchanged;
    return Result::Ok;
}

Result change(const char* cur, const char* nw, int* outDone, int* outLost)
{
    Result r = validate(cur, nw);
    if (r != Result::Ok) return r;

    if (!crypto::beginRekey(cur, nw)) return Result::SaveFailed;
    // beginRekey() has already persisted the new password, so this pass must
    // run and endRekey() must be reached on every path from here.
    int lost = 0;
    int done = repeaters::rekeyAdminPasswords(&lost);
    crypto::endRekey();
    // Channel PSKs in settings.json are sealed with it as well.
    config::save();
    // The SD identity backup is sealed with the storage password too.
    MeshService::instance().rewriteIdentityBackup();

    OPS_LOG("Settings", "Storage password changed: %d re-encrypted, %d lost", done, lost);
    if (outDone) *outDone = done;
    if (outLost) *outLost = lost;
    return Result::Ok;
}

}  // namespace storagepw
}  // namespace ops
