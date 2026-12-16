// Firmware update over the air: downloads an image over HTTPS into the
// other app slot and makes it the one to boot. The bootloader keeps the old
// firmware until the new one has proven itself (main.c confirms it with the
// hub's first state) and goes back to it otherwise.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// dm_update_init notes what the light runs and whether the last update was
// rolled back. board: what this firmware was built for – an image for
// another board is refused. on_change is called (from the update task)
// whenever the status changes; may be NULL.
void dm_update_init(const char *board, void (*on_change)(void));

// dm_update_start downloads from an https:// address in a task of its own.
// ESP_ERR_INVALID_STATE while another download runs.
esp_err_t dm_update_start(const char *url);

// dm_update_reject sets the status for a command that could not even
// start, e.g. "failed: not a version or an https address".
void dm_update_reject(const char *why);

bool dm_update_running(void);

// dm_update_installed: the new image is in place – restart to run it.
bool dm_update_installed(void);

// dm_update_status: "none", "downloading 0.5.0", "installed 0.5.0,
// restarting", "up to date (0.5.0)", "rolled back from 0.5.0", "failed: …".
void dm_update_status(char *out, size_t cap);

// dm_update_changes counts the status changes.
uint32_t dm_update_changes(void);

#ifdef __cplusplus
}
#endif
