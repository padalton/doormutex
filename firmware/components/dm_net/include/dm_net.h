// Wi-Fi station, MQTT and SNTP.
//
// Wi-Fi runs with modem power save (the radio sleeps between beacons, the
// CPU in automatic light sleep); MQTT keeps a permanent connection so a
// new state reaches the light in about a second.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dm_config.h"
#include "dm_discovery.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    // A complete retained state document (chunked MQTT messages are
    // reassembled before the call).
    void (*on_state)(const char *json, size_t len);
    void (*on_hub_online)(bool online);
    // The e-ink bitmap from the hub, see dm_eink.h.
    void (*on_display)(const uint8_t *data, size_t len);
    void (*on_cmd)(const char *cmd, size_t len);
    // A new value for a setting (…/set/<key>); not called for an empty one.
    void (*on_set)(const char *key, const char *value, size_t len);
    // Wi-Fi and MQTT both up (true) or one of them lost (false).
    void (*on_link)(bool up);
} dm_net_callbacks_t;

// dm_net_init brings up netif, the event loop and the Wi-Fi driver (no
// connection yet).
esp_err_t dm_net_init(void);

// dm_net_has_credentials reports whether Wi-Fi credentials are stored.
bool dm_net_has_credentials(void);

// dm_net_try_wifi stores new credentials and connects; it blocks until an
// IP address arrives or timeout_ms passes (Improv provisioning).
esp_err_t dm_net_try_wifi(const char *ssid, const char *password, uint32_t timeout_ms);

// dm_net_start connects with the stored credentials and starts MQTT and
// SNTP. cfg and dev must stay valid.
esp_err_t dm_net_start(const dm_config_t *cfg, const dm_device_t *dev, const dm_net_callbacks_t *cb);

// dm_net_publish sends on a topic if MQTT is connected (QoS 1).
esp_err_t dm_net_publish(const char *topic, const char *payload, size_t len, bool retain);

bool dm_net_connected(void);

// dm_net_stop switches MQTT and Wi-Fi off, before deep sleep. goodbye: say
// "offline" on the light's own topic first, as its Last Will would – for a
// light that is gone until someone charges it. Without it the light leaves
// quietly and stays "online": asleep in away mode it is back in a moment.
void dm_net_stop(bool goodbye);

// Where the light was connected, kept across a sleep in away mode: with it
// the next connection goes straight to that access point and channel
// instead of scanning all of them, which is most of the time awake. Good
// for one attempt – if it fails, the light scans as usual.
typedef struct {
    bool valid;
    uint8_t channel;
    uint8_t bssid[6];
} dm_net_hint_t;

// dm_net_set_hint: before dm_net_start. dm_net_get_hint: false while not connected.
void dm_net_set_hint(const dm_net_hint_t *hint);
bool dm_net_get_hint(dm_net_hint_t *hint);

// dm_net_kick restarts the Wi-Fi connection – the connection watchdog's
// first remedy when the light stays offline although it keeps retrying.
void dm_net_kick(void);

// What the network layer knows about a missing connection.
typedef struct {
    bool associated; // with an access point
    bool ip;         // has an IP address
    bool mqtt;       // MQTT connected
    int wifi_reason; // last Wi-Fi disconnect reason (wifi_err_reason_t), 0 = none
    int sock_errno;  // last MQTT socket error, 0 = none
    char mqtt_error[40]; // last MQTT connection error (esp-tls error name or "connack N"), "" = none
} dm_net_diag_t;
void dm_net_diag(dm_net_diag_t *d);
int dm_net_rssi(void); // dBm, 0 if unknown
bool dm_net_clock_valid(void);

// dm_net_scan lists visible networks for Improv (ssid, rssi, open?).
typedef struct {
    char ssid[33];
    int8_t rssi;
    bool secured;
} dm_net_ap_t;
int dm_net_scan(dm_net_ap_t *out, int max);

#ifdef __cplusplus
}
#endif
