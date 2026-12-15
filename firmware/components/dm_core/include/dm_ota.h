// Firmware update over the air: where the image comes from. The download
// itself is in components/dm_update.
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DM_OTA_OK 0
#define DM_OTA_ERR_ARG -1   // neither a version nor an https:// address
#define DM_OTA_ERR_SPACE -2 // the address does not fit

// The longest address the light takes. A release asset on GitHub answers
// with a redirect to a signed address of some 700 characters, which the
// HTTP client follows by itself – this is only what a command may carry.
#define DM_OTA_URL_MAX 256

// dm_ota_url turns the argument of the `ota` command into an address:
//
//   "" or "latest"   <releases>/latest/download/doormutex-firmware-<board>.bin
//   "0.5.0", "v0.5.0"  <releases>/download/v0.5.0/doormutex-firmware-<board>.bin
//   "https://…"      as it is
//
// releases is the project's release page, e.g.
// "https://github.com/padalton/doormutex/releases"; board the one this
// firmware was built for. Plain http:// is refused: an image that anyone on
// the way can swap is not worth a rollback.
int dm_ota_url(const char *releases, const char *board, const char *arg, char *out, size_t cap);

// dm_ota_board is the board in an image's project name ("doormutex-pcb-v1"
// → "pcb-v1"), or NULL if the name is not a DoorMutex image's.
const char *dm_ota_board(const char *project_name);

#ifdef __cplusplus
}
#endif
