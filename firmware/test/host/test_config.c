#include "check.h"
#include "dm_config.h"
#include "dm_pattern.h"

void test_config(void)
{
    dm_config_t c;
    dm_config_defaults(&c);
    CHECK_STR(c.profile, "office");
    CHECK_STR(c.base_topic, "doormutex");
    CHECK(!dm_config_ready(&c));

    CHECK_INT(dm_config_set(&c, "mqtt_url", "mqtt://broker.local:1883"), DM_CONFIG_OK);
    CHECK(dm_config_ready(&c));
    CHECK_INT(dm_config_set(&c, "mqtt_url", "http://broker"), DM_CONFIG_INVALID);
    CHECK_STR(c.mqtt_url, "mqtt://broker.local:1883");
    CHECK_INT(dm_config_set(&c, "profile", "teen"), DM_CONFIG_OK);
    CHECK_INT(dm_config_set(&c, "profile", "Teen Room"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&c, "profile", "a/b"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&c, "brightness", "100"), DM_CONFIG_OK);
    CHECK_INT(c.brightness, 100);
    CHECK_INT(dm_config_set(&c, "brightness", "0"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&c, "brightness", "50%"), DM_CONFIG_INVALID);
    // Away mode: two minutes between looks unless told otherwise; 0 switches it off.
    CHECK_INT(c.away_poll_s, 120);
    CHECK_INT(dm_config_set(&c, "away_poll", "600"), DM_CONFIG_OK);
    CHECK_INT(c.away_poll_s, 600);
    CHECK_INT(dm_config_set(&c, "away_poll", "0"), DM_CONFIG_OK);
    CHECK_INT(c.away_poll_s, 0);
    CHECK_INT(dm_config_set(&c, "away_poll", "29"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&c, "away_poll", "3601"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&c, "away_poll", "2 min"), DM_CONFIG_INVALID);
    CHECK_INT(c.away_poll_s, 0);
    char poll[8];
    CHECK_INT(dm_config_get(&c, "away_poll", true, poll, sizeof(poll)), DM_CONFIG_OK);
    CHECK_STR(poll, "0");
    CHECK_INT(dm_config_set(&c, "away_poll", ""), DM_CONFIG_OK);
    CHECK_INT(c.away_poll_s, 120);
    CHECK_INT(dm_config_set(&c, "colour", "red"), DM_CONFIG_UNKNOWN_KEY);

    // What a light ships with: bright rather than dim, half of it in the dark.
    dm_config_t d;
    dm_config_defaults(&d);
    CHECK_INT(d.brightness, 100);
    CHECK_INT(d.brightness_dark, 50);
    CHECK_INT(d.level_red, 100);
    CHECK_INT(d.level_yellow, 100);
    CHECK_INT(d.level_green, 100);
    CHECK_INT(d.sensor_factor_x10, 10);
    CHECK_INT(d.cell_mah, 3000);
    // The values that depend on the place, the lenses and the cell.
    CHECK_INT(dm_config_set(&d, "brightness_dark", "25"), DM_CONFIG_OK);
    CHECK_INT(d.brightness_dark, 25);
    CHECK_INT(dm_config_set(&d, "brightness_dark", "4"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "brightness_dark", "101"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "level_yellow", "53"), DM_CONFIG_OK);
    CHECK_INT(d.level_yellow, 53);
    CHECK_INT(d.level_red, 100);
    CHECK_INT(dm_config_set(&d, "level_green", "0"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "cell_mah", "3400"), DM_CONFIG_OK);
    CHECK_INT(d.cell_mah, 3400);
    CHECK_INT(dm_config_set(&d, "cell_mah", "499"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "cell_mah", "10001"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "cell_mah", "3400 mAh"), DM_CONFIG_INVALID);
    // The sensor's factor takes one digit behind the point.
    CHECK_INT(dm_config_set(&d, "sensor_factor", "25"), DM_CONFIG_OK);
    CHECK_INT(d.sensor_factor_x10, 250);
    CHECK_INT(dm_config_set(&d, "sensor_factor", "2.5"), DM_CONFIG_OK);
    CHECK_INT(d.sensor_factor_x10, 25);
    char f[8];
    CHECK_INT(dm_config_get(&d, "sensor_factor", true, f, sizeof(f)), DM_CONFIG_OK);
    CHECK_STR(f, "2.5");
    CHECK_INT(dm_config_set(&d, "sensor_factor", "100"), DM_CONFIG_OK);
    CHECK_INT(dm_config_get(&d, "sensor_factor", true, f, sizeof(f)), DM_CONFIG_OK);
    CHECK_STR(f, "100");
    CHECK_INT(dm_config_set(&d, "sensor_factor", "0"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "sensor_factor", "100.1"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "sensor_factor", "2.55"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "sensor_factor", "2."), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "sensor_factor", ".5"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "sensor_factor", "-1"), DM_CONFIG_INVALID);
    CHECK_INT(d.sensor_factor_x10, 1000);
    // Home Assistant sends whole numbers as "80.0" at times.
    CHECK_INT(dm_config_set(&d, "brightness", "80.0"), DM_CONFIG_OK);
    CHECK_INT(d.brightness, 80);
    CHECK_INT(dm_config_set(&d, "brightness", "80.5"), DM_CONFIG_INVALID);
    CHECK_INT(dm_config_set(&d, "brightness", "999999999999"), DM_CONFIG_INVALID);

    // Over MQTT: these values only, never the way to the broker.
    CHECK(dm_config_tunable("brightness"));
    CHECK(dm_config_tunable("brightness_dark"));
    CHECK(dm_config_tunable("level_red"));
    CHECK(dm_config_tunable("sensor_factor"));
    CHECK(dm_config_tunable("away_poll"));
    CHECK(dm_config_tunable("cell_mah"));
    CHECK(!dm_config_tunable("mqtt_url"));
    CHECK(!dm_config_tunable("mqtt_pass"));
    CHECK(!dm_config_tunable("profile"));
    CHECK(!dm_config_tunable("ntp"));
    CHECK_INT(dm_config_set_remote(&d, "mqtt_url", "mqtt://elsewhere"), DM_CONFIG_UNKNOWN_KEY);
    CHECK_STR(d.mqtt_url, "");
    CHECK_INT(dm_config_set_remote(&d, "profile", "teen"), DM_CONFIG_UNKNOWN_KEY);
    CHECK_INT(dm_config_set_remote(&d, "brightness", "60"), DM_CONFIG_OK);
    CHECK_INT(d.brightness, 60);
    // An empty message is what clearing a retained one looks like: not a reset.
    CHECK_INT(dm_config_set_remote(&d, "brightness", ""), DM_CONFIG_INVALID);
    CHECK_INT(d.brightness, 60);
    CHECK_INT(dm_config_set_remote(&d, "brightness", "0"), DM_CONFIG_INVALID);
    // A slider from 0 to 3600 has no gap: below the minimum is the minimum.
    CHECK_INT(dm_config_set_remote(&d, "away_poll", "10"), DM_CONFIG_OK);
    CHECK_INT(d.away_poll_s, DM_AWAY_POLL_MIN);
    CHECK_INT(dm_config_set_remote(&d, "away_poll", "0"), DM_CONFIG_OK);
    CHECK_INT(d.away_poll_s, 0);
    CHECK_INT(dm_config_set_remote(&d, "away_poll", "900.0"), DM_CONFIG_OK);
    CHECK_INT(d.away_poll_s, 900);
    CHECK_INT(dm_config_set_remote(&d, "away_poll", "3601"), DM_CONFIG_INVALID);

    // A board's own defaults: PCB v1 behind its pinhole.
    dm_config_board_t pcb = {.sensor_factor_x10 = 250, .level_green = 80};
    dm_config_board(&pcb);
    dm_config_defaults(&d);
    CHECK_INT(d.sensor_factor_x10, 250);
    CHECK_INT(d.level_green, 80);
    CHECK_INT(d.brightness, 100);     // 0 in the board's list: the general default
    CHECK_INT(d.brightness_dark, 50);
    CHECK_INT(dm_config_set(&d, "sensor_factor", "1"), DM_CONFIG_OK);
    CHECK_INT(dm_config_set(&d, "sensor_factor", ""), DM_CONFIG_OK); // reset: the board's value
    CHECK_INT(d.sensor_factor_x10, 250);
    dm_config_board(NULL);
    dm_config_defaults(&d);
    CHECK_INT(d.sensor_factor_x10, 10);
    CHECK_INT(d.level_green, 100);

    // Empty resets to the default.
    CHECK_INT(dm_config_set(&c, "profile", ""), DM_CONFIG_OK);
    CHECK_STR(c.profile, "office");

    // Secrets are masked in `show`.
    char out[128];
    CHECK_INT(dm_config_set(&c, "mqtt_pass", "hunter2 with space"), DM_CONFIG_OK);
    CHECK_INT(dm_config_get(&c, "mqtt_pass", true, out, sizeof(out)), DM_CONFIG_OK);
    CHECK_STR(out, "***");
    CHECK_INT(dm_config_get(&c, "mqtt_pass", false, out, sizeof(out)), DM_CONFIG_OK);
    CHECK_STR(out, "hunter2 with space");
    for (size_t i = 0; i < dm_config_key_count; i++) {
        CHECK_INT(dm_config_get(&c, dm_config_keys[i], true, out, sizeof(out)), DM_CONFIG_OK);
        // NVS rejects longer keys (ESP_ERR_NVS_KEY_TOO_LONG): nothing would be saved.
        CHECK(strlen(dm_config_nvs_keys[i]) <= 15);
    }
    char longv[200];
    memset(longv, 'x', sizeof(longv) - 1);
    longv[sizeof(longv) - 1] = '\0';
    CHECK_INT(dm_config_set(&c, "mqtt_user", longv), DM_CONFIG_INVALID);

    // Console lines.
    dm_cmd_t cmd;
    dm_console_parse("  set mqtt_pass hunter2 with space\r\n", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_SET);
    CHECK_STR(cmd.key, "mqtt_pass");
    CHECK_STR(cmd.value, "hunter2 with space");
    dm_console_parse("set profile", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_SET);
    CHECK_STR(cmd.value, "");
    dm_console_parse("set", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_UNKNOWN);
    dm_console_parse("show\n", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_SHOW);
    dm_console_parse("\r\n", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_NONE);
    dm_console_parse("lamps ryg\n", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_LAMPS);
    CHECK_STR(cmd.key, "ryg");
    dm_console_parse("lamps", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_LAMPS);
    CHECK_STR(cmd.key, "");
    CHECK_INT(dm_lamps_parse("ryg"), DM_LAMP_RED | DM_LAMP_YELLOW | DM_LAMP_GREEN);
    CHECK_INT(dm_lamps_parse("y"), DM_LAMP_YELLOW);
    CHECK_INT(dm_lamps_parse("gr"), DM_LAMP_RED | DM_LAMP_GREEN);
    CHECK_INT(dm_lamps_parse("all"), DM_LAMP_RED | DM_LAMP_YELLOW | DM_LAMP_GREEN);
    CHECK_INT(dm_lamps_parse("off"), 0);
    CHECK_INT(dm_lamps_parse("auto"), DM_LAMPS_AUTO);
    CHECK_INT(dm_lamps_parse(""), DM_LAMPS_AUTO);
    CHECK_INT(dm_lamps_parse("rx"), DM_LAMPS_INVALID);
    dm_console_parse("factory-reset", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_FACTORY_RESET);
    dm_console_parse("identify", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_IDENTIFY);
    dm_console_parse("eink\r\n", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_EINK);
    dm_console_parse("ota", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_OTA);
    CHECK_STR(cmd.value, "");
    dm_console_parse("ota  0.5.0\r\n", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_OTA);
    CHECK_STR(cmd.value, "0.5.0");
    dm_console_parse("ota https://example.org/doormutex-firmware-pcb-v1.bin", &cmd);
    CHECK_STR(cmd.value, "https://example.org/doormutex-firmware-pcb-v1.bin");
    dm_console_parse("nap", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_NAP);
    CHECK_INT(dm_nap_parse(cmd.key), DM_NAP_DEFAULT_S);
    dm_console_parse("nap 90", &cmd);
    CHECK_INT(dm_nap_parse(cmd.key), 90);
    CHECK_INT(dm_nap_parse("4"), -1);
    CHECK_INT(dm_nap_parse("3601"), -1);
    CHECK_INT(dm_nap_parse("soon"), -1);
    dm_console_parse("reboot", &cmd);
    CHECK_INT(cmd.kind, DM_CMD_UNKNOWN);
}
