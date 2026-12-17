// Setup over USB: settings in NVS, and one serial task that speaks both
// Improv (ESP Web Tools hands over Wi-Fi) and a small text console
// (MQTT broker, profile, brightness – see dm_config.h).
#pragma once

#include <stdbool.h>
#include "dm_config.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// NVS namespace "doormutex"; missing keys keep their defaults.
esp_err_t dm_settings_load(dm_config_t *c);
esp_err_t dm_settings_save(const dm_config_t *c);
esp_err_t dm_settings_erase(void);

typedef struct {
    const char *device_id; // "doormutex-a1b2c3", shown to ESP Web Tools
    const char *firmware;  // version
    // What ESP Web Tools is told this firmware is called. The flasher page's
    // manifest carries the same name per board ("DoorMutex (pcb-v1)"): only
    // then the dialog offers an update that keeps the settings, and a
    // button for another board offers a new installation instead.
    const char *product;
    void (*on_identify)(void);
    // on_lamps runs `lamps`: a DM_LAMP_* mask, or DM_LAMPS_AUTO; may be NULL.
    void (*on_lamps)(int mask);
    // on_eink runs `eink`: a test picture on the sign; false if there is no
    // panel to draw on. May be NULL.
    bool (*on_eink)(void);
    // on_ota runs `ota`: the argument as typed ("" = the latest release); may be NULL.
    void (*on_ota)(const char *arg);
    // on_nap runs `nap`: sleep for so many seconds as in away mode. Returns
    // NULL if the light goes to sleep, or why not. May be NULL.
    const char *(*on_nap)(int seconds);
    // on_status writes live values (sensors, panel) for `show`; may be NULL.
    void (*on_status)(char *out, size_t cap);
    // on_setting: `set` changed and saved one of the settings that apply at
    // once (dm_config_tunable). May be NULL – then they wait for a restart too.
    void (*on_setting)(void);
} dm_serial_cfg_t;

// dm_serial_start installs the USB-Serial/JTAG driver (logs keep flowing
// through it) and starts the serial task. cfg is edited in place by the
// console and saved to NVS; brightness and its kin apply at once, the way
// to the broker and the profile after `restart`.
esp_err_t dm_serial_start(dm_config_t *cfg, const dm_serial_cfg_t *sc);

#ifdef __cplusplus
}
#endif
