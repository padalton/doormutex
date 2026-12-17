#include "dm_provision.h"

#include <stdio.h>
#include <string.h>

#include "dm_improv.h"
#include "dm_net.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char *TAG = "setup";
static const char *NS = "doormutex";

#define WIFI_TIMEOUT_MS 30000
#define MAX_APS 16

esp_err_t dm_settings_load(dm_config_t *c)
{
    dm_config_defaults(c);
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK; // never configured
    }
    ESP_RETURN_ON_ERROR(err, TAG, "nvs open");
    for (size_t i = 0; i < dm_config_key_count; i++) {
        char v[128];
        size_t len = sizeof(v);
        if (nvs_get_str(h, dm_config_nvs_keys[i], v, &len) == ESP_OK &&
            dm_config_set(c, dm_config_keys[i], v) != DM_CONFIG_OK) {
            ESP_LOGW(TAG, "ignoring stored %s", dm_config_keys[i]);
        }
    }
    nvs_close(h);
    return ESP_OK;
}

esp_err_t dm_settings_save(const dm_config_t *c)
{
    nvs_handle_t h;
    ESP_RETURN_ON_ERROR(nvs_open(NS, NVS_READWRITE, &h), TAG, "nvs open");
    esp_err_t err = ESP_OK;
    static dm_config_t def; // static: not on the caller's stack
    dm_config_defaults(&def);
    for (size_t i = 0; i < dm_config_key_count && err == ESP_OK; i++) {
        char v[128], d[128];
        dm_config_get(c, dm_config_keys[i], false, v, sizeof(v));
        dm_config_get(&def, dm_config_keys[i], false, d, sizeof(d));
        if (strcmp(v, d) == 0) {
            // Not kept: a value nobody chose follows the firmware's default,
            // also when a later version has a better one.
            err = nvs_erase_key(h, dm_config_nvs_keys[i]);
            if (err == ESP_ERR_NVS_NOT_FOUND) {
                err = ESP_OK;
            }
        } else {
            err = nvs_set_str(h, dm_config_nvs_keys[i], v);
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "save %s: %s", dm_config_keys[i], esp_err_to_name(err));
        }
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

esp_err_t dm_settings_erase(void)
{
    nvs_handle_t h;
    ESP_RETURN_ON_ERROR(nvs_open(NS, NVS_READWRITE, &h), TAG, "nvs open");
    esp_err_t err = nvs_erase_all(h);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

// ---- serial: Improv frames and console lines share the USB connection

static struct {
    dm_config_t *cfg;
    dm_serial_cfg_t sc;
    dm_improv_parser_t parser;
    char line[192];
    size_t line_len;
} s;

// The driver's transmit buffer takes 256 bytes; a longer write is dropped
// as a whole. So long texts go in pieces, each waiting for room.
static void out_bytes(const void *b, size_t n)
{
    const uint8_t *p = b;
    while (n > 0) {
        size_t chunk = n < 128 ? n : 128;
        if (usb_serial_jtag_write_bytes(p, chunk, pdMS_TO_TICKS(100)) <= 0) {
            return; // nobody reads: don't hold the console task up
        }
        p += chunk;
        n -= chunk;
    }
}

static void out(const char *text)
{
    out_bytes(text, strlen(text));
}

// An Improv frame goes out behind a line feed: ESP Web Tools takes a frame
// only at the start of a line, and what is on the wire before it may be half
// a log line – while nobody reads the port, the driver's buffer fills with
// log output and stops in the middle of one. Without the line feed the first
// answer after a connect was lost, and the dialog showed a new device.
// f[0] is left free by the callers for it.
static void improv_out(uint8_t *f, size_t len)
{
    if (len == 0) {
        return;
    }
    f[0] = '\n';
    // In one piece where it fits the driver's buffer, so that no log line of
    // another task lands inside the frame.
    if (len + 1 > 240 || usb_serial_jtag_write_bytes(f, len + 1, pdMS_TO_TICKS(100)) <= 0) {
        out_bytes(f, len + 1);
    }
}

static void improv_state(dm_improv_state_t st)
{
    uint8_t f[1 + 16];
    improv_out(f, dm_improv_build_state(st, f + 1, sizeof(f) - 1));
}

static void improv_error(dm_improv_error_t e)
{
    uint8_t f[1 + 16];
    improv_out(f, dm_improv_build_error(e, f + 1, sizeof(f) - 1));
}

static void improv_result(uint8_t cmd, const char *const *strs, size_t n)
{
    uint8_t f[1 + 300];
    improv_out(f, dm_improv_build_result(cmd, strs, n, f + 1, sizeof(f) - 1));
}

static dm_improv_state_t current_improv_state(void)
{
    return dm_net_has_credentials() && dm_net_rssi() != 0 ? DM_IMPROV_STATE_PROVISIONED : DM_IMPROV_STATE_READY;
}

static void handle_rpc(const dm_improv_frame_t *frame)
{
    dm_improv_rpc_t rpc;
    if (dm_improv_parse_rpc(frame, &rpc) != 0) {
        improv_error(DM_IMPROV_ERROR_INVALID_RPC);
        return;
    }
    switch (rpc.command) {
    case DM_IMPROV_CMD_WIFI_SETTINGS:
        improv_error(DM_IMPROV_ERROR_NONE);
        improv_state(DM_IMPROV_STATE_PROVISIONING);
        ESP_LOGI(TAG, "Improv: connecting to \"%s\"", rpc.ssid);
        if (dm_net_try_wifi(rpc.ssid, rpc.password, WIFI_TIMEOUT_MS) == ESP_OK) {
            improv_state(DM_IMPROV_STATE_PROVISIONED);
            // No device web page yet, so no "next URL" for ESP Web Tools.
            improv_result(DM_IMPROV_CMD_WIFI_SETTINGS, NULL, 0);
        } else {
            improv_error(DM_IMPROV_ERROR_UNABLE_TO_CONNECT);
            improv_state(DM_IMPROV_STATE_READY);
        }
        memset(&rpc, 0, sizeof(rpc)); // don't keep the password around
        break;
    case DM_IMPROV_CMD_GET_CURRENT_STATE: {
        dm_improv_state_t st = current_improv_state();
        improv_state(st);
        if (st == DM_IMPROV_STATE_PROVISIONED) {
            improv_result(DM_IMPROV_CMD_GET_CURRENT_STATE, NULL, 0);
        }
        break;
    }
    case DM_IMPROV_CMD_GET_DEVICE_INFO: {
        const char *info[] = {s.sc.product ? s.sc.product : "DoorMutex", s.sc.firmware, "ESP32-C6", s.sc.device_id};
        improv_result(DM_IMPROV_CMD_GET_DEVICE_INFO, info, 4);
        break;
    }
    case DM_IMPROV_CMD_GET_WIFI_NETWORKS: {
        static dm_net_ap_t aps[MAX_APS];
        int n = dm_net_scan(aps, MAX_APS);
        for (int i = 0; i < n; i++) {
            char rssi[8];
            snprintf(rssi, sizeof(rssi), "%d", aps[i].rssi);
            const char *row[] = {aps[i].ssid, rssi, aps[i].secured ? "YES" : "NO"};
            improv_result(DM_IMPROV_CMD_GET_WIFI_NETWORKS, row, 3);
        }
        improv_result(DM_IMPROV_CMD_GET_WIFI_NETWORKS, NULL, 0); // end of list
        break;
    }
    default:
        improv_error(DM_IMPROV_ERROR_UNKNOWN_RPC);
    }
}

static void print_settings(void)
{
    char buf[200], v[128];
    snprintf(buf, sizeof(buf), "device     %s\nfirmware   %s\nwifi       %s\n", s.sc.device_id, s.sc.firmware,
             dm_net_has_credentials() ? (dm_net_rssi() != 0 ? "connected" : "configured, not connected")
                                      : "not configured (use ESP Web Tools / Improv)");
    out(buf);
    if (s.sc.on_status) {
        char st[640];
        s.sc.on_status(st, sizeof(st));
        out(st);
    }
    for (size_t i = 0; i < dm_config_key_count; i++) {
        dm_config_get(s.cfg, dm_config_keys[i], true, v, sizeof(v));
        snprintf(buf, sizeof(buf), "%-16s %s\n", dm_config_keys[i], v);
        out(buf);
    }
}

static void handle_line(const char *line)
{
    dm_cmd_t cmd;
    dm_console_parse(line, &cmd);
    switch (cmd.kind) {
    case DM_CMD_NONE:
        return;
    case DM_CMD_HELP:
        out("commands:\n"
            "  show                 settings and status\n"
            "  set KEY VALUE        change a setting\n"
            "  restart              reboot\n"
            "  identify             cycle the lamps\n"
            "  lamps ryg|all|off    test: these lamps at full power for 5 min\n"
            "  lamps auto           end the test\n"
            "  eink                 test picture on the sign (again: inverted)\n"
            "  ota [VERSION|URL]    update the firmware (nothing: the latest release)\n"
            "  nap [SECONDS]        sleep now as in away mode, 20 s if not said\n"
            "  factory-reset        forget settings and Wi-Fi\n"
            "keys, after `restart`: mqtt_url mqtt_user mqtt_pass profile base_topic discovery_prefix ntp\n"
            "keys, at once (also in Home Assistant):\n"
            "  brightness           % in a lit room\n"
            "  brightness_dark      % of it that is left in the dark\n"
            "  level_red level_yellow level_green   % per lamp, to even out the colours\n"
            "  sensor_factor        light sensor reading x this = light in the room\n"
            "  away_poll            s between two looks while away; 0 = stay connected\n"
            "  cell_mah             capacity printed on the cell\n"
            "a key without a value goes back to its default\n");
        return;
    case DM_CMD_SHOW:
        print_settings();
        return;
    case DM_CMD_SET: {
        int r = dm_config_set(s.cfg, cmd.key, cmd.value);
        if (r == DM_CONFIG_UNKNOWN_KEY) {
            out("unknown key – try `help`\n");
        } else if (r == DM_CONFIG_INVALID) {
            out("invalid value\n");
        } else if (dm_settings_save(s.cfg) != ESP_OK) {
            out("could not save\n");
        } else if (dm_config_tunable(cmd.key) && s.sc.on_setting) {
            out("saved\n");
            s.sc.on_setting();
        } else {
            out("saved – `restart` to apply\n");
        }
        memset(&cmd, 0, sizeof(cmd));
        return;
    }
    case DM_CMD_RESTART:
        out("restarting\n");
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_restart();
        return;
    case DM_CMD_FACTORY_RESET:
        out("erasing settings and Wi-Fi, restarting\n");
        dm_settings_erase();
        esp_wifi_restore();
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_restart();
        return;
    case DM_CMD_IDENTIFY:
        if (s.sc.on_identify) {
            s.sc.on_identify();
        }
        return;
    case DM_CMD_LAMPS: {
        int mask = dm_lamps_parse(cmd.key);
        if (mask == DM_LAMPS_INVALID) {
            out("lamps: r, y, g in any combination, all, off or auto\n");
        } else if (s.sc.on_lamps) {
            s.sc.on_lamps(mask);
            out(mask == DM_LAMPS_AUTO ? "lamps back to normal\n" : "lamps at full power for 5 min – `lamps auto` ends it\n");
        }
        return;
    }
    case DM_CMD_EINK:
        if (s.sc.on_eink == NULL || !s.sc.on_eink()) {
            out("no e-ink panel configured\n");
        } else {
            out("test picture sent – `show` says how the panel took it\n");
        }
        return;
    case DM_CMD_OTA:
        if (s.sc.on_ota) {
            s.sc.on_ota(cmd.value);
            out("update requested – `show` says how it goes\n");
        }
        return;
    case DM_CMD_NAP: {
        int seconds = dm_nap_parse(cmd.key);
        const char *why = seconds < 0 ? "nap: 5 to 3600 seconds" : s.sc.on_nap ? s.sc.on_nap(seconds) : "not available";
        if (why != NULL) {
            out(why);
            out("\n");
        } else {
            out("going to sleep – the console is gone until the light wakes up\n");
        }
        return;
    }
    case DM_CMD_UNKNOWN:
        out("unknown command – try `help`\n");
        return;
    }
}

static void text_byte(char c)
{
    if (c == '\n' || c == '\r') {
        if (s.line_len > 0) {
            s.line[s.line_len] = '\0';
            handle_line(s.line);
            memset(s.line, 0, sizeof(s.line)); // may have held a password
        }
        s.line_len = 0;
    } else if (s.line_len < sizeof(s.line) - 1) {
        s.line[s.line_len++] = c;
    }
}

static void serial_task(void *arg)
{
    (void)arg;
    uint8_t buf[64];
    dm_improv_frame_t frame;
    for (;;) {
        int n = usb_serial_jtag_read_bytes(buf, sizeof(buf), portMAX_DELAY);
        for (int i = 0; i < n; i++) {
            dm_improv_feed_t r = dm_improv_feed(&s.parser, buf[i], &frame);
            switch (r.result) {
            case DM_IMPROV_FRAME:
                if (frame.type == DM_IMPROV_TYPE_RPC) {
                    handle_rpc(&frame);
                }
                break;
            case DM_IMPROV_TEXT:
                for (uint8_t k = 0; k < r.text_prefix; k++) {
                    text_byte("IMPROV"[k]);
                }
                if (r.byte_is_text) {
                    text_byte((char)buf[i]);
                }
                break;
            case DM_IMPROV_BAD_CHECKSUM:
                improv_error(DM_IMPROV_ERROR_INVALID_RPC);
                break;
            case DM_IMPROV_MORE:
                break;
            }
        }
    }
}

esp_err_t dm_serial_start(dm_config_t *cfg, const dm_serial_cfg_t *sc)
{
    s.cfg = cfg;
    s.sc = *sc;
    dm_improv_init(&s.parser);
    usb_serial_jtag_driver_config_t dc = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(usb_serial_jtag_driver_install(&dc), TAG, "usb serial driver");
    // Logs and printf now go through the driver too, so they don't fight
    // with Improv frames for the hardware FIFO.
    usb_serial_jtag_vfs_use_driver();
    // `show` needs about 4 kB: its texts and printf with floats.
    if (xTaskCreate(serial_task, "serial", 6144, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
