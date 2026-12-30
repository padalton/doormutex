// doormutex traffic light – firmware entry point.
//
// Smart hub, dumb light: the hub publishes the state (incl. the lamp
// pattern) via MQTT; the light shows it, reports battery and signal, and
// blinks yellow by itself when it can't trust the hub any more.
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "dm_away.h"
#include "dm_battery.h"
#include "dm_config.h"
#include "dm_discovery.h"
#include "dm_eink.h"
#include "dm_gauge.h"
#include "dm_lights.h"
#include "dm_net.h"
#include "dm_ota.h"
#include "dm_pattern.h"
#include "dm_provision.h"
#include "dm_state.h"
#include "dm_telemetry.h"
#include "dm_update.h"
#include "driver/gpio.h"
#include "driver/usb_serial_jtag.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "doormutex";

static dm_config_t cfg;
static dm_device_t dev;
static dm_topics_t topics;
static TaskHandle_t main_task;

// Shared between the MQTT task (callbacks) and the main loop.
static struct {
    SemaphoreHandle_t mu;
    dm_state_t state;
    bool have_state;
    bool hub_online_known, hub_online;
    bool connected;
    int64_t disconnected_ms;
    bool announce; // (re)connected: publish discovery and telemetry
    bool app_confirmed;
    // Settings (dm_config_tunable) changed over MQTT or on the console: the
    // main loop applies them. From MQTT it also saves them and then clears
    // the retained command – one bit per entry of dm_config_keys.
    bool settings_changed, settings_save;
    uint32_t settings_clear;
} sh;

// ---- connection watchdog note
//
// Survives esp_restart() (not a power cut): what the watchdog saw when it
// restarted the chip, and how many restarts in a row it has done.
#define NOTE_MAGIC 0x646d7764u // "dmwd"
typedef struct {
    uint32_t magic;
    dm_outage_t outage;
} watchdog_note_t;
static RTC_NOINIT_ATTR watchdog_note_t note;

// Survives deep sleep: the light switched itself off for an empty cell and
// the sign shows the empty battery already.
#define EMPTY_MAGIC 0x646d656du // "dmem"
static RTC_NOINIT_ATTR uint32_t empty_note;

// Survives deep sleep: the light is asleep in away mode and looks now and
// then what the hub says – what it wants to know again at the next look.
#define NAP_MAGIC 0x646d6e70u // "dmnp"
typedef struct {
    uint32_t magic;
    uint32_t misses;            // looks in a row without the hub's state
    uint32_t since_telemetry_s; // since the light last reported
    dm_net_hint_t hint;         // the access point it was connected to
    dm_eink_memo_t eink;        // what the sign shows
} nap_note_t;
static RTC_NOINIT_ATTR nap_note_t nap_note;

// `nap` on the console: sleep for so many seconds at the next turn of the
// main loop, whatever the hub says.
static atomic_int nap_request;

static const char *board = "unknown";
static char product[40] = "DoorMutex"; // "DoorMutex (pcb-v1)", for ESP Web Tools
static const char *reset_reason = "unknown";
static const dm_outage_t *last_outage; // set after a watchdog restart
static uint32_t watchdog_restarts;     // in a row; 0 again once connected

static const char *reset_name(esp_reset_reason_t r, bool watchdog)
{
    if (watchdog) {
        return "net_watchdog";
    }
    switch (r) {
    case ESP_RST_POWERON:
        return "power_on";
    case ESP_RST_SW:
        return "software"; // restart command, console, after flashing
    case ESP_RST_PANIC:
        return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return "wdt";
    case ESP_RST_BROWNOUT:
        return "brownout";
    case ESP_RST_DEEPSLEEP:
        return "deep_sleep";
    case ESP_RST_USB:
        return "usb"; // e.g. a serial terminal toggling DTR/RTS
    case ESP_RST_JTAG:
        return "jtag";
    case ESP_RST_EXT:
        return "external";
    default:
        return "other";
    }
}

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void wake_main(void)
{
    if (main_task) {
        xTaskNotifyGive(main_task);
    }
}

// ---- MQTT callbacks (run in the MQTT task)

static void on_state(const char *json, size_t len)
{
    static dm_state_t parsed; // static: ~400 bytes, keep them off the MQTT task's stack
    int err = dm_state_parse(json, len, &parsed);
    if (err != DM_STATE_OK) {
        ESP_LOGW(TAG, "state ignored (%d)", err);
        return;
    }
    xSemaphoreTake(sh.mu, portMAX_DELAY);
    sh.state = parsed;
    sh.have_state = true;
    bool confirm = !sh.app_confirmed;
    sh.app_confirmed = true;
    xSemaphoreGive(sh.mu);
    if (confirm) {
        // A state from the hub proves this firmware works end to end: keep
        // it after an OTA update instead of rolling back.
        esp_ota_mark_app_valid_cancel_rollback();
    }
    wake_main();
}

static void on_hub_online(bool online)
{
    xSemaphoreTake(sh.mu, portMAX_DELAY);
    sh.hub_online_known = true;
    sh.hub_online = online;
    xSemaphoreGive(sh.mu);
    ESP_LOGI(TAG, "hub %s", online ? "online" : "offline");
    wake_main();
}

static void on_display(const uint8_t *data, size_t len)
{
    dm_eink_show(data, len);
}

// start_update runs `ota` from MQTT or the console: the latest release for
// this board, a version, or an https address.
static void start_update(const char *arg)
{
    char url[DM_OTA_URL_MAX];
    int r = dm_ota_url(CONFIG_DM_OTA_RELEASES, board, arg, url, sizeof(url));
    if (r != DM_OTA_OK) {
        dm_update_reject(r == DM_OTA_ERR_SPACE ? "address too long" : "not a version or an https address");
        return;
    }
    esp_err_t err = dm_update_start(url);
    if (err == ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "an update is running already");
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "update: %s", esp_err_to_name(err));
    }
}

static void on_cmd(const char *cmd, size_t len)
{
    if (len == 8 && memcmp(cmd, "identify", 8) == 0) {
        dm_lights_identify();
    } else if (len == 7 && memcmp(cmd, "restart", 7) == 0) {
        ESP_LOGI(TAG, "restart requested");
        esp_restart();
    } else if (len >= 3 && memcmp(cmd, "ota", 3) == 0 && (len == 3 || cmd[3] == ' ')) {
        char arg[DM_OTA_URL_MAX] = "";
        const char *a = cmd + 3;
        size_t n = len - 3;
        while (n > 0 && (*a == ' ' || *a == '\t')) {
            a++;
            n--;
        }
        while (n > 0 && (a[n - 1] == ' ' || a[n - 1] == '\r' || a[n - 1] == '\n')) {
            n--;
        }
        if (n >= sizeof(arg)) {
            dm_update_reject("address too long");
            return;
        }
        memcpy(arg, a, n);
        start_update(arg);
    } else {
        ESP_LOGW(TAG, "unknown command %.*s", (int)len, cmd);
    }
}

// clear_setting takes a retained value off the broker once the light has it.
static void clear_setting(const char *key)
{
    char topic[sizeof(topics.set) + 24];
    snprintf(topic, sizeof(topic), "%s/%s", topics.set, key);
    dm_net_publish(topic, "", 0, true);
}

// A value for one of the settings, from a number entity in Home Assistant.
// It is retained, so a light asleep in away mode finds it at its next look.
static void on_set(const char *key, const char *value, size_t len)
{
    char v[16] = "", before[16] = "", after[16] = "";
    while (len > 0 && (value[len - 1] == ' ' || value[len - 1] == '\r' || value[len - 1] == '\n')) {
        len--;
    }
    int r = dm_config_tunable(key) ? DM_CONFIG_INVALID : DM_CONFIG_UNKNOWN_KEY;
    if (r == DM_CONFIG_INVALID && len > 0 && len < sizeof(v)) {
        memcpy(v, value, len);
        xSemaphoreTake(sh.mu, portMAX_DELAY);
        dm_config_get(&cfg, key, true, before, sizeof(before));
        r = dm_config_set_remote(&cfg, key, v);
        if (r == DM_CONFIG_OK) {
            dm_config_get(&cfg, key, true, after, sizeof(after));
            for (size_t i = 0; i < dm_config_key_count; i++) {
                if (strcmp(dm_config_keys[i], key) == 0) {
                    sh.settings_clear |= 1u << i;
                }
            }
            if (strcmp(before, after) != 0) {
                sh.settings_changed = true;
                sh.settings_save = true;
            }
        }
        xSemaphoreGive(sh.mu);
    }
    if (r != DM_CONFIG_OK) {
        // Nothing the light can use: off the broker with it, or it would
        // come again at every connection.
        ESP_LOGW(TAG, "setting %s: %s", key, r == DM_CONFIG_UNKNOWN_KEY ? "not a setting for MQTT" : "invalid value");
        clear_setting(key);
        return;
    }
    if (strcmp(before, after) != 0) {
        ESP_LOGI(TAG, "setting %s: %s → %s", key, before, after);
    }
    wake_main();
}

// The console changed a setting (and saved it).
static void on_console_setting(void)
{
    xSemaphoreTake(sh.mu, portMAX_DELAY);
    sh.settings_changed = true;
    xSemaphoreGive(sh.mu);
    wake_main();
}

static void on_link(bool up)
{
    xSemaphoreTake(sh.mu, portMAX_DELAY);
    if (up && !sh.connected) {
        sh.announce = true;
    }
    if (!up && sh.connected) {
        sh.disconnected_ms = now_ms();
    }
    sh.connected = up;
    xSemaphoreGive(sh.mu);
    wake_main();
}

// Live values for the console's `show`, written by the main loop.
static struct {
    float lux;
    float brightness;
} live = {.lux = -1.0f};

static void status(char *out, size_t cap)
{
    dm_power_t pw;
    dm_power_read(&pw);
    char lux[72];
    snprintf(lux, sizeof(lux), "%s", dm_ambient_status());
    if (live.lux >= 0.0f) {
        snprintf(lux, sizeof(lux), "%.1f lx", (double)live.lux);
    }
    char bat[48] = "no gauge";
    if (pw.gauge && pw.has_current) {
        snprintf(bat, sizeof(bat), "%.0f %% (%d mV, %+.0f mA)", (double)pw.soc_pct, pw.cell_mv, (double)pw.current_ma);
    } else if (pw.gauge) {
        snprintf(bat, sizeof(bat), "%.0f %% (%d mV)", (double)pw.soc_pct, pw.cell_mv);
    }
    char gauge[120] = "";
    if (pw.has_detail) {
        snprintf(gauge, sizeof(gauge), "gauge      %d of %d mAh, cell %d mAh, %.0f %% by voltage (full above %.0f %%)\n",
                 pw.detail.rep_mah, pw.detail.full_mah, pw.detail.nominal_mah, (double)pw.detail.vf_pct,
                 (double)pw.detail.full_at_pct);
    }
    const char *info = "";
#if CONFIG_DM_GPIO_INFO >= 0
    info = gpio_get_level(CONFIG_DM_GPIO_INFO) == 0 ? "info       pressed\n" : "info       released\n";
#endif
    char restart[160];
    snprintf(restart, sizeof(restart), "%s", reset_reason);
    if (last_outage) {
        const dm_outage_t *o = last_outage;
        snprintf(restart, sizeof(restart), "%s after %lu s offline (Wi-Fi %s, IP %s, MQTT %s, reason %d, errno %d, %s)",
                 reset_reason, (unsigned long)o->down_s, o->wifi ? "up" : "down", o->ip ? "yes" : "no",
                 o->mqtt ? "up" : "down", o->wifi_reason, o->sock_errno,
                 o->mqtt_error[0] ? o->mqtt_error : "no MQTT error");
    }
    char update[96];
    dm_update_status(update, sizeof(update));
    // Stack each task never used so far, in bytes: the smallest it has been.
    char stacks[112] = "";
    static const char *const tasks[] = {"main", "serial", "eink", "mqtt_task", "sys_evt", "esp_timer"};
    for (size_t i = 0, n = 0; i < sizeof(tasks) / sizeof(tasks[0]) && n < sizeof(stacks); i++) {
        TaskHandle_t h = xTaskGetHandle(tasks[i]);
        if (h != NULL) {
            n += (size_t)snprintf(stacks + n, sizeof(stacks) - n, "%s%s %u", n ? ", " : "", tasks[i],
                                  (unsigned)uxTaskGetStackHighWaterMark(h));
        }
    }
    snprintf(out, cap,
             "board      %s\nlight      %s\nambient    %s -> brightness %.0f %%\nbattery    %s%s%s%s\n%seink       %s\n"
             "%supdate     %s\nrestart    %s\nstack free %s\n",
             board, dm_light_name(dm_lights_current()), lux, (double)(live.brightness * 100.0f), bat,
             pw.usb ? ", USB" : "", pw.charging ? ", charging" : "",
             pw.charger_fault ? ", charger fault (CHG flashes)" : "", gauge, dm_eink_status(), info, update, restart, stacks);
}

// ---- main loop

// sleep_s: the light sleeps for so long after this message (away mode); 0 = stays awake.
static void publish_telemetry(const char *light, const char *fault, const dm_power_t *pw, float lux, uint32_t sleep_s)
{
    char update[96];
    dm_update_status(update, sizeof(update));
    dm_telemetry_t t = {
        .battery_pct = pw->gauge ? pw->soc_pct : -1.0f,
        .battery_mv = pw->gauge ? pw->cell_mv : 0,
        .has_current = pw->gauge && pw->has_current,
        .current_ma = pw->current_ma,
        .has_gauge = pw->gauge && pw->has_detail,
        .gauge_vf_pct = (int)(pw->detail.vf_pct + 0.5f),
        .gauge_full_at_pct = (int)(pw->detail.full_at_pct + 0.5f),
        .gauge_rep_mah = pw->detail.rep_mah,
        .gauge_full_mah = pw->detail.full_mah,
        .gauge_nominal_mah = pw->detail.nominal_mah,
        .charging = pw->charging,
        .charger_fault = pw->charger_fault,
        .usb = pw->usb,
        .rssi = dm_net_rssi(),
        .has_lux = lux >= 0.0f,
        .lux = lux,
        .light = light,
        .fault = fault,
        .uptime_s = (uint32_t)(now_ms() / 1000),
        .firmware = dev.firmware,
        .reset = reset_reason,
        .outage = last_outage,
        .profile = dev.profile,
        .eink_battery = dm_eink_battery(),
        .sleep_s = sleep_s,
        .ota = update,
        .settings = &cfg,
    };
    char doc[1280]; // test_discovery checks that every field at its widest fits
    size_t n = dm_telemetry_json(&t, doc, sizeof(doc));
    if (n > 0) {
        dm_net_publish(topics.telemetry, doc, n, true);
    }
}

static void publish_discovery(void)
{
    static char payload[10240]; // ~8 kB today; test_discovery checks it fits
    char topic[128];
    size_t n = dm_discovery(&dev, topic, sizeof(topic), payload, sizeof(payload));
    if (n == 0) {
        ESP_LOGE(TAG, "discovery payload too large");
        return;
    }
    dm_net_publish(topic, payload, n, true);
}

// watchdog_restart notes what the network layer saw and restarts the chip.
static void watchdog_restart(int64_t down_ms)
{
    dm_net_diag_t d;
    dm_net_diag(&d);
    note.outage = (dm_outage_t){
        .down_s = (uint32_t)(down_ms / 1000),
        .restarts = watchdog_restarts + 1,
        .wifi = d.associated,
        .ip = d.ip,
        .mqtt = d.mqtt,
        .wifi_reason = d.wifi_reason,
        .sock_errno = d.sock_errno,
    };
    strlcpy(note.outage.mqtt_error, d.mqtt_error, sizeof(note.outage.mqtt_error));
    note.magic = NOTE_MAGIC;
    ESP_LOGE(TAG, "offline for %lld s (Wi-Fi %s, IP %s, MQTT %s, reason %d, errno %d, %s) – restart %lu",
             (long long)(down_ms / 1000), d.associated ? "up" : "down", d.ip ? "yes" : "no", d.mqtt ? "up" : "down",
             d.wifi_reason, d.sock_errno, d.mqtt_error[0] ? d.mqtt_error : "no MQTT error",
             (unsigned long)note.outage.restarts);
    esp_restart();
}

// external_power: the cell is not all the light runs on. The charger's
// PGOOD says so on the PCB. Without that pin nobody knows where the power
// comes from, and a computer on the chip's own USB port (the DevKit's, or
// while flashing) feeds it past the charger: never switch off then – deep
// sleep would take the console away with it.
static bool external_power(const dm_power_t *pw)
{
    return pw->usb || CONFIG_DM_GPIO_PGOOD < 0 || usb_serial_jtag_is_connected();
}

// sleep_for_empty switches the light off until there is power again: the
// sign keeps the empty battery (draw: it is not on the sign yet), the chip
// sleeps and looks again now and then – at once when the fuel gauge sees
// the cell rise under a charger, or on the INFO button.
static void sleep_for_empty(const dm_power_t *pw, bool draw)
{
    ESP_LOGW(TAG, "cell at %d mV, empty – off until it is charged", pw->cell_mv);
    dm_lights_show(DM_LIGHT_OFF);
    if (draw) {
        static uint8_t frame[DM_EINK_BYTES];
        dm_battery_empty_frame(frame);
        esp_err_t err = dm_eink_show_final(frame, 15000);
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGW(TAG, "the sign did not take the empty battery");
        }
    }
    empty_note = EMPTY_MAGIC;
    dm_eink_hold();
    uint64_t pins = 0;
    // Deep sleep wakes on LP GPIOs (0–7) only; both pins have a pull-up on the board.
#if CONFIG_DM_GPIO_INFO >= 0 && CONFIG_DM_GPIO_INFO <= 7
    pins |= 1ULL << CONFIG_DM_GPIO_INFO;
#endif
#if CONFIG_DM_GPIO_GAUGE_ALERT >= 0 && CONFIG_DM_GPIO_GAUGE_ALERT <= 7
    if (dm_power_alert_above(CONFIG_DM_CELL_EMPTY_MV + DM_CELL_RECOVER_MV)) {
        pins |= 1ULL << CONFIG_DM_GPIO_GAUGE_ALERT;
    }
#endif
    if (pins) {
        esp_sleep_enable_ext1_wakeup_io(pins, ESP_EXT1_WAKEUP_ANY_LOW);
    }
    esp_sleep_enable_timer_wakeup((uint64_t)CONFIG_DM_EMPTY_RECHECK_S * 1000000ULL);
    esp_deep_sleep_start();
}

// update_on_trial: the running firmware came by an update and has not seen
// the hub yet. A deep sleep ends in a reset, and the bootloader would take
// that for a failed start and go back to the old firmware.
static bool update_on_trial(void)
{
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
           st == ESP_OTA_IMG_PENDING_VERIFY;
}

// nap sleeps as in away mode: lamps dark, Wi-Fi off, the chip in deep sleep
// until the time is up or somebody presses INFO. What the light wants to
// know when it wakes goes into RTC memory. It leaves the broker quietly and
// stays "online" there – it is back for a look in a moment.
// since_telemetry_s: how long ago the light last reported.
static void nap(uint32_t seconds, uint32_t misses, uint32_t since_telemetry_s)
{
    ESP_LOGI(TAG, "asleep for %lu s", (unsigned long)seconds);
    nap_note.misses = misses;
    nap_note.since_telemetry_s = since_telemetry_s + seconds;
    nap_note.hint.valid = false;
    dm_net_get_hint(&nap_note.hint);
    dm_eink_memo(&nap_note.eink);
    nap_note.magic = NAP_MAGIC;
    dm_lights_show(DM_LIGHT_OFF);
    dm_net_stop(false);
    dm_eink_hold();
    // Deep sleep wakes on LP GPIOs (0–7) only. A button that reads low
    // already (stuck, or no pull-up) would wake the light at once, for ever.
#if CONFIG_DM_GPIO_INFO >= 0 && CONFIG_DM_GPIO_INFO <= 7
    if (gpio_get_level(CONFIG_DM_GPIO_INFO) == 1) {
        esp_sleep_enable_ext1_wakeup_io(1ULL << CONFIG_DM_GPIO_INFO, ESP_EXT1_WAKEUP_ANY_LOW);
    }
#endif
    esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
    esp_deep_sleep_start();
}

static const char *request_nap(int seconds)
{
    if (update_on_trial()) {
        return "not now: a new firmware is on trial until the hub's first state";
    }
    if (dm_update_running() || dm_update_installed()) {
        return "not now: an update is running";
    }
    atomic_store(&nap_request, seconds);
    wake_main();
    return NULL;
}

static void run(bool net_started, bool looking, const nap_note_t *woke)
{
    const dm_failsafe_cfg_t fs = {
        // After a watchdog restart the light was blinking yellow already:
        // keep blinking instead of going dark for the boot grace period.
        .boot_grace_ms = last_outage ? 0 : CONFIG_DM_BOOT_GRACE_S * 1000,
        .stale_after_ms = CONFIG_DM_STALE_AFTER_S * 1000,
        .until_grace_s = CONFIG_DM_UNTIL_GRACE_S,
    };
    const dm_netwatch_cfg_t nw = {
        .kick_after_ms = CONFIG_DM_NET_KICK_AFTER_S * 1000,
        .restart_after_ms = CONFIG_DM_NET_RESTART_AFTER_S * 1000,
        .restart_max_ms = CONFIG_DM_NET_RESTART_MAX_S * 1000,
    };
    dm_away_cfg_t ac = {
        .poll_s = cfg.away_poll_s,
        .linger_ms = CONFIG_DM_AWAY_LINGER_S * 1000,
        .settle_ms = 1500,
        .connect_ms = CONFIG_DM_AWAY_CONNECT_S * 1000,
        .max_misses = CONFIG_DM_AWAY_MAX_MISSES,
    };
    dm_away_t away;
    dm_away_init(&away, looking, looking ? woke->misses : 0);
    // A look reports only now and then: how long ago the last report was.
    const uint32_t since_telemetry_s = looking ? woke->since_telemetry_s : 0;
    bool announce_due = false;
    uint32_t last_update = dm_update_changes();
    int64_t last_empty_check = 0;
    int64_t last_kick = -1;
    const int64_t boot = now_ms();
    int64_t next_telemetry = 0;
    dm_fault_t last_fault = DM_FAULT_BOOTING;
    dm_power_t last_power = {0};
    int last_eink_battery = -1;
    dm_cell_empty_t empty = {0};
    float lux = -1.0f; // smoothed ambient light, < 0 = no sensor (yet)
    float brightness = cfg.brightness / 100.0f;
    bool report_settings = false; // a setting changed: the next report is due now
    static dm_state_t st;

    for (;;) {
        // Wake on news from MQTT, otherwise once a second for the timers –
        // more often on a look, which should be over quickly.
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(away.looking ? 250 : 1000));

        dm_link_t link = {.now_ms = now_ms(), .boot_ms = boot};
        bool announce;
        xSemaphoreTake(sh.mu, portMAX_DELAY);
        st = sh.state;
        link.have_state = sh.have_state;
        link.hub_online_known = sh.hub_online_known;
        link.hub_online = sh.hub_online;
        link.connected = sh.connected;
        // Never connected counts as disconnected since boot.
        link.disconnected_ms = sh.disconnected_ms ? sh.disconnected_ms : boot;
        announce = sh.announce;
        sh.announce = false;
        bool settings_changed = sh.settings_changed, settings_save = sh.settings_save;
        uint32_t settings_clear = sh.settings_clear;
        sh.settings_changed = sh.settings_save = false;
        sh.settings_clear = 0;
        xSemaphoreGive(sh.mu);
        if (settings_save && dm_settings_save(&cfg) != ESP_OK) {
            // Keep the retained value on the broker: it comes again.
            ESP_LOGE(TAG, "could not save the settings");
            settings_clear = 0;
        }
        for (size_t i = 0; i < dm_config_key_count; i++) {
            if (settings_clear & (1u << i)) {
                clear_setting(dm_config_keys[i]);
            }
        }
        if (settings_changed) {
            // Brightness, its floor in the dark and the sensor's factor are
            // read from cfg further down, every round.
            dm_lights_set_levels(cfg.level_red, cfg.level_yellow, cfg.level_green);
            ac.poll_s = cfg.away_poll_s;
            if (dm_power_set_cell_mah(cfg.cell_mah) != ESP_OK) {
                ESP_LOGE(TAG, "the fuel gauge does not take %u mAh", cfg.cell_mah);
            }
            report_settings = true;
        }
        link.clock_valid = dm_net_clock_valid();
        link.now_unix = time(NULL);

        if (link.connected) {
            last_kick = -1;
            watchdog_restarts = 0;
        } else if (net_started) {
            // Without credentials or a broker there's nothing to fix.
            int64_t down = link.now_ms - link.disconnected_ms;
            switch (dm_netwatch(&nw, down, last_kick < 0 ? -1 : link.now_ms - last_kick, watchdog_restarts)) {
            case DM_NETWATCH_KICK:
                dm_net_kick();
                last_kick = link.now_ms;
                break;
            case DM_NETWATCH_RESTART:
                watchdog_restart(down);
                break;
            case DM_NETWATCH_WAIT:
                break;
            }
        }

        dm_fault_t fault = dm_failsafe_check(&fs, &link, link.have_state ? &st : NULL);
        dm_light_t light = dm_effective_light(fault, &st);
        dm_lights_show(light);
        if (fault != last_fault) {
            if (fault != DM_FAULT_NONE) {
                ESP_LOGW(TAG, "failsafe: %s", dm_fault_name(fault));
            }
        }

        dm_power_t pw;
        dm_power_read(&pw);
        int supply_mv = dm_led_supply_mv(pw.usb, CONFIG_DM_LED_USB_MV, pw.gauge, pw.cell_mv);
        if (supply_mv > 0) {
            dm_lights_set_supply_mv(supply_mv);
        }
        // Ten seconds below the limit, by the gauge's average where it has one.
        if (link.now_ms - last_empty_check >= 1000) {
            last_empty_check = link.now_ms;
            if (dm_cell_empty(&empty, pw.gauge, external_power(&pw), pw.cell_avg_mv, CONFIG_DM_CELL_EMPTY_MV, 10)) {
                if (link.connected) {
                    publish_telemetry("off", "battery_empty", &pw, lux, 0);
                }
                dm_net_stop(true);
                sleep_for_empty(&pw, true);
            }
        }
        dm_eink_set_battery(pw.gauge ? (int)(pw.soc_pct + 0.5f) : -1, pw.charging);
        float raw;
        if (dm_ambient_lux(&raw)) {
            raw *= cfg.sensor_factor_x10 / 10.0f; // what a pinhole in front of the sensor keeps out
            // Smooth out a passing shadow; the eye adapts slowly as well.
            lux = lux < 0.0f ? raw : lux + 0.2f * (raw - lux);
        }
        // Without a sensor (lux < 0) this is the setting itself.
        float b = dm_brightness_for_lux(cfg.brightness / 100.0f, lux, cfg.brightness_dark / 100.0f);
        if (fabsf(b - brightness) >= 0.005f) {
            ESP_LOGD(TAG, "%.1f lx → brightness %.0f %%", (double)lux, (double)(b * 100.0f));
            brightness = b;
            dm_lights_set_brightness(b);
        }
        live.lux = lux;
        live.brightness = brightness;
        int eink_battery = dm_eink_battery();
        uint32_t update = dm_update_changes();
        bool changed = fault != last_fault || pw.charging != last_power.charging || pw.usb != last_power.usb ||
                       pw.charger_fault != last_power.charger_fault || eink_battery != last_eink_battery ||
                       update != last_update || report_settings;

        // Away mode. A look says nothing unless it is time for telemetry: no
        // discovery, no report of every start – that comes once the light
        // decides to stay awake.
        const dm_away_in_t ai = {
            .now_ms = link.now_ms - boot,
            .external_power = external_power(&pw),
            .busy = dm_eink_busy() || dm_lights_busy() || dm_update_running() || dm_update_installed(),
            .connected = link.connected,
            .have_state = link.have_state,
            .fault = fault,
            .status = st.status,
            .light = st.light,
        };
        dm_away_action_t act = dm_away_step(&ac, &away, &ai);
        announce_due = announce_due || announce;
        bool announced = false;
        // Just connected, the hub's retained state on its way: a report now
        // would say "booting" and be followed by the real one at once – a
        // fault that flickers in Home Assistant at every start and every
        // look that ends awake. Wait for the state, or for the grace period.
        bool settled = fault != DM_FAULT_BOOTING;
        if (announce_due && link.connected && !away.looking && settled) {
            publish_discovery();
            announce_due = false;
            announced = true;
        }
        if (link.connected && !away.looking && settled && (announced || changed || link.now_ms >= next_telemetry)) {
            publish_telemetry(dm_light_name(light), dm_fault_name(fault), &pw, lux, 0);
            next_telemetry = link.now_ms + CONFIG_DM_TELEMETRY_INTERVAL_S * 1000LL;
            report_settings = false;
        }
        last_fault = fault;
        last_power = pw;
        last_eink_battery = eink_battery;
        last_update = update;

        if (dm_update_installed()) {
            // The report above carries "installed …"; leave the broker
            // properly, then start the new firmware.
            vTaskDelay(pdMS_TO_TICKS(300));
            dm_net_stop(false);
            esp_restart();
        }
        int forced = atomic_exchange(&nap_request, 0);
        if (forced > 0) {
            if (link.connected) {
                publish_telemetry("off", dm_fault_name(fault), &pw, lux, (uint32_t)forced);
            }
            nap((uint32_t)forced, 0, 0);
        }
        // How long ago the last report was, by the time of the next look.
        uint32_t since = since_telemetry_s + (uint32_t)((link.now_ms - boot) / 1000);
        if (act == DM_AWAY_SLEEP) {
            // The first sleep reports itself, so Home Assistant knows the
            // light is asleep; the looks after it at the telemetry interval.
            if (!away.looking || since + ac.poll_s >= CONFIG_DM_TELEMETRY_INTERVAL_S || report_settings) {
                publish_telemetry("off", "none", &pw, lux, ac.poll_s);
                since = 0;
            }
            nap(ac.poll_s, 0, since);
        } else if (act == DM_AWAY_SLEEP_MISSED) {
            ESP_LOGW(TAG, "no word from the hub (look %lu of %d without one)", (unsigned long)away.misses,
                     CONFIG_DM_AWAY_MAX_MISSES);
            nap(ac.poll_s, away.misses, since);
        }
    }
}

static void identify(void)
{
    dm_lights_identify();
}

// eink_test draws a picture that needs no hub – a panel and its cable can
// be checked before the light has Wi-Fi: a border along the panel's edge
// (every side there?), an arrow pointing up and a block in the bottom left
// corner (upright, not mirrored?). Every second call is the negative, so
// each pixel has been both colours – and the panel never skips the picture
// as the one it already shows.
static bool eink_test(void)
{
    static uint8_t frame[DM_EINK_BYTES];
    static bool negative;
    memset(frame, 0xFF, sizeof(frame));
    for (int y = 0; y < DM_EINK_HEIGHT; y++) {
        for (int x = 0; x < DM_EINK_WIDTH; x++) {
            bool border = x < 4 || y < 4 || x >= DM_EINK_WIDTH - 4 || y >= DM_EINK_HEIGHT - 4;
            // Head: 60 rows down from the tip at (100, 30), 80 wide at its base.
            bool head = y >= 30 && y < 90 && abs(x - 100) <= (y - 30) * 2 / 3;
            bool shaft = y >= 90 && y < 150 && abs(x - 100) <= 10;
            bool block = x >= 14 && x < 54 && y >= 150 && y < 176;
            if (border || head || shaft || block) {
                frame[y * (DM_EINK_WIDTH / 8) + x / 8] &= (uint8_t) ~(0x80 >> (x % 8));
            }
        }
    }
    if (negative) {
        for (size_t i = 0; i < sizeof(frame); i++) {
            frame[i] = (uint8_t)~frame[i];
        }
    }
    negative = !negative;
    return dm_eink_show(frame, sizeof(frame)) == ESP_OK;
}

void app_main(void)
{
    main_task = xTaskGetCurrentTaskHandle();
    sh.mu = xSemaphoreCreateMutex();

    // Read and clear the watchdog's note: RTC memory keeps it across a
    // software restart, but it only counts for the one boot right after.
    static dm_outage_t outage;
    esp_reset_reason_t rr = esp_reset_reason();
    bool by_watchdog = rr == ESP_RST_SW && note.magic == NOTE_MAGIC;
    note.magic = 0;
    if (by_watchdog) {
        outage = note.outage;
        last_outage = &outage;
        watchdog_restarts = outage.restarts;
    }
    reset_reason = reset_name(rr, by_watchdog);
    // The same for the note of a sleep in away mode: this start is a look.
    static nap_note_t woke;
    bool looking = rr == ESP_RST_DEEPSLEEP && nap_note.magic == NAP_MAGIC;
    if (looking) {
        woke = nap_note;
    }
    nap_note.magic = 0;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    // What this board ships with; a light keeps its own values in NVS.
    const dm_config_board_t bd = {
        .brightness = CONFIG_DM_BRIGHTNESS_PCT,
        .brightness_dark = CONFIG_DM_BRIGHTNESS_DARK_PCT,
        .level_red = CONFIG_DM_LED_LEVEL_RED,
        .level_yellow = CONFIG_DM_LED_LEVEL_YELLOW,
        .level_green = CONFIG_DM_LED_LEVEL_GREEN,
        .sensor_factor_x10 = CONFIG_DM_AMBIENT_FACTOR_PCT / 10,
#if CONFIG_DM_GAUGE_MAX17055
        .cell_mah = CONFIG_DM_CELL_MAH,
#endif
    };
    dm_config_board(&bd);
    ESP_ERROR_CHECK(dm_settings_load(&cfg));

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    dm_device_id(mac, dev.id, sizeof(dev.id));
    dev.profile = cfg.profile;
    dev.base_topic = cfg.base_topic;
    dev.discovery_prefix = cfg.discovery_prefix;
    dev.firmware = esp_app_get_description()->version;
    dev.model = "ESP32-C6 traffic light";
    // The board is in the image's project name (firmware/CMakeLists.txt).
    const char *b = dm_ota_board(esp_app_get_description()->project_name);
    if (b != NULL) {
        board = b;
        dev.board = b;
        snprintf(product, sizeof(product), "DoorMutex (%s)", b);
    }
    dm_topics(&dev, &topics);
    ESP_LOGI(TAG, "%s, firmware %s for %s, profile %s%s", dev.id, dev.firmware, board, cfg.profile,
             looking ? " – a look from the sleep" : "");
    dm_update_init(board, wake_main);

    const dm_lights_cfg_t lc = {
        .gpio_red = CONFIG_DM_GPIO_RED,
        .gpio_yellow = CONFIG_DM_GPIO_YELLOW,
        .gpio_green = CONFIG_DM_GPIO_GREEN,
        .vf_mv_red = CONFIG_DM_VF_RED_MV,
        .vf_mv_yellow = CONFIG_DM_VF_YELLOW_MV,
        .vf_mv_green = CONFIG_DM_VF_GREEN_MV,
        .ref_mv = CONFIG_DM_LED_REF_MV,
        .level_red = cfg.level_red,
        .level_yellow = cfg.level_yellow,
        .level_green = cfg.level_green,
    };
    ESP_ERROR_CHECK(dm_lights_init(&lc));
    dm_lights_set_brightness(cfg.brightness / 100.0f);

    const dm_power_cfg_t pc = {
        .gpio_sda = CONFIG_DM_GPIO_I2C_SDA,
        .gpio_scl = CONFIG_DM_GPIO_I2C_SCL,
        .gpio_chg = CONFIG_DM_GPIO_CHG,
        .gpio_pgood = CONFIG_DM_GPIO_PGOOD,
        .gpio_alert = CONFIG_DM_GPIO_GAUGE_ALERT,
#if CONFIG_DM_GAUGE_MAX17055
        .gauge = DM_GAUGE_MAX17055,
        .max17055 = {
            .rsense_mohm = CONFIG_DM_GAUGE_RSENSE_MOHM,
            .design_mah = cfg.cell_mah,
            .ichg_term_ma = CONFIG_DM_CHARGE_TERM_MA,
            .vempty_mv = CONFIG_DM_CELL_EMPTY_MV > 0 ? CONFIG_DM_CELL_EMPTY_MV : 3300,
            .model_id = CONFIG_DM_GAUGE_MODEL_ID,
        },
#else
        .gauge = DM_GAUGE_MAX17048,
#endif
    };
#if CONFIG_DM_GPIO_INFO >= 0
    const gpio_config_t info = {.pin_bit_mask = 1ULL << CONFIG_DM_GPIO_INFO, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&info);
#endif
    if (dm_power_init(&pc) != ESP_OK) {
        ESP_LOGW(TAG, "power monitoring unavailable");
    } else {
        dm_ambient_init(); // logs whether a light sensor answered
    }
    const dm_eink_cfg_t ec = {
        .gpio_mosi = CONFIG_DM_GPIO_EINK_MOSI,
        .gpio_sclk = CONFIG_DM_GPIO_EINK_SCLK,
        .gpio_cs = CONFIG_DM_GPIO_EINK_CS,
        .gpio_dc = CONFIG_DM_GPIO_EINK_DC,
        .gpio_rst = CONFIG_DM_GPIO_EINK_RST,
        .gpio_busy = CONFIG_DM_GPIO_EINK_BUSY,
#if CONFIG_DM_EINK_CONNECTOR_TOP
        .rotate_180 = false,
#else
        .rotate_180 = true,
#endif
    };
    dm_eink_init(&ec);
    if (looking) {
        dm_eink_restore(&woke.eink); // the panel kept its picture
    }

    // Before Wi-Fi comes up: near its end the cell cannot carry the start,
    // the supply would drop out and the light restart in a loop that drains
    // what is left. Better to stay asleep until someone charges it.
    bool was_empty = rr == ESP_RST_DEEPSLEEP && empty_note == EMPTY_MAGIC;
    empty_note = 0;
    dm_power_t start;
    dm_power_read(&start);
    if (!dm_cell_may_start(was_empty, start.gauge, external_power(&start), start.cell_mv, CONFIG_DM_CELL_EMPTY_MV)) {
        // A computer on the USB port shows only after a few of its frames: look twice.
        vTaskDelay(pdMS_TO_TICKS(500));
        dm_power_read(&start);
        if (!dm_cell_may_start(was_empty, start.gauge, external_power(&start), start.cell_mv, CONFIG_DM_CELL_EMPTY_MV)) {
            sleep_for_empty(&start, !was_empty);
        }
    }

#if CONFIG_PM_ENABLE
    // Automatic light sleep whenever all tasks are idle; Wi-Fi modem sleep
    // keeps the connection, LEDC keeps the lamps lit.
    const esp_pm_config_t pm = {.max_freq_mhz = 160, .min_freq_mhz = 40, .light_sleep_enable = true};
    if (esp_pm_configure(&pm) != ESP_OK) {
        ESP_LOGW(TAG, "power management not available");
    }
#endif

    ESP_ERROR_CHECK(dm_net_init());
    const dm_serial_cfg_t sc = {
        .device_id = dev.id,
        .firmware = dev.firmware,
        .product = product,
        .on_identify = identify,
        .on_lamps = dm_lights_test,
        .on_eink = eink_test,
        .on_ota = start_update,
        .on_nap = request_nap,
        .on_status = status,
        .on_setting = on_console_setting,
    };
    ESP_ERROR_CHECK(dm_serial_start(&cfg, &sc));

    bool net_started = false;
    if (!dm_net_has_credentials()) {
        ESP_LOGW(TAG, "no Wi-Fi yet – set it up with ESP Web Tools (Improv), then `set mqtt_url …`");
    } else if (!dm_config_ready(&cfg)) {
        ESP_LOGW(TAG, "no MQTT broker yet – type `set mqtt_url mqtt://host:1883` and `restart`");
    } else {
        const dm_net_callbacks_t cb = {
            .on_state = on_state,
            .on_hub_online = on_hub_online,
            .on_display = on_display,
            .on_cmd = on_cmd,
            .on_set = on_set,
            .on_link = on_link,
        };
        if (looking) {
            dm_net_set_hint(&woke.hint); // straight back to the access point of before
        }
        ESP_ERROR_CHECK(dm_net_start(&cfg, &dev, &cb));
        net_started = true;
    }
    run(net_started, looking, &woke);
}
