// Fuel gauge arithmetic and what the light concludes from cell and charger
// – without hardware access, so the host tests cover it.
//
// The MAX17055 part follows its data sheet (19-8755) and Maxim's Software
// Implementation Guide (EZ configuration); the Linux driver
// (drivers/power/supply/max17042_battery.c) does the same sequence.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---- MAX17055 (ModelGauge m5 EZ), I²C 0x36, 16-bit registers, low byte first

#define DM_MAX17055_STATUS 0x00
#define DM_MAX17055_VALRT_TH 0x01
#define DM_MAX17055_REP_CAP 0x05
#define DM_MAX17055_REP_SOC 0x06
#define DM_MAX17055_VCELL 0x09
#define DM_MAX17055_CURRENT 0x0A
#define DM_MAX17055_AVG_CURRENT 0x0B
#define DM_MAX17055_FULL_CAP_REP 0x10
#define DM_MAX17055_FULL_SOC_THR 0x13
#define DM_MAX17055_DESIGN_CAP 0x18
#define DM_MAX17055_AVG_VCELL 0x19
#define DM_MAX17055_CONFIG 0x1D
#define DM_MAX17055_ICHG_TERM 0x1E
#define DM_MAX17055_DEV_NAME 0x21
#define DM_MAX17055_FULL_CAP_NOM 0x23
#define DM_MAX17055_VEMPTY 0x3A
#define DM_MAX17055_FSTAT 0x3D
#define DM_MAX17055_DQACC 0x45
#define DM_MAX17055_DPACC 0x46
#define DM_MAX17055_SOFT_WAKEUP 0x60
#define DM_MAX17055_HIB_CFG 0xBA
#define DM_MAX17055_MODEL_CFG 0xDB
#define DM_MAX17055_VF_SOC 0xFF

#define DM_MAX17055_STATUS_POR 0x0002     // set by a reset of the gauge: it has lost its configuration
#define DM_MAX17055_FSTAT_DNR 0x0001      // data not ready
#define DM_MAX17055_MODEL_REFRESH 0x8000  // write 1 to load the model, the gauge clears it
#define DM_MAX17055_CONFIG_AEN 0x0004     // ALRT pin follows the alert thresholds
// The gauge takes a charge for complete (100 %, and learns the cell's capacity
// from it) only if its estimate from the voltage, VFSOC, is above FullSOCThr.
// The user guide wants 80 % for the EZ configuration; the reset value is 95 %,
// which a worn cell does not reach.
#define DM_MAX17055_FULL_SOC_THR_EZ 0x5005
#define DM_MAX17055_VALRT_OFF 0xFF00      // no voltage alert (the reset value)
#define DM_MAX17055_DEV_NAME_VALUE 0x4010 // what the implementation guide names for the MAX17055

typedef struct {
    int rsense_mohm;  // sense resistor, 20 on PCB v1
    int design_mah;   // the cell's nominal capacity; the gauge learns the real one
    int ichg_term_ma; // the charger's termination current
    int vempty_mv;    // 0 % for the gauge: where the light switches itself off
    int model_id;     // 0 most Li-ion cells, 2 NCR/NCA (e.g. Panasonic), 6 LiFePO4
} dm_max17055_cfg_t;

// What the EZ configuration writes after a reset of the gauge.
typedef struct {
    uint16_t design_cap, dqacc, dpacc, ichg_term, vempty, model_cfg;
} dm_max17055_regs_t;

// dm_max17055_regs computes the register values for a cell charged to
// 4.2 V. False if a value does not fit its register or cfg makes no sense.
bool dm_max17055_regs(const dm_max17055_cfg_t *cfg, dm_max17055_regs_t *out);

// Register values to units. Current is signed, positive into the cell.
int dm_max17055_mv(uint16_t vcell);                     // 78.125 µV per bit
float dm_max17055_ma(uint16_t current, int rsense_mohm); // 1.5625 µV / Rsense per bit
float dm_max17055_pct(uint16_t rep_soc);                // 1/256 % per bit, capped at 100

// Capacity: 5 µVh / Rsense per bit.
int dm_max17055_mah(uint16_t cap, int rsense_mohm);

// dm_max17055_valrt is the VAlrtTh value for an alert once the cell is
// above max_mv (20 mV per bit); no alert on a low voltage.
uint16_t dm_max17055_valrt(int max_mv);

// ---- charger (BQ24074)

// Charging, from the current into the cell: the charger's CHG output is low
// only for the first charge cycle after USB is plugged in, a later recharge
// does not show there. On above 50 mA, off below 20 mA or without USB (the
// charger ends a charge at 100 mA).
bool dm_charging_from_current(bool was_charging, bool usb, float avg_ma);

// CHG flashes at about 2 Hz once a safety timer of the charger has expired.
// Feed the pin's level every 100 ms; true while it has changed at least
// four times in the last two seconds.
typedef struct {
    uint32_t levels; // one bit per sample, the newest in bit 0
    int samples;
} dm_chg_blink_t;

#define DM_CHG_SAMPLE_MS 100
bool dm_chg_blink_feed(dm_chg_blink_t *b, bool level);

// dm_charge_done: true once per plug-in, when the charger has finished – USB
// in, no fault, no current into or out of the cell for a minute, the cell
// still at a full cell's voltage. The MAX17055 corrects a capacity it has too
// high by about 8 % per 15 minutes, and only while the charge tapers off: with
// a worn cell the light would stay at 60 % for many charges. So the firmware
// tells it at this moment that what is in the cell is all it holds.
typedef struct {
    int64_t since_ms; // when it first looked finished
    bool waiting, told;
} dm_charge_done_t;

#define DM_CHARGE_DONE_MV 4100
#define DM_CHARGE_DONE_MS 60000
bool dm_charge_done(dm_charge_done_t *c, bool usb, bool fault, float avg_ma, int avg_mv, int64_t now_ms);

// dm_charge_learn: whether the finished charge is news to the gauge (it shows
// less than full) and its own estimate from the voltage does not contradict.
// That estimate is low on a worn cell: 78 % at 4.15 V without current, so the
// limit is below the gauge's FullSOCThr of 80 %.
#define DM_CHARGE_LEARN_VF_PCT 70.0f
bool dm_charge_learn(float soc_pct, float vf_pct);

// ---- empty cell

// How far the cell has to recover before a light that switched itself off
// starts again without USB: without load an empty cell rises by itself, and
// Wi-Fi would pull it straight back down.
#define DM_CELL_RECOVER_MV 300

// dm_cell_may_start: may the light start (or keep sleeping, false)? Asked
// before Wi-Fi comes up. was_empty: it switched itself off for an empty
// cell before. Without a gauge, with USB or with empty_mv <= 0 always true.
bool dm_cell_may_start(bool was_empty, bool gauge, bool usb, int cell_mv, int empty_mv);

// dm_cell_empty: true once the cell alone has been below empty_mv for
// `hold` readings in a row – a single dip under a Wi-Fi burst is not empty.
typedef struct {
    int below;
} dm_cell_empty_t;

bool dm_cell_empty(dm_cell_empty_t *e, bool gauge, bool usb, int cell_mv, int empty_mv, int hold);

// dm_led_supply_mv is what feeds the LEDs: usb_mv while USB is plugged in
// and the LEDs hang on the charger's output (usb_mv > 0), else the cell.
// <= 0: unknown.
int dm_led_supply_mv(bool usb, int usb_mv, bool gauge, int cell_mv);

#ifdef __cplusplus
}
#endif
