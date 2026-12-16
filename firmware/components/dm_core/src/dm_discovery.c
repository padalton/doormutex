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

    return print_into(root, out, cap);
}
