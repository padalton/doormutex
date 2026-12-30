#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "dm_battery.h"
#include "dm_gauge.h"

// The register values for PCB v1: 20 mΩ, the charger ends at 100 mA.
static void test_max17055(void)
{
    dm_max17055_cfg_t cfg = {.rsense_mohm = 20, .design_mah = 3000, .ichg_term_ma = 100, .vempty_mv = 3300, .model_id = 0};
    dm_max17055_regs_t r;
    CHECK(dm_max17055_regs(&cfg, &r));
    CHECK_INT(r.design_cap, 12000);  // 0.25 mAh per bit
    CHECK_INT(r.dqacc, 375);         // DesignCap / 32
    CHECK_INT(r.dpacc, 1379);        // dQAcc × 44138 / DesignCap
    CHECK_INT(r.ichg_term, 1280);    // 78.125 µA per bit
    CHECK_INT(r.vempty, 0xA561);     // 3.3 V / 3.88 V: the gauge's own reset value
    CHECK_INT(r.model_cfg, 0x8000);

    // The data sheet's reset value of IChgTerm: 0x0640 is 250 mA on 10 mΩ.
    cfg = (dm_max17055_cfg_t){.rsense_mohm = 10, .design_mah = 2000, .ichg_term_ma = 250, .vempty_mv = 3000, .model_id = 2};
    CHECK(dm_max17055_regs(&cfg, &r));
    CHECK_INT(r.ichg_term, 0x0640);
    CHECK_INT(r.design_cap, 4000); // 0.5 mAh per bit
    CHECK_INT(r.vempty, (300 << 7) | 97);
    CHECK_INT(r.model_cfg, 0x8020); // NCR/NCA cell

    // Nonsense and values that do not fit are refused.
    cfg = (dm_max17055_cfg_t){.rsense_mohm = 0, .design_mah = 3000, .ichg_term_ma = 100, .vempty_mv = 3300};
    CHECK(!dm_max17055_regs(&cfg, &r));
    cfg = (dm_max17055_cfg_t){.rsense_mohm = 20, .design_mah = 20000, .ichg_term_ma = 100, .vempty_mv = 3300};
    CHECK(!dm_max17055_regs(&cfg, &r)); // 80000 > 16 bits
    cfg = (dm_max17055_cfg_t){.rsense_mohm = 20, .design_mah = 3000, .ichg_term_ma = 100, .vempty_mv = 3300, .model_id = 16};
    CHECK(!dm_max17055_regs(&cfg, &r));

    CHECK_INT(dm_max17055_mv(0xC000), 3840); // 49152 × 78.125 µV
    CHECK_INT(dm_max17055_mv(0xFFFF), 5119);
    CHECK_INT(dm_max17055_mv(0), 0);
    // Table 9 of the data sheet: 78.125 µA per bit on 20 mΩ, 156.25 on 10 mΩ.
    CHECK_INT((int)(dm_max17055_ma(12800, 20) + 0.5f), 1000);          // 1 A into the cell
    CHECK_INT((int)(dm_max17055_ma((uint16_t)-128, 20) - 0.5f), -10);  // 10 mA out of it
    CHECK_INT((int)(dm_max17055_ma(6400, 10) + 0.5f), 1000);
    CHECK_INT((int)dm_max17055_ma(100, 0), 0);
    CHECK_INT((int)(dm_max17055_pct(0x4080) * 10.0f + 0.5f), 645); // 64.5 %
    CHECK_INT((int)dm_max17055_pct(0x6600), 100);                  // a bit above full: capped

    CHECK_INT(dm_max17055_mah(12000, 20), 3000); // 0.25 mAh per bit
    CHECK_INT(dm_max17055_mah(0xFFFF, 20), 16383);
    CHECK_INT(dm_max17055_mah(100, 0), 0);
    CHECK_INT((int)dm_max17055_pct(DM_MAX17055_FULL_SOC_THR_EZ), 80);

    CHECK_INT(dm_max17055_valrt(3600), 180 << 8); // 20 mV per bit, no lower limit
    CHECK_INT(dm_max17055_valrt(9000), 0xFF00);   // off
}

static void test_charger(void)
{
    // Charging follows the current into the cell, with a gap between on and off.
    CHECK(!dm_charging_from_current(false, true, 30.0f));
    CHECK(dm_charging_from_current(false, true, 50.0f));
    CHECK(dm_charging_from_current(true, true, 30.0f));
    CHECK(!dm_charging_from_current(true, true, 19.0f));
    CHECK(!dm_charging_from_current(true, true, -8.0f)); // the cell feeds the light
    CHECK(!dm_charging_from_current(true, false, 400.0f)); // no USB, no charge

    // CHG flashing at 2 Hz (it changes every 250 ms) is a fault ...
    dm_chg_blink_t b = {0};
    bool blink = false;
    for (int ms = 0; ms < 2000; ms += DM_CHG_SAMPLE_MS) {
        blink = dm_chg_blink_feed(&b, ms / 250 % 2 == 0);
        CHECK(!blink); // not before two seconds have been seen
    }
    for (int ms = 2000; ms < 4000; ms += DM_CHG_SAMPLE_MS) {
        blink = dm_chg_blink_feed(&b, ms / 250 % 2 == 0);
    }
    CHECK(blink);
    // ... and over once the pin rests again.
    for (int i = 0; i < 21; i++) {
        blink = dm_chg_blink_feed(&b, true);
    }
    CHECK(!blink);
    // Plugging in, and the charge ending right after: two changes, no fault.
    b = (dm_chg_blink_t){0};
    for (int i = 0; i < 40; i++) {
        blink = dm_chg_blink_feed(&b, !(i >= 25 && i < 33));
        CHECK(!blink);
    }
}

static void test_charge_done(void)
{
    // The office light on 2026-12-30: the charge ends at 107 mA, then nothing.
    dm_charge_done_t c = {0};
    CHECK(!dm_charge_done(&c, true, false, 107.0f, 4187, 0));
    CHECK(!dm_charge_done(&c, true, false, 15.0f, 4161, 1000));
    CHECK(!dm_charge_done(&c, true, false, 0.0f, 4150, 60999));
    CHECK(dm_charge_done(&c, true, false, 0.0f, 4150, 61000));
    CHECK(!dm_charge_done(&c, true, false, 0.0f, 4140, 62000)); // once
    CHECK(!dm_charge_done(&c, true, false, 0.0f, 4095, 63000)); // the cell relaxes ...
    CHECK(!dm_charge_done(&c, true, false, 0.0f, 4101, 200000));
    CHECK(!dm_charge_done(&c, true, false, 0.0f, 4101, 300000)); // ... and it is still once
    // Plugged in again, or recharged: again.
    CHECK(!dm_charge_done(&c, false, false, -8.0f, 4110, 301000));
    CHECK(!dm_charge_done(&c, true, false, -2.0f, 4113, 302000)); // the charger has not started yet
    CHECK(!dm_charge_done(&c, true, false, 122.0f, 4187, 304000));
    CHECK(!dm_charge_done(&c, true, false, 0.0f, 4149, 500000));
    CHECK(dm_charge_done(&c, true, false, 0.0f, 4140, 560000));

    // Not on the cell, not with a fault, not when a charge pauses half-way.
    c = (dm_charge_done_t){0};
    for (int64_t t = 0; t < 200000; t += 1000) {
        CHECK(!dm_charge_done(&c, false, false, 0.0f, 4150, t));
        CHECK(!dm_charge_done(&c, true, true, 0.0f, 4150, t));
        CHECK(!dm_charge_done(&c, true, false, 0.0f, 3900, t));
        CHECK(!dm_charge_done(&c, true, false, -40.0f, 4150, t));
    }
}

static void test_charge_learn(void)
{
    CHECK(dm_charge_learn(64.0f, 85.0f));
    CHECK(dm_charge_learn(58.0f, 78.0f));  // the second light on 2026-12-30: stayed at 58 %
    CHECK(!dm_charge_learn(58.0f, 60.0f)); // the voltage says something else
    CHECK(!dm_charge_learn(99.5f, 98.0f)); // nothing to correct
}

static void test_empty(void)
{
    // Before Wi-Fi starts: an empty cell alone keeps the light asleep.
    CHECK(dm_cell_may_start(false, true, false, 3300, 3300));
    CHECK(!dm_cell_may_start(false, true, false, 3299, 3300));
    CHECK(dm_cell_may_start(false, true, true, 2900, 3300));  // USB feeds it
    CHECK(dm_cell_may_start(false, false, false, 0, 3300));   // no gauge: nothing known
    CHECK(dm_cell_may_start(false, true, false, 2900, 0));    // switched off
    // After it switched itself off, the cell has to recover properly.
    CHECK(!dm_cell_may_start(true, true, false, 3450, 3300));
    CHECK(dm_cell_may_start(true, true, false, 3300 + DM_CELL_RECOVER_MV, 3300));
    CHECK(dm_cell_may_start(true, true, true, 3100, 3300));

    // While running: empty only after `hold` readings in a row.
    dm_cell_empty_t e = {0};
    CHECK(!dm_cell_empty(&e, true, false, 3250, 3300, 3));
    CHECK(!dm_cell_empty(&e, true, false, 3250, 3300, 3));
    CHECK(!dm_cell_empty(&e, true, false, 3310, 3300, 3)); // a dip, over again
    CHECK(!dm_cell_empty(&e, true, false, 3250, 3300, 3));
    CHECK(!dm_cell_empty(&e, true, false, 3250, 3300, 3));
    CHECK(dm_cell_empty(&e, true, false, 3250, 3300, 3));
    CHECK(dm_cell_empty(&e, true, false, 3200, 3300, 3));
    CHECK(!dm_cell_empty(&e, true, true, 3200, 3300, 3)); // USB plugged in
    CHECK(!dm_cell_empty(&e, false, false, 0, 3300, 3));
    CHECK(!dm_cell_empty(&e, true, false, 3200, 0, 3));

    // The LEDs' supply: the charger's output on USB, else the cell.
    CHECK_INT(dm_led_supply_mv(true, 4400, true, 3900), 4400);
    CHECK_INT(dm_led_supply_mv(false, 4400, true, 3900), 3900);
    CHECK_INT(dm_led_supply_mv(true, 0, true, 3900), 3900); // LEDs not on the charger's output
    CHECK_INT(dm_led_supply_mv(true, 4400, false, 0), 4400);
    CHECK_INT(dm_led_supply_mv(false, 4400, false, 0), 0); // unknown
}

static bool black(const uint8_t *frame, int x, int y)
{
    return (frame[y * 25 + x / 8] & (0x80 >> (x % 8))) == 0;
}

static void test_empty_frame(void)
{
    static uint8_t frame[200 * 200 / 8];
    memset(frame, 0x00, sizeof(frame)); // whatever was there before
    dm_battery_empty_frame(frame);
    CHECK(!black(frame, 0, 0) && !black(frame, 199, 199)); // white around it
    CHECK(black(frame, 36, 72) && black(frame, 155, 127)); // the body's corners
    CHECK(!black(frame, 35, 72) && !black(frame, 156, 72));
    CHECK(black(frame, 160, 100));  // terminal
    CHECK(!black(frame, 100, 100)); // empty inside ...
    CHECK(black(frame, 48, 100));   // ... but for the last sliver
    CHECK(!black(frame, 41, 100));  // with a gap to the wall
    int n = 0;
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 200; x++) {
            n += black(frame, x, y);
        }
    }
    // wall 120×56 − 112×48, terminal 8×24, sliver 10×40
    CHECK_INT(n, 120 * 56 - 112 * 48 + 8 * 24 + 10 * 40);
}

void test_gauge(void)
{
    test_max17055();
    test_charger();
    test_charge_done();
    test_charge_learn();
    test_empty();
    test_empty_frame();
}
