#include "dm_config.h"
#include "dm_pattern.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const dm_config_keys[] = {
    "mqtt_url",        "mqtt_user", "mqtt_pass",    "profile",     "base_topic",    "discovery_prefix", "ntp",
    "brightness",      "brightness_dark", "level_red", "level_yellow", "level_green", "sensor_factor",   "away_poll",
    "cell_mah",
};
const size_t dm_config_key_count = sizeof(dm_config_keys) / sizeof(dm_config_keys[0]);
// NVS keys are at most 15 characters, so the long ones get a short name.
const char *const dm_config_nvs_keys[] = {
    "mqtt_url",        "mqtt_user", "mqtt_pass",    "profile",     "base_topic",    "disc_prefix",      "ntp",
    "brightness",      "bright_dark",     "level_red", "level_yellow", "level_green", "sensor_factor",   "away_poll",
    "cell_mah",
};
_Static_assert(sizeof(dm_config_nvs_keys) == sizeof(dm_config_keys), "one NVS key per setting");

static dm_config_board_t board;

void dm_config_board(const dm_config_board_t *b)
{
    if (b != NULL) {
        board = *b;
    } else {
        memset(&board, 0, sizeof(board));
    }
}

void dm_config_defaults(dm_config_t *c)
{
    memset(c, 0, sizeof(*c));
    strcpy(c->profile, "office");
    strcpy(c->base_topic, "doormutex");
    strcpy(c->discovery_prefix, "homeassistant");
    strcpy(c->ntp, "pool.ntp.org");
    // Bright rather than dim: a lamp that is too weak looks broken before
    // anybody finds the setting, one that is too bright looks like a lamp.
    c->brightness = board.brightness ? board.brightness : 100;
    c->brightness_dark = board.brightness_dark ? board.brightness_dark : 50;
    c->level_red = board.level_red ? board.level_red : 100;
    c->level_yellow = board.level_yellow ? board.level_yellow : 100;
    c->level_green = board.level_green ? board.level_green : 100;
    c->sensor_factor_x10 = board.sensor_factor_x10 ? board.sensor_factor_x10 : 10;
    c->away_poll_s = 120;
    c->cell_mah = board.cell_mah ? board.cell_mah : 3000;
}

// tenths reads a non-negative decimal number with at most one digit behind
// the point ("25", "2.5", "80.0") as tenths; -1 for anything else.
static long tenths(const char *s)
{
    if (*s < '0' || *s > '9') {
        return -1;
    }
    long v = 0;
    for (; *s >= '0' && *s <= '9'; s++) {
        v = v * 10 + (*s - '0');
        if (v > 100000) {
            return -1;
        }
    }
    v *= 10;
    if (*s == '.') {
        s++;
        if (*s < '0' || *s > '9') {
            return -1;
        }
        v += *s - '0';
        s++;
        while (*s == '0') {
            s++; // "80.00"
        }
    }
    return *s == '\0' ? v : -1;
}

// whole reads a whole number in [min, max] ("80", also "80.0" as Home
// Assistant may send it); false for anything else.
static bool whole(const char *s, long min, long max, long *out)
{
    long t = tenths(s);
    if (t < 0 || t % 10 != 0 || t / 10 < min || t / 10 > max) {
        return false;
    }
    *out = t / 10;
    return true;
}

typedef struct {
    const char *key;
    size_t offset;
    bool wide; // uint16_t, else uint8_t
    long min, max;
} number_t;

#define OFF(field) offsetof(dm_config_t, field)
static const number_t numbers[] = {
    {"brightness", OFF(brightness), false, 1, 100},     {"brightness_dark", OFF(brightness_dark), false, 5, 100},
    {"level_red", OFF(level_red), false, 5, 100},       {"level_yellow", OFF(level_yellow), false, 5, 100},
    {"level_green", OFF(level_green), false, 5, 100},   {"cell_mah", OFF(cell_mah), true, 500, 10000},
};

static const number_t *number(const char *key)
{
    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++) {
        if (strcmp(key, numbers[i].key) == 0) {
            return &numbers[i];
        }
    }
    return NULL;
}

static long number_get(const dm_config_t *c, const number_t *n)
{
    const uint8_t *p = (const uint8_t *)c + n->offset;
    return n->wide ? *(const uint16_t *)(const void *)p : *p;
}

static void number_put(dm_config_t *c, const number_t *n, long v)
{
    uint8_t *p = (uint8_t *)c + n->offset;
    if (n->wide) {
        *(uint16_t *)(void *)p = (uint16_t)v;
    } else {
        *p = (uint8_t)v;
    }
}

bool dm_config_tunable(const char *key)
{
    return number(key) != NULL || strcmp(key, "sensor_factor") == 0 || strcmp(key, "away_poll") == 0;
}

int dm_config_set_remote(dm_config_t *c, const char *key, const char *value)
{
    if (!dm_config_tunable(key)) {
        return DM_CONFIG_UNKNOWN_KEY;
    }
    if (value == NULL || *value == '\0') {
        return DM_CONFIG_INVALID;
    }
    if (strcmp(key, "away_poll") == 0) {
        long v;
        if (whole(value, 1, DM_AWAY_POLL_MIN - 1, &v)) {
            c->away_poll_s = DM_AWAY_POLL_MIN;
            return DM_CONFIG_OK;
        }
    }
    return dm_config_set(c, key, value);
}

static bool has_prefix(const char *s, const char *p)
{
    return strncmp(s, p, strlen(p)) == 0;
}

// topic_segment: profile and topic names are lower-case words, like the hub's.
static bool topic_segment(const char *s)
{
    if (*s == '\0') {
        return false;
    }
    for (; *s; s++) {
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) {
            return false;
        }
    }
    return true;
}

static int set_string(char *dst, size_t cap, const char *value)
{
    if (strlen(value) >= cap) {
        return DM_CONFIG_INVALID;
    }
    strcpy(dst, value);
    return DM_CONFIG_OK;
}

int dm_config_set(dm_config_t *c, const char *key, const char *value)
{
    dm_config_t def;
    dm_config_defaults(&def);
    bool reset = value == NULL || *value == '\0';

    if (strcmp(key, "mqtt_url") == 0) {
        if (!reset && !has_prefix(value, "mqtt://") && !has_prefix(value, "mqtts://") && !has_prefix(value, "ws://") &&
            !has_prefix(value, "wss://")) {
            return DM_CONFIG_INVALID;
        }
        return set_string(c->mqtt_url, sizeof(c->mqtt_url), reset ? def.mqtt_url : value);
    }
    if (strcmp(key, "mqtt_user") == 0) {
        return set_string(c->mqtt_user, sizeof(c->mqtt_user), reset ? def.mqtt_user : value);
    }
    if (strcmp(key, "mqtt_pass") == 0) {
        return set_string(c->mqtt_pass, sizeof(c->mqtt_pass), reset ? def.mqtt_pass : value);
    }
    if (strcmp(key, "profile") == 0 || strcmp(key, "base_topic") == 0 || strcmp(key, "discovery_prefix") == 0) {
        char *dst = key[0] == 'p' ? c->profile : key[0] == 'b' ? c->base_topic : c->discovery_prefix;
        const char *d = key[0] == 'p' ? def.profile : key[0] == 'b' ? def.base_topic : def.discovery_prefix;
        if (!reset && !topic_segment(value)) {
            return DM_CONFIG_INVALID;
        }
        return set_string(dst, sizeof(c->profile), reset ? d : value);
    }
    if (strcmp(key, "ntp") == 0) {
        return set_string(c->ntp, sizeof(c->ntp), reset ? def.ntp : value);
    }
    const number_t *n = number(key);
    if (n != NULL) {
        long v = number_get(&def, n);
        if (!reset && !whole(value, n->min, n->max, &v)) {
            return DM_CONFIG_INVALID;
        }
        number_put(c, n, v);
        return DM_CONFIG_OK;
    }
    if (strcmp(key, "sensor_factor") == 0) {
        long v = def.sensor_factor_x10;
        if (!reset) {
            v = tenths(value);
            if (v < 1 || v > 1000) {
                return DM_CONFIG_INVALID;
            }
        }
        c->sensor_factor_x10 = (uint16_t)v;
        return DM_CONFIG_OK;
    }
    if (strcmp(key, "away_poll") == 0) {
        long v = def.away_poll_s;
        if (!reset && !whole(value, 0, DM_AWAY_POLL_MAX, &v)) {
            return DM_CONFIG_INVALID;
        }
        if (v != 0 && v < DM_AWAY_POLL_MIN) {
            return DM_CONFIG_INVALID;
        }
        c->away_poll_s = (uint16_t)v;
        return DM_CONFIG_OK;
    }
    return DM_CONFIG_UNKNOWN_KEY;
}

bool dm_config_ready(const dm_config_t *c)
{
    return c->mqtt_url[0] != '\0' && c->profile[0] != '\0';
}

int dm_config_get(const dm_config_t *c, const char *key, bool mask, char *out, size_t cap)
{
    const char *v = NULL;
    if (strcmp(key, "mqtt_url") == 0) {
        v = c->mqtt_url;
    } else if (strcmp(key, "mqtt_user") == 0) {
        v = c->mqtt_user;
    } else if (strcmp(key, "mqtt_pass") == 0) {
        v = mask && c->mqtt_pass[0] ? "***" : c->mqtt_pass;
    } else if (strcmp(key, "profile") == 0) {
        v = c->profile;
    } else if (strcmp(key, "base_topic") == 0) {
        v = c->base_topic;
    } else if (strcmp(key, "discovery_prefix") == 0) {
        v = c->discovery_prefix;
    } else if (strcmp(key, "ntp") == 0) {
        v = c->ntp;
    } else if (number(key) != NULL) {
        snprintf(out, cap, "%ld", number_get(c, number(key)));
        return DM_CONFIG_OK;
    } else if (strcmp(key, "sensor_factor") == 0) {
        if (c->sensor_factor_x10 % 10 == 0) {
            snprintf(out, cap, "%u", c->sensor_factor_x10 / 10);
        } else {
            snprintf(out, cap, "%u.%u", c->sensor_factor_x10 / 10, c->sensor_factor_x10 % 10);
        }
        return DM_CONFIG_OK;
    } else if (strcmp(key, "away_poll") == 0) {
        snprintf(out, cap, "%u", c->away_poll_s);
        return DM_CONFIG_OK;
    } else {
        return DM_CONFIG_UNKNOWN_KEY;
    }
    snprintf(out, cap, "%s", v);
    return DM_CONFIG_OK;
}

void dm_console_parse(const char *line, dm_cmd_t *cmd)
{
    memset(cmd, 0, sizeof(*cmd));
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    char buf[sizeof(cmd->key) + sizeof(cmd->value) + 16];
    snprintf(buf, sizeof(buf), "%s", line);
    size_t n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\r' || buf[n - 1] == '\n' || buf[n - 1] == ' ')) {
        buf[--n] = '\0';
    }
    if (n == 0) {
        cmd->kind = DM_CMD_NONE;
        return;
    }
    char *rest = strchr(buf, ' ');
    if (rest != NULL) {
        *rest++ = '\0';
        while (*rest == ' ') {
            rest++;
        }
    }
    if (strcmp(buf, "help") == 0 || strcmp(buf, "?") == 0) {
        cmd->kind = DM_CMD_HELP;
    } else if (strcmp(buf, "show") == 0) {
        cmd->kind = DM_CMD_SHOW;
    } else if (strcmp(buf, "restart") == 0) {
        cmd->kind = DM_CMD_RESTART;
    } else if (strcmp(buf, "factory-reset") == 0) {
        cmd->kind = DM_CMD_FACTORY_RESET;
    } else if (strcmp(buf, "identify") == 0) {
        cmd->kind = DM_CMD_IDENTIFY;
    } else if (strcmp(buf, "eink") == 0) {
        cmd->kind = DM_CMD_EINK;
    } else if (strcmp(buf, "lamps") == 0) {
        cmd->kind = DM_CMD_LAMPS;
        snprintf(cmd->key, sizeof(cmd->key), "%s", rest != NULL ? rest : "");
    } else if (strcmp(buf, "nap") == 0) {
        cmd->kind = DM_CMD_NAP;
        snprintf(cmd->key, sizeof(cmd->key), "%s", rest != NULL ? rest : "");
    } else if (strcmp(buf, "ota") == 0) {
        cmd->kind = DM_CMD_OTA;
        snprintf(cmd->value, sizeof(cmd->value), "%s", rest != NULL ? rest : "");
    } else if (strcmp(buf, "set") == 0 && rest != NULL && *rest != '\0') {
        // set KEY [VALUE…] – the value is the rest of the line (may contain
        // spaces, e.g. a password); no value resets the key.
        cmd->kind = DM_CMD_SET;
        char *val = strchr(rest, ' ');
        if (val != NULL) {
            *val++ = '\0';
            while (*val == ' ') {
                val++;
            }
            snprintf(cmd->value, sizeof(cmd->value), "%s", val);
        }
        snprintf(cmd->key, sizeof(cmd->key), "%s", rest);
    } else {
        cmd->kind = DM_CMD_UNKNOWN;
    }
}

int dm_lamps_parse(const char *arg)
{
    if (arg == NULL || arg[0] == '\0' || strcmp(arg, "auto") == 0) {
        return DM_LAMPS_AUTO;
    }
    if (strcmp(arg, "off") == 0) {
        return 0;
    }
    if (strcmp(arg, "all") == 0) {
        return DM_LAMP_RED | DM_LAMP_YELLOW | DM_LAMP_GREEN;
    }
    int mask = 0;
    for (const char *p = arg; *p != '\0'; p++) {
        switch (*p) {
        case 'r':
            mask |= DM_LAMP_RED;
            break;
        case 'y':
            mask |= DM_LAMP_YELLOW;
            break;
        case 'g':
            mask |= DM_LAMP_GREEN;
            break;
        default:
            return DM_LAMPS_INVALID;
        }
    }
    return mask;
}

int dm_nap_parse(const char *arg)
{
    if (arg == NULL || arg[0] == '\0') {
        return DM_NAP_DEFAULT_S;
    }
    char *end;
    long v = strtol(arg, &end, 10);
    return *end != '\0' || v < 5 || v > 3600 ? -1 : (int)v;
}
