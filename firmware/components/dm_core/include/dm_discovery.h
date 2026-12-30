// The light's own MQTT topics, telemetry document and Home Assistant
// discovery. The hub announces one HA device per profile; each light
// announces itself as a second device with battery, charging, signal and
// firmware, plus buttons to identify and restart it.
//
// Topics (base = the hub's mqtt.base_topic, id = "doormutex-<mac>"):
//
//   <base>/device/<id>/telemetry   retained JSON, see dm_telemetry_t
//   <base>/device/<id>/online      "online"/"offline", retained; "offline" is the Last Will.
//                                  Asleep in away mode the light stays "online": it looks again soon
//   <base>/device/<id>/cmd         commands: identify | restart | ota [latest|<version>|<url>]
//   <base>/device/<id>/set/<key>   a new value for one of the settings of dm_config_tunable, e.g.
//                                  …/set/brightness 80. Home Assistant's number entities publish it
//                                  retained, so a light asleep in away mode finds it at its next look;
//                                  the light clears the retained message once it has the value
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dm_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char id[24];         // "doormutex-a1b2c3" (last three MAC bytes)
    const char *profile; // hub profile, e.g. "office"
    const char *base_topic;
    const char *discovery_prefix;
    const char *firmware; // version string
    const char *model;    // e.g. "ESP32-C6 traffic light"
    const char *board;    // what the firmware was built for, e.g. "pcb-v1"; NULL = not told
} dm_device_t;

// dm_device_id formats "doormutex-xxxxxx" from a MAC address.
void dm_device_id(const uint8_t mac[6], char *out, size_t cap);

typedef struct {
    char telemetry[96], online[96], cmd[96];
    char set[96]; // the settings' topics are below it: <set>/<key>
    char state[96], hub_online[96], display[96];
} dm_topics_t;

// dm_topics fills the light's own topics and the hub topics it subscribes to.
void dm_topics(const dm_device_t *dev, dm_topics_t *t);

// What the connection watchdog saw when it last restarted the chip – so the
// cause of an outage is visible in the telemetry afterwards, without USB.
typedef struct {
    uint32_t down_s;   // how long the connection had been down
    uint32_t restarts; // watchdog restarts in a row, this one included
    bool wifi;         // associated with an access point
    bool ip;           // had an IP address
    bool mqtt;         // MQTT connected (as far as the client knew)
    int wifi_reason;   // last Wi-Fi disconnect reason (wifi_err_reason_t), 0 = none
    int sock_errno;    // last MQTT socket error, 0 = none
    char mqtt_error[40]; // last MQTT connection error, e.g. "ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT"; "" = none
} dm_outage_t;

typedef struct {
    float battery_pct;   // < 0 = unknown (no fuel gauge)
    int battery_mv;      // <= 0 = unknown
    bool has_current;    // the fuel gauge measures the cell's current
    float current_ma;    // positive into the cell, valid if has_current
    bool has_gauge;      // the fuel gauge's inner values (MAX17055), attributes of the battery in HA
    int gauge_vf_pct, gauge_full_at_pct;                  // charge by the voltage; what it needs to count as full
    int gauge_rep_mah, gauge_full_mah, gauge_nominal_mah; // left; of what; the cell's as learned
    bool charging;
    bool charger_fault;  // the charger gave up on a safety timer
    bool usb;            // external power present
    int rssi;            // dBm, 0 = unknown
    bool has_lux;        // a light sensor answered
    float lux;           // ambient light, valid if has_lux
    const char *light;   // what the LEDs show
    const char *fault;   // failsafe reason, "none" if fine
    uint32_t uptime_s;
    const char *firmware;
    const char *reset;         // why the chip last started, e.g. "power_on", "net_watchdog"
    const dm_outage_t *outage; // set after a watchdog restart, else NULL
    const char *profile;       // the hub profile the light shows
    int eink_battery;          // the percentage drawn on the e-ink sign, < 0 = none
    uint32_t sleep_s;          // away mode: asleep for this long after this message; 0 = awake
    const char *ota;           // firmware update: "none", "downloading", "failed: …"; NULL = "none"
    const dm_config_t *settings; // the values of dm_config_tunable, as Home Assistant's numbers show them; NULL = none
} dm_telemetry_t;

// dm_telemetry_json writes the telemetry document; returns its length or
// 0 if it doesn't fit.
size_t dm_telemetry_json(const dm_telemetry_t *t, char *out, size_t cap);

// dm_discovery builds HA's device-based discovery message. Returns the
// payload length or 0 if out is too small.
size_t dm_discovery(const dm_device_t *dev, char *topic, size_t topic_cap, char *out, size_t cap);

#ifdef __cplusplus
}
#endif
