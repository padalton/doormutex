#include "dm_discovery.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"

#define SUPPORT_URL "https://github.com/padalton/doormutex"

void dm_device_id(const uint8_t mac[6], char *out, size_t cap)
{
    snprintf(out, cap, "doormutex-%02x%02x%02x", mac[3], mac[4], mac[5]);
}

void dm_topics(const dm_device_t *dev, dm_topics_t *t)
{
    snprintf(t->telemetry, sizeof(t->telemetry), "%s/device/%s/telemetry", dev->base_topic, dev->id);
    snprintf(t->online, sizeof(t->online), "%s/device/%s/online", dev->base_topic, dev->id);
    snprintf(t->cmd, sizeof(t->cmd), "%s/device/%s/cmd", dev->base_topic, dev->id);
    snprintf(t->set, sizeof(t->set), "%s/device/%s/set", dev->base_topic, dev->id);
    snprintf(t->state, sizeof(t->state), "%s/%s/state", dev->base_topic, dev->profile);
    snprintf(t->hub_online, sizeof(t->hub_online), "%s/hub/online", dev->base_topic);
    snprintf(t->display, sizeof(t->display), "%s/%s/display", dev->base_topic, dev->profile);
}

static size_t print_into(cJSON *root, char *out, size_t cap)
{
    // Print straight into the caller's buffer – no heap copy of the text.
    bool ok = cJSON_PrintPreallocated(root, out, (int)cap, false);
    cJSON_Delete(root);
    return ok ? strlen(out) : 0;
}

size_t dm_telemetry_json(const dm_telemetry_t *t, char *out, size_t cap)
{
    cJSON *root = cJSON_CreateObject();
    if (t->battery_pct >= 0) {
        // one decimal is plenty for a fuel gauge
        cJSON_AddNumberToObject(root, "battery", (double)((int)(t->battery_pct * 10.0f + 0.5f)) / 10.0);
    } else {
        cJSON_AddNullToObject(root, "battery");
    }
    if (t->battery_mv > 0) {
        cJSON_AddNumberToObject(root, "voltage", t->battery_mv / 1000.0);
    } else {
        cJSON_AddNullToObject(root, "voltage");
    }
    if (t->has_current) {
        // mA, rounded to the nearest; negative while the cell feeds the light
        cJSON_AddNumberToObject(root, "current", (double)(int)(t->current_ma + (t->current_ma < 0 ? -0.5f : 0.5f)));
    } else {
        cJSON_AddNullToObject(root, "current");
    }
    if (t->has_gauge) {
        cJSON *g = cJSON_AddObjectToObject(root, "gauge");
        cJSON_AddNumberToObject(g, "by_voltage", t->gauge_vf_pct);
        cJSON_AddNumberToObject(g, "full_above", t->gauge_full_at_pct);
        cJSON_AddNumberToObject(g, "left_mah", t->gauge_rep_mah);
        cJSON_AddNumberToObject(g, "full_mah", t->gauge_full_mah);
        cJSON_AddNumberToObject(g, "learned_mah", t->gauge_nominal_mah);
    } else {
        cJSON_AddNullToObject(root, "gauge");
    }
    cJSON_AddBoolToObject(root, "charging", t->charging);
    cJSON_AddBoolToObject(root, "charger_fault", t->charger_fault);
    cJSON_AddBoolToObject(root, "usb", t->usb);
    if (t->rssi != 0) {
        cJSON_AddNumberToObject(root, "rssi", t->rssi);
    } else {
        cJSON_AddNullToObject(root, "rssi");
    }
    if (t->has_lux) {
        // two significant digits are plenty; keeps HA's history small
        double lux = t->lux < 10.0f ? (double)((int)(t->lux * 10.0f + 0.5f)) / 10.0 : (double)(int)(t->lux + 0.5f);
        cJSON_AddNumberToObject(root, "lux", lux);
    } else {
        cJSON_AddNullToObject(root, "lux");
    }
    cJSON_AddStringToObject(root, "light", t->light ? t->light : "off");
    cJSON_AddStringToObject(root, "fault", t->fault ? t->fault : "none");
    cJSON_AddNumberToObject(root, "uptime", t->uptime_s);
    cJSON_AddStringToObject(root, "firmware", t->firmware ? t->firmware : "");
    cJSON_AddStringToObject(root, "reset", t->reset ? t->reset : "unknown");
    cJSON_AddStringToObject(root, "profile", t->profile ? t->profile : "");
    // What the sign shows (it moves in steps): the hub draws the same into
    // its preview of the sign.
    if (t->eink_battery >= 0) {
        cJSON_AddNumberToObject(root, "eink_battery", t->eink_battery);
    } else {
        cJSON_AddNullToObject(root, "eink_battery");
    }
    cJSON_AddNumberToObject(root, "sleep", t->sleep_s);
    cJSON_AddStringToObject(root, "ota", t->ota ? t->ota : "none");
    if (t->outage) {
        const dm_outage_t *o = t->outage;
        cJSON *j = cJSON_AddObjectToObject(root, "outage");
        cJSON_AddNumberToObject(j, "down", o->down_s);
        cJSON_AddNumberToObject(j, "restarts", o->restarts);
        cJSON_AddBoolToObject(j, "wifi", o->wifi);
        cJSON_AddBoolToObject(j, "ip", o->ip);
        cJSON_AddBoolToObject(j, "mqtt", o->mqtt);
        cJSON_AddNumberToObject(j, "wifi_reason", o->wifi_reason);
        cJSON_AddNumberToObject(j, "errno", o->sock_errno);
        if (o->mqtt_error[0]) {
            cJSON_AddStringToObject(j, "mqtt_error", o->mqtt_error);
        } else {
            cJSON_AddNullToObject(j, "mqtt_error");
        }
    } else {
        cJSON_AddNullToObject(root, "outage");
    }
    if (t->settings) {
        const dm_config_t *s = t->settings;
        cJSON *j = cJSON_AddObjectToObject(root, "settings");
        cJSON_AddNumberToObject(j, "brightness", s->brightness);
        cJSON_AddNumberToObject(j, "brightness_dark", s->brightness_dark);
        cJSON_AddNumberToObject(j, "level_red", s->level_red);
        cJSON_AddNumberToObject(j, "level_yellow", s->level_yellow);
        cJSON_AddNumberToObject(j, "level_green", s->level_green);
        cJSON_AddNumberToObject(j, "sensor_factor", s->sensor_factor_x10 / 10.0);
        cJSON_AddNumberToObject(j, "away_poll", s->away_poll_s);
        cJSON_AddNumberToObject(j, "cell_mah", s->cell_mah);
    }
    return print_into(root, out, cap);
}

// entity adds one component; ids follow the hub's naming: unique_id from
// the device (stable per light), entity ID from the profile.
static cJSON *entity(cJSON *components, const dm_device_t *dev, const char *base, const char *platform,
                     const char *key, const char *name)
{
    char buf[128];
    cJSON *e = cJSON_AddObjectToObject(components, key);
    cJSON_AddStringToObject(e, "platform", platform);
    snprintf(buf, sizeof(buf), "%s_%s", base, key);
    cJSON_AddStringToObject(e, "unique_id", buf);
    snprintf(buf, sizeof(buf), "%s.doormutex_%s_%s", platform, dev->profile, key);
    for (char *p = buf; *p; p++) {
        if (*p == '-') {
            *p = '_';
        }
    }
    cJSON_AddStringToObject(e, "default_entity_id", buf);
    cJSON_AddStringToObject(e, "name", name);
    return e;
}

// number adds one of the settings as a number entity. Its command is
// retained: a light asleep in away mode takes it at its next look (and
// clears it). The value shown is the one the light reports.
static void number(cJSON *components, const dm_device_t *dev, const char *base, const dm_topics_t *t, const char *key,
                   const char *name, const char *icon, double min, double max, double step, const char *unit,
                   bool slider)
{
    char buf[128];
    cJSON *e = entity(components, dev, base, "number", key, name);
    cJSON_AddStringToObject(e, "icon", icon);
    cJSON_AddStringToObject(e, "entity_category", "config");
    snprintf(buf, sizeof(buf), "%s/%s", t->set, key);
    cJSON_AddStringToObject(e, "command_topic", buf);
    cJSON_AddBoolToObject(e, "retain", true);
    snprintf(buf, sizeof(buf), "{{ value_json.settings.%s }}", key);
    cJSON_AddStringToObject(e, "value_template", buf);
    cJSON_AddNumberToObject(e, "min", min);
    cJSON_AddNumberToObject(e, "max", max);
    cJSON_AddNumberToObject(e, "step", step);
    if (unit != NULL) {
        cJSON_AddStringToObject(e, "unit_of_measurement", unit);
    }
    cJSON_AddStringToObject(e, "mode", slider ? "slider" : "box");
}

size_t dm_discovery(const dm_device_t *dev, char *topic, size_t topic_cap, char *out, size_t cap)
{
    dm_topics_t t;
    dm_topics(dev, &t);
    char base[48];
    snprintf(base, sizeof(base), "%s", dev->id);
    for (char *p = base; *p; p++) {
        if (*p == '-') {
            *p = '_';
        }
    }
    snprintf(topic, topic_cap, "%s/device/%s/config", dev->discovery_prefix, base);

    cJSON *root = cJSON_CreateObject();
    cJSON *device = cJSON_AddObjectToObject(root, "device");
    cJSON *ids = cJSON_AddArrayToObject(device, "identifiers");
    cJSON_AddItemToArray(ids, cJSON_CreateString(base));
    char name[64];
    snprintf(name, sizeof(name), "DoorMutex light %s", dev->profile);
    cJSON_AddStringToObject(device, "name", name);
    cJSON_AddStringToObject(device, "manufacturer", "DoorMutex");
    cJSON_AddStringToObject(device, "model", dev->model);
    cJSON_AddStringToObject(device, "sw_version", dev->firmware);
    if (dev->board != NULL) {
        cJSON_AddStringToObject(device, "hw_version", dev->board);
    }
    // Link the light to its profile's hub device in HA's device page.
    char via[48];
    snprintf(via, sizeof(via), "doormutex_%s", dev->profile);
    for (char *p = via; *p; p++) {
        if (*p == '-') {
            *p = '_';
        }
    }
    cJSON_AddStringToObject(device, "via_device", via);

    cJSON *origin = cJSON_AddObjectToObject(root, "origin");
    cJSON_AddStringToObject(origin, "name", "DoorMutex firmware");
    cJSON_AddStringToObject(origin, "sw_version", dev->firmware);
    cJSON_AddStringToObject(origin, "support_url", SUPPORT_URL);

    cJSON_AddStringToObject(root, "availability_topic", t.online);
    cJSON_AddStringToObject(root, "state_topic", t.telemetry);
    cJSON_AddNumberToObject(root, "qos", 1);

    cJSON *c = cJSON_AddObjectToObject(root, "components");
    cJSON *e = entity(c, dev, base, "sensor", "battery", "Battery");
    cJSON_AddStringToObject(e, "device_class", "battery");
    cJSON_AddStringToObject(e, "state_class", "measurement");
    cJSON_AddStringToObject(e, "unit_of_measurement", "%");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.battery }}");
    cJSON_AddStringToObject(e, "json_attributes_topic", t.telemetry);
    cJSON_AddStringToObject(e, "json_attributes_template", "{{ (value_json.gauge or {}) | tojson }}");

    e = entity(c, dev, base, "sensor", "battery_voltage", "Battery voltage");
    cJSON_AddStringToObject(e, "device_class", "voltage");
    cJSON_AddStringToObject(e, "state_class", "measurement");
    cJSON_AddStringToObject(e, "unit_of_measurement", "V");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.voltage }}");

    // Only a gauge with a sense resistor (PCB) knows it; "unknown" otherwise.
    e = entity(c, dev, base, "sensor", "battery_current", "Battery current");
    cJSON_AddStringToObject(e, "device_class", "current");
    cJSON_AddStringToObject(e, "state_class", "measurement");
    cJSON_AddStringToObject(e, "unit_of_measurement", "mA");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.current }}");

    e = entity(c, dev, base, "binary_sensor", "charging", "Charging");
    cJSON_AddStringToObject(e, "device_class", "battery_charging");
    cJSON_AddStringToObject(e, "value_template", "{{ 'ON' if value_json.charging else 'OFF' }}");

    e = entity(c, dev, base, "binary_sensor", "charger_fault", "Charger fault");
    cJSON_AddStringToObject(e, "device_class", "problem");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ 'ON' if value_json.charger_fault else 'OFF' }}");

    e = entity(c, dev, base, "binary_sensor", "usb_power", "USB power");
    cJSON_AddStringToObject(e, "device_class", "plug");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ 'ON' if value_json.usb else 'OFF' }}");

    e = entity(c, dev, base, "sensor", "rssi", "Wi-Fi signal");
    cJSON_AddStringToObject(e, "device_class", "signal_strength");
    cJSON_AddStringToObject(e, "state_class", "measurement");
    cJSON_AddStringToObject(e, "unit_of_measurement", "dBm");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.rssi }}");

    e = entity(c, dev, base, "sensor", "illuminance", "Illuminance");
    cJSON_AddStringToObject(e, "device_class", "illuminance");
    cJSON_AddStringToObject(e, "state_class", "measurement");
    cJSON_AddStringToObject(e, "unit_of_measurement", "lx");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.lux }}");

    e = entity(c, dev, base, "sensor", "light_fault", "Light fault");
    cJSON_AddStringToObject(e, "icon", "mdi:traffic-light-outline");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.fault }}");

    // Why the light last started; after a watchdog restart the outage it
    // saw comes along as attributes.
    e = entity(c, dev, base, "sensor", "last_restart", "Last restart");
    cJSON_AddStringToObject(e, "icon", "mdi:restart-alert");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.reset }}");
    cJSON_AddStringToObject(e, "json_attributes_topic", t.telemetry);
    cJSON_AddStringToObject(e, "json_attributes_template", "{{ (value_json.outage or {}) | tojson }}");

    // Asleep in away mode the light hears no command until its next look.
    e = entity(c, dev, base, "binary_sensor", "sleeping", "Sleeping");
    cJSON_AddStringToObject(e, "icon", "mdi:sleep");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ 'ON' if value_json.sleep else 'OFF' }}");

    e = entity(c, dev, base, "sensor", "firmware_update", "Firmware update");
    cJSON_AddStringToObject(e, "icon", "mdi:download");
    cJSON_AddStringToObject(e, "entity_category", "diagnostic");
    cJSON_AddStringToObject(e, "value_template", "{{ value_json.ota }}");

    e = entity(c, dev, base, "button", "identify", "Identify");
    cJSON_AddStringToObject(e, "device_class", "identify");
    cJSON_AddStringToObject(e, "entity_category", "config");
    cJSON_AddStringToObject(e, "command_topic", t.cmd);
    cJSON_AddStringToObject(e, "payload_press", "identify");

    e = entity(c, dev, base, "button", "restart", "Restart");
    cJSON_AddStringToObject(e, "device_class", "restart");
    cJSON_AddStringToObject(e, "entity_category", "config");
    cJSON_AddStringToObject(e, "command_topic", t.cmd);
    cJSON_AddStringToObject(e, "payload_press", "restart");

    // The latest release for this board; the light keeps the firmware it
    // runs if the new one is the same or never reaches the hub.
    e = entity(c, dev, base, "button", "update", "Update firmware");
    cJSON_AddStringToObject(e, "device_class", "update");
    cJSON_AddStringToObject(e, "entity_category", "config");
    cJSON_AddStringToObject(e, "command_topic", t.cmd);
    cJSON_AddStringToObject(e, "payload_press", "ota latest");

    // What depends on the place, the lenses and the cell (dm_config_tunable).
    number(c, dev, base, &t, "brightness", "Brightness", "mdi:brightness-6", 1, 100, 1, "%", true);
    number(c, dev, base, &t, "brightness_dark", "Brightness in the dark", "mdi:brightness-4", 5, 100, 1, "%", true);
    number(c, dev, base, &t, "level_red", "Red level", "mdi:circle-slice-8", 5, 100, 1, "%", true);
    number(c, dev, base, &t, "level_yellow", "Yellow level", "mdi:circle-slice-8", 5, 100, 1, "%", true);
    number(c, dev, base, &t, "level_green", "Green level", "mdi:circle-slice-8", 5, 100, 1, "%", true);
    number(c, dev, base, &t, "sensor_factor", "Light sensor factor", "mdi:brightness-auto", 0.1, 100, 0.1, NULL, false);
    number(c, dev, base, &t, "away_poll", "Away: look every", "mdi:sleep", 0, DM_AWAY_POLL_MAX, 10, "s", false);
    number(c, dev, base, &t, "cell_mah", "Cell capacity", "mdi:battery-outline", 500, 10000, 50, "mAh", false);

    return print_into(root, out, cap);
}
