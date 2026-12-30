#include "cJSON.h"
#include "check.h"
#include "dm_discovery.h"

static const char *str(const cJSON *o, const char *k)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

void test_discovery(void)
{
    const uint8_t mac[6] = {0x40, 0x4c, 0xca, 0xa1, 0xb2, 0xc3};
    dm_device_t dev = {
        .profile = "teen-room", .base_topic = "doormutex", .discovery_prefix = "homeassistant",
        .firmware = "0.1.0", .model = "ESP32-C6 traffic light", .board = "pcb-v1",
    };
    dm_device_id(mac, dev.id, sizeof(dev.id));
    CHECK_STR(dev.id, "doormutex-a1b2c3");

    dm_topics_t t;
    dm_topics(&dev, &t);
    CHECK_STR(t.state, "doormutex/teen-room/state");
    CHECK_STR(t.hub_online, "doormutex/hub/online");
    CHECK_STR(t.display, "doormutex/teen-room/display");
    CHECK_STR(t.telemetry, "doormutex/device/doormutex-a1b2c3/telemetry");
    CHECK_STR(t.online, "doormutex/device/doormutex-a1b2c3/online");
    CHECK_STR(t.cmd, "doormutex/device/doormutex-a1b2c3/cmd");

    char topic[128], payload[10240];
    size_t n = dm_discovery(&dev, topic, sizeof(topic), payload, sizeof(payload));
    CHECK(n > 0);
    CHECK_STR(topic, "homeassistant/device/doormutex_a1b2c3/config");
    cJSON *root = cJSON_Parse(payload);
    CHECK(root != NULL);
    const cJSON *device = cJSON_GetObjectItemCaseSensitive(root, "device");
    CHECK_STR(str(device, "via_device"), "doormutex_teen_room"); // the hub's profile device
    CHECK_STR(str(device, "sw_version"), "0.1.0");
    CHECK_STR(str(device, "hw_version"), "pcb-v1");
    CHECK_STR(str(root, "availability_topic"), t.online);
    CHECK_STR(str(root, "state_topic"), t.telemetry);
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(root, "components");
    const cJSON *battery = cJSON_GetObjectItemCaseSensitive(c, "battery");
    CHECK_STR(str(battery, "default_entity_id"), "sensor.doormutex_teen_room_battery");
    CHECK_STR(str(battery, "unique_id"), "doormutex_a1b2c3_battery");
    CHECK_STR(str(battery, "device_class"), "battery");
    CHECK_STR(str(battery, "json_attributes_topic"), t.telemetry); // the gauge's inner values
    const cJSON *charging = cJSON_GetObjectItemCaseSensitive(c, "charging");
    CHECK_STR(str(charging, "default_entity_id"), "binary_sensor.doormutex_teen_room_charging");
    const cJSON *last_restart = cJSON_GetObjectItemCaseSensitive(c, "last_restart");
    CHECK_STR(str(last_restart, "json_attributes_topic"), t.telemetry);
    CHECK_STR(str(last_restart, "entity_category"), "diagnostic");
    const cJSON *identify = cJSON_GetObjectItemCaseSensitive(c, "identify");
    CHECK_STR(str(identify, "command_topic"), t.cmd);
    CHECK_STR(str(identify, "payload_press"), "identify");
    const cJSON *current = cJSON_GetObjectItemCaseSensitive(c, "battery_current");
    CHECK_STR(str(current, "default_entity_id"), "sensor.doormutex_teen_room_battery_current");
    CHECK_STR(str(current, "unit_of_measurement"), "mA");
    const cJSON *chg_fault = cJSON_GetObjectItemCaseSensitive(c, "charger_fault");
    CHECK_STR(str(chg_fault, "device_class"), "problem");
    const cJSON *update = cJSON_GetObjectItemCaseSensitive(c, "update");
    CHECK_STR(str(update, "default_entity_id"), "button.doormutex_teen_room_update");
    CHECK_STR(str(update, "command_topic"), t.cmd);
    CHECK_STR(str(update, "payload_press"), "ota latest");
    const cJSON *sleeping = cJSON_GetObjectItemCaseSensitive(c, "sleeping");
    CHECK_STR(str(sleeping, "default_entity_id"), "binary_sensor.doormutex_teen_room_sleeping");
    const cJSON *fw_update = cJSON_GetObjectItemCaseSensitive(c, "firmware_update");
    CHECK_STR(str(fw_update, "value_template"), "{{ value_json.ota }}");

    // The settings: number entities whose command is retained, so a light
    // asleep in away mode finds it at its next look.
    const cJSON *bright = cJSON_GetObjectItemCaseSensitive(c, "brightness");
    CHECK_STR(str(bright, "platform"), "number");
    CHECK_STR(str(bright, "default_entity_id"), "number.doormutex_teen_room_brightness");
    char set_topic[128];
    snprintf(set_topic, sizeof(set_topic), "%s/brightness", t.set);
    CHECK_STR(str(bright, "command_topic"), set_topic);
    CHECK(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(bright, "retain")));
    CHECK_STR(str(bright, "value_template"), "{{ value_json.settings.brightness }}");
    CHECK_STR(str(bright, "entity_category"), "config");
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(bright, "min")->valueint, 1);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(bright, "max")->valueint, 100);
    const cJSON *factor = cJSON_GetObjectItemCaseSensitive(c, "sensor_factor");
    CHECK(cJSON_GetObjectItemCaseSensitive(factor, "step")->valuedouble == 0.1);
    CHECK_STR(str(factor, "mode"), "box");
    // Every setting that may come over MQTT has its number, and nothing else has.
    static const char *const tunables[] = {"brightness", "brightness_dark", "level_red",  "level_yellow",
                                           "level_green", "sensor_factor",  "away_poll", "cell_mah"};
    for (size_t i = 0; i < sizeof(tunables) / sizeof(tunables[0]); i++) {
        CHECK(dm_config_tunable(tunables[i]));
        CHECK_STR(str(cJSON_GetObjectItemCaseSensitive(c, tunables[i]), "platform"), "number");
    }
    int numbers = 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, c)
    {
        if (strcmp(str(item, "platform"), "number") == 0) {
            numbers++;
            CHECK(dm_config_tunable(item->string));
        }
    }
    CHECK_INT(numbers, 8);
    cJSON_Delete(root);

    // main.c publishes it from a 10240-byte buffer – with room for a longer
    // profile name and a few more entities.
    CHECK(n < 9200);
    // Too small a buffer fails cleanly.
    CHECK_INT(dm_discovery(&dev, topic, sizeof(topic), payload, 64), 0);

    // Telemetry: unknown values become null.
    dm_telemetry_t tel = {.battery_pct = 87.46f, .battery_mv = 3912, .charging = true, .usb = true, .rssi = -61,
                          .light = "red", .fault = "none", .uptime_s = 42, .firmware = "0.1.0"};
    char doc[1280];
    CHECK(dm_telemetry_json(&tel, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK(cJSON_GetObjectItemCaseSensitive(root, "battery")->valuedouble > 87.49 &&
          cJSON_GetObjectItemCaseSensitive(root, "battery")->valuedouble < 87.51);
    CHECK(cJSON_GetObjectItemCaseSensitive(root, "voltage")->valuedouble > 3.911);
    CHECK(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "charging")));
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "rssi")->valueint, -61);
    CHECK_STR(str(root, "light"), "red");
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "lux")));
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "current"))); // no sense resistor
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "gauge")));
    CHECK(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root, "charger_fault")));
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "sleep")->valueint, 0); // awake
    CHECK_STR(str(root, "ota"), "none");
    cJSON_Delete(root);

    // Before a sleep in away mode, and while an update runs.
    tel.sleep_s = 120;
    tel.ota = "downloading";
    CHECK(dm_telemetry_json(&tel, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "sleep")->valueint, 120);
    CHECK_STR(str(root, "ota"), "downloading");
    cJSON_Delete(root);
    tel.sleep_s = 0;
    tel.ota = NULL;

    tel.has_current = true;
    tel.current_ma = -9.6f;
    tel.charger_fault = true;
    CHECK(dm_telemetry_json(&tel, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "current")->valueint, -10);
    CHECK(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "charger_fault")));
    cJSON_Delete(root);
    tel.current_ma = 987.4f;
    CHECK(dm_telemetry_json(&tel, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "current")->valueint, 987);
    cJSON_Delete(root);

    tel.has_lux = true;
    tel.lux = 3.14f;
    CHECK(dm_telemetry_json(&tel, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK(cJSON_GetObjectItemCaseSensitive(root, "lux")->valuedouble > 3.09 &&
          cJSON_GetObjectItemCaseSensitive(root, "lux")->valuedouble < 3.11);
    cJSON_Delete(root);
    tel.lux = 412.6f;
    CHECK(dm_telemetry_json(&tel, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "lux")->valueint, 413);
    cJSON_Delete(root);

    dm_telemetry_t none = {.battery_pct = -1, .light = "off", .fault = "booting", .firmware = "0.1.0"};
    CHECK(dm_telemetry_json(&none, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "battery")));
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "voltage")));
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "rssi")));
    CHECK_STR(str(root, "reset"), "unknown");
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(root, "outage")));
    cJSON_Delete(root);

    // After a watchdog restart: the outage it saw. Every field at its widest
    // and the settings still fit the main loop's 1280-byte buffer.
    const dm_outage_t outage = {.down_s = 4294967295u, .restarts = 4294967295u, .wifi = true, .ip = false,
                                .mqtt = false, .wifi_reason = -2147483647, .sock_errno = -2147483647,
                                .mqtt_error = "ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME"};
    dm_telemetry_t wide = {.battery_pct = 100.0f, .battery_mv = 4200, .has_current = true, .current_ma = -2560.0f,
                           .charging = true, .usb = true, .rssi = -100, .has_lux = true, .lux = 120000.0f, .light = "red_yellow_alternate",
                           .fault = "unknown_light", .uptime_s = 4294967295u, .firmware = "0.10.10-dev+g0123456789",
                           .reset = "net_watchdog", .outage = &outage, .profile = "a-profile-name-of-31-characters",
                           .eink_battery = 100, .sleep_s = 3600,
                           .ota = "failed: image is for pcb-v1, this light is a-board-name-of-some-length (ESP_ERR_X)"};
    dm_config_t settings;
    dm_config_defaults(&settings);
    settings.sensor_factor_x10 = 999;
    settings.away_poll_s = 3600;
    settings.cell_mah = 10000;
    wide.settings = &settings;
    wide.has_gauge = true;
    wide.gauge_vf_pct = 100;
    wide.gauge_full_at_pct = 80;
    wide.gauge_rep_mah = wide.gauge_full_mah = wide.gauge_nominal_mah = 16383;
    CHECK(dm_telemetry_json(&wide, doc, sizeof(doc)) > 0);
    CHECK(strlen(doc) < sizeof(doc) - 100);
    root = cJSON_Parse(doc);
    const cJSON *set = cJSON_GetObjectItemCaseSensitive(root, "settings");
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(set, "brightness")->valueint, 100);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(set, "brightness_dark")->valueint, 50);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(set, "level_green")->valueint, 100);
    CHECK(cJSON_GetObjectItemCaseSensitive(set, "sensor_factor")->valuedouble == 99.9);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(set, "away_poll")->valueint, 3600);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(set, "cell_mah")->valueint, 10000);
    const cJSON *g = cJSON_GetObjectItemCaseSensitive(root, "gauge");
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(g, "full_above")->valueint, 80);
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(g, "learned_mah")->valueint, 16383);
    CHECK_STR(str(root, "reset"), "net_watchdog");
    CHECK_STR(str(root, "profile"), "a-profile-name-of-31-characters");
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(root, "eink_battery")->valueint, 100);
    const cJSON *o = cJSON_GetObjectItemCaseSensitive(root, "outage");
    CHECK(cJSON_GetObjectItemCaseSensitive(o, "down")->valuedouble == 4294967295.0);
    CHECK(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "wifi")));
    CHECK(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(o, "ip")));
    CHECK(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(o, "mqtt")));
    CHECK_INT(cJSON_GetObjectItemCaseSensitive(o, "wifi_reason")->valueint, -2147483647);
    CHECK_STR(str(o, "mqtt_error"), "ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME");
    cJSON_Delete(root);

    // No MQTT error → null.
    dm_outage_t quiet = outage;
    quiet.mqtt_error[0] = '\0';
    wide.outage = &quiet;
    CHECK(dm_telemetry_json(&wide, doc, sizeof(doc)) > 0);
    root = cJSON_Parse(doc);
    CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root, "outage"), "mqtt_error")));
    cJSON_Delete(root);
}
