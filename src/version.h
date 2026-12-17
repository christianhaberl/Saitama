#pragma once
// Saitama version — update before each release
#define OPS_VERSION_MAJOR 1
#define OPS_VERSION_MINOR 6
#define OPS_VERSION_PATCH 7
// Fork build (github.com/christianhaberl/Saitama): upstream 1.6.7 + habi patches.
#define OPS_VERSION_PRE   "habi.2-pre"
#define OPS_VERSION_STRING "1.6.7-habi.2-pre"

// Remote-view debug build (env t-deck-remote): the version says so on the
// splash, in Settings, in the boot log and to BLE apps. Keep in step with
// the line above; post_build.py reads the first OPS_VERSION_STRING.
#if defined(OPS_REMOTE_DEBUG) && OPS_REMOTE_DEBUG
#undef  OPS_VERSION_STRING
#define OPS_VERSION_STRING "1.6.7-habi.2-pre-remote"
#endif
