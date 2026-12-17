// Device settings (stored in NVS) and the text console that sets them
// over USB: one command per line, e.g.
//
//   set mqtt_url mqtt://broker.local:1883
//   set profile office
//   show
//   restart
//
// Wi-Fi credentials are not part of it – they come via Improv (ESP Web
// Tools) and are kept by the Wi-Fi driver itself.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char mqtt_url[128];        // mqtt://, mqtts://, ws:// or wss://
    char mqtt_user[64];
    char mqtt_pass[64];
    char profile[33];          // hub profile this light shows, e.g. "office"
    char base_topic[33];       // hub's mqtt.base_topic
    char discovery_prefix[33]; // Home Assistant discovery prefix
    char ntp[64];              // time server (for the `until` check)
    // What depends on where a light hangs, on its lenses and on its cell. These
    // can also be set over MQTT (dm_config_tunable) and apply at once.
    uint8_t brightness;         // 1…100 %, in a normally lit room
    uint8_t brightness_dark;    // 5…100 % of `brightness`: how far the light sensor may dim in the dark
    uint8_t level_red;          // 5…100 % per lamp, to even out the three colours
    uint8_t level_yellow;
    uint8_t level_green;
    uint16_t sensor_factor_x10; // 1…1000: light sensor reading × this / 10 = light in the room
                                // (a pinhole or a light guide in front of the sensor)
    uint16_t away_poll_s;       // away mode: asleep this long between two looks; 0 = stay connected
    uint16_t cell_mah;          // 500…10000: nominal capacity of the cell, for the fuel gauge
} dm_config_t;

// What a board ships with where it differs from the general defaults
// (brightness 100 %, half of it in the dark, lamps at 100 %, sensor factor 1,
// a 3000 mAh cell). A field that is 0 keeps the general default.
typedef struct {
    uint8_t brightness, brightness_dark;
    uint8_t level_red, level_yellow, level_green;
    uint16_t sensor_factor_x10;
    uint16_t cell_mah;
} dm_config_board_t;

// dm_config_board sets the board's defaults for dm_config_defaults and for
// resetting a key; NULL goes back to the general ones.
void dm_config_board(const dm_config_board_t *b);

void dm_config_defaults(dm_config_t *c);

// dm_config_set changes one key. An empty value resets it to its default.
#define DM_CONFIG_OK 0
#define DM_CONFIG_UNKNOWN_KEY -1
#define DM_CONFIG_INVALID -2
int dm_config_set(dm_config_t *c, const char *key, const char *value);

// dm_config_tunable reports whether a key may be set over MQTT: the values
// of the second half of dm_config_t, never the broker's address or login.
bool dm_config_tunable(const char *key);

// dm_config_set_remote is dm_config_set for a value that arrived over MQTT
// (a number entity in Home Assistant): tunable keys only, an empty value is
// ignored (DM_CONFIG_INVALID) rather than a reset, and an away_poll between
// 1 and the minimum becomes the minimum – a slider has no gap.
int dm_config_set_remote(dm_config_t *c, const char *key, const char *value);

// dm_config_ready reports whether everything needed to reach the hub is set.
bool dm_config_ready(const dm_config_t *c);

// Keys in a stable order (for NVS and `show`).
extern const char *const dm_config_keys[];
extern const size_t dm_config_key_count;
// The NVS key for each entry of dm_config_keys (NVS allows 15 characters).
extern const char *const dm_config_nvs_keys[];

// dm_config_get formats one value; secrets come out as "***" if mask is set.
int dm_config_get(const dm_config_t *c, const char *key, bool mask, char *out, size_t cap);

typedef enum {
    DM_CMD_NONE = 0, // empty line
    DM_CMD_HELP,
    DM_CMD_SHOW,
    DM_CMD_SET,
    DM_CMD_RESTART,
    DM_CMD_FACTORY_RESET,
    DM_CMD_IDENTIFY,
    DM_CMD_LAMPS, // lamps ryg|off|auto – key holds the argument
    DM_CMD_EINK,  // a test picture on the sign
    DM_CMD_OTA,   // ota [latest|VERSION|URL] – value holds the argument
    DM_CMD_NAP,   // nap [SECONDS] – sleep now as in away mode; key holds the argument
    DM_CMD_UNKNOWN,
} dm_cmd_kind_t;

typedef struct {
    dm_cmd_kind_t kind;
    char key[24];
    char value[128];
} dm_cmd_t;

// dm_console_parse parses one line (trailing CR/LF allowed).
void dm_console_parse(const char *line, dm_cmd_t *cmd);

// dm_lamps_parse reads the argument of `lamps`: any of the letters r, y, g
// (DM_LAMP_* bits), "all", "off" (0), or "auto"/empty to end the test.
#define DM_LAMPS_AUTO (-1)
#define DM_LAMPS_INVALID (-2)
int dm_lamps_parse(const char *arg);

// Away mode's interval between two looks: 0 (off) or this range, in seconds.
#define DM_AWAY_POLL_MIN 30
#define DM_AWAY_POLL_MAX 3600

// dm_nap_parse reads the argument of `nap`: seconds asleep (5…3600), the
// default without one, or -1 for anything else.
#define DM_NAP_DEFAULT_S 20
int dm_nap_parse(const char *arg);

#ifdef __cplusplus
}
#endif
