#include "check.h"
#include "dm_away.h"
#include "dm_ota.h"

static const dm_away_cfg_t cfg = DM_AWAY_DEFAULTS;

// away: connected, the hub says away and off, nothing wrong.
static dm_away_in_t away_at(int64_t now_ms)
{
    return (dm_away_in_t){.now_ms = now_ms, .connected = true, .have_state = true, .fault = DM_FAULT_NONE,
                          .status = DM_STATUS_AWAY, .light = DM_LIGHT_OFF};
}

void test_away(void)
{
    dm_away_t a;
    dm_away_in_t in;

    // Awake and the office empties: the light waits half a minute, then sleeps.
    dm_away_init(&a, false, 0);
    in = away_at(100000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(129999);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(130000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP);

    // Back within that half minute: the wait starts again next time.
    dm_away_init(&a, false, 0);
    in = away_at(0);
    dm_away_step(&cfg, &a, &in);
    in = away_at(20000);
    in.status = DM_STATUS_FREE;
    in.light = DM_LIGHT_GREEN;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(40000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(69999);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(70000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP);

    // Never while something is going on, with USB power, or switched off.
    dm_away_init(&a, false, 0);
    in = away_at(0);
    dm_away_step(&cfg, &a, &in);
    in = away_at(60000);
    in.busy = true;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in.busy = false;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP);
    in.external_power = true;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in.external_power = false; // unplugged: the half minute counts from here
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(90000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP);
    dm_away_cfg_t off = cfg;
    off.poll_s = 0;
    CHECK_INT(dm_away_step(&off, &a, &in), DM_AWAY_STAY);

    // Away is the hub's word and nothing else: not a dark lamp in another
    // status, not a fault, not a lost connection.
    dm_away_init(&a, false, 0);
    in = away_at(0);
    in.status = DM_STATUS_FREE;
    dm_away_step(&cfg, &a, &in);
    in.now_ms = 60000;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(0);
    in.light = DM_LIGHT_YELLOW_BLINK;
    dm_away_step(&cfg, &a, &in);
    in.now_ms = 60000;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(0);
    in.fault = DM_FAULT_HUB_OFFLINE;
    dm_away_step(&cfg, &a, &in);
    in.now_ms = 60000;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(0);
    in.connected = false;
    dm_away_step(&cfg, &a, &in);
    in.now_ms = 60000;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);

    // A look: still away → asleep again as soon as the sign's frame had its time.
    dm_away_init(&a, true, 2);
    in = (dm_away_in_t){.now_ms = 1000, .fault = DM_FAULT_BOOTING};
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY); // not connected yet
    in = away_at(3000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    CHECK_INT(a.misses, 0); // the hub answered
    in = away_at(4499);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(4500);
    in.busy = true; // the sign is still drawing
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in.busy = false;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP);
    CHECK(a.looking);

    // A look: somebody is there → awake, and the next "away" waits the half minute again.
    dm_away_init(&a, true, 0);
    in = away_at(3000);
    in.status = DM_STATUS_WORKING;
    in.light = DM_LIGHT_YELLOW;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    CHECK(!a.looking);
    in = away_at(5000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(34999);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in = away_at(35000);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP);

    // A look: the hub's Last Will is there → awake, to blink yellow.
    dm_away_init(&a, true, 0);
    in = away_at(3000);
    in.fault = DM_FAULT_HUB_OFFLINE;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    CHECK(!a.looking);

    // A look without an answer: back to sleep after 20 s, twice; the third
    // time the light stays awake and the failsafe takes over.
    dm_away_init(&a, true, 0);
    in = (dm_away_in_t){.now_ms = 19999, .fault = DM_FAULT_BOOTING};
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    in.now_ms = 20000;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP_MISSED);
    CHECK_INT(a.misses, 1);
    dm_away_init(&a, true, 1);
    in.connected = true; // the broker answers, the hub's state is missing
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_SLEEP_MISSED);
    CHECK_INT(a.misses, 2);
    dm_away_init(&a, true, 2);
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    CHECK(!a.looking);
    in.now_ms = 600000;
    CHECK_INT(dm_away_step(&cfg, &a, &in), DM_AWAY_STAY);
    // After any other start the count does not carry over.
    dm_away_init(&a, false, 2);
    CHECK_INT(a.misses, 0);
}

void test_ota(void)
{
    const char *rel = "https://github.com/padalton/doormutex/releases";
    char url[DM_OTA_URL_MAX];
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "", url, sizeof(url)), DM_OTA_OK);
    CHECK_STR(url, "https://github.com/padalton/doormutex/releases/latest/download/doormutex-firmware-pcb-v1.bin");
    CHECK_INT(dm_ota_url(rel, "pcb-v1", NULL, url, sizeof(url)), DM_OTA_OK);
    CHECK_INT(dm_ota_url(rel, "devkit", "latest", url, sizeof(url)), DM_OTA_OK);
    CHECK_STR(url, "https://github.com/padalton/doormutex/releases/latest/download/doormutex-firmware-devkit.bin");
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "0.5.0", url, sizeof(url)), DM_OTA_OK);
    CHECK_STR(url, "https://github.com/padalton/doormutex/releases/download/v0.5.0/doormutex-firmware-pcb-v1.bin");
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "v1.2.0-rc1", url, sizeof(url)), DM_OTA_OK);
    CHECK_STR(url, "https://github.com/padalton/doormutex/releases/download/v1.2.0-rc1/doormutex-firmware-pcb-v1.bin");
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "https://example.org/fw.bin", url, sizeof(url)), DM_OTA_OK);
    CHECK_STR(url, "https://example.org/fw.bin");
    // No plain http, nothing that is neither a version nor an address.
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "http://example.org/fw.bin", url, sizeof(url)), DM_OTA_ERR_ARG);
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "https://", url, sizeof(url)), DM_OTA_ERR_ARG);
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "https://example.org/a b", url, sizeof(url)), DM_OTA_ERR_ARG);
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "newest", url, sizeof(url)), DM_OTA_ERR_ARG);
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "0.5.0/../x", url, sizeof(url)), DM_OTA_ERR_ARG);
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "v", url, sizeof(url)), DM_OTA_ERR_ARG);
    char small[40];
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "", small, sizeof(small)), DM_OTA_ERR_SPACE);
    CHECK_INT(dm_ota_url(rel, "pcb-v1", "https://example.org/a-rather-long-path/firmware.bin", small, sizeof(small)),
              DM_OTA_ERR_SPACE);

    CHECK_STR(dm_ota_board("doormutex-pcb-v1"), "pcb-v1");
    CHECK_STR(dm_ota_board("doormutex-devkit"), "devkit");
    CHECK(dm_ota_board("doormutex") == NULL); // images from before the boards had names
    CHECK(dm_ota_board("doormutex-") == NULL);
    CHECK(dm_ota_board("hello_world") == NULL);
    CHECK(dm_ota_board(NULL) == NULL);
}
