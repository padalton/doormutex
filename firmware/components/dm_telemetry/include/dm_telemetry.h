// Battery, power and ambient light: the fuel gauge (MAX17048 on the
// breadboard, MAX17055 on the PCB – both at 0x36, so the build says which)
// and the VEML7700 light sensor on I²C, the charger's status pins (BQ24074
// CHG and PGOOD, both open-drain, active low).
#pragma once

#include <stdbool.h>

#include "dm_gauge.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DM_GAUGE_MAX17048 = 0, // voltage only, guesses the charge from it
    DM_GAUGE_MAX17055,     // counts the charge across a sense resistor
} dm_gauge_kind_t;

typedef struct {
    int gpio_sda, gpio_scl; // I²C shared with the light sensor; -1 = no bus
    int gpio_chg;           // charger CHG, low while charging; -1 = not wired
    int gpio_pgood;         // charger PGOOD, low with USB power; -1 = not wired
    int gpio_alert;         // MAX17055 ALRT, low on an alert; -1 = not wired
    dm_gauge_kind_t gauge;
    dm_max17055_cfg_t max17055; // sense resistor and cell, for DM_GAUGE_MAX17055
} dm_power_cfg_t;

// What the MAX17055 works with inside – to see why it reports what it does.
typedef struct {
    float vf_pct;      // state of charge by the voltage alone (VFSOC)
    float full_at_pct; // vf_pct needed to take a charge for complete (FullSOCThr)
    int rep_mah;       // charge left (RepCap)
    int full_mah;      // capacity the percentage refers to (FullCapRep)
    int nominal_mah;   // capacity it has learned for the cell (FullCapNom)
} dm_gauge_detail_t;

typedef struct {
    bool gauge;         // a fuel gauge answered
    float soc_pct;      // state of charge, valid if gauge
    int cell_mv;        // cell voltage, valid if gauge
    int cell_avg_mv;    // the gauge's average of it (MAX17055), else cell_mv
    bool has_current;   // the gauge measures the cell's current (MAX17055)
    float current_ma;   // averaged, positive into the cell; valid if has_current
    bool has_detail;    // MAX17055 only
    dm_gauge_detail_t detail;
    bool charging;      // from the current if there is one, else from CHG
    bool charger_fault; // CHG flashes: a safety timer of the charger has expired
    bool usb;
} dm_power_t;

esp_err_t dm_power_init(const dm_power_cfg_t *cfg);
void dm_power_read(dm_power_t *out);

// dm_power_alert_above makes the gauge pull its ALRT pin low once the cell
// is above mv – what wakes the light from deep sleep when a charger is
// plugged in. False without a MAX17055 or without the pin.
bool dm_power_alert_above(int mv);

// dm_power_set_cell_mah tells the fuel gauge another nominal capacity of the
// cell while the light runs. The gauge starts over from it: what it had
// learned about the old cell is gone, and the charge is estimated from the
// voltage until it has seen the new one for a while. Nothing happens if the
// capacity is the one it has, or with a gauge that knows no capacity.
esp_err_t dm_power_set_cell_mah(int mah);

// VEML7700 light sensor on the same I²C bus; call after dm_power_init.
// ESP_ERR_NOT_FOUND if none answers.
esp_err_t dm_ambient_init(void);
// dm_ambient_lux reads the ambient light; false while there is no sensor
// or no valid reading (e.g. right after a range switch).
bool dm_ambient_lux(float *lux);
// dm_ambient_status: "VEML7700", or what was found on the bus instead.
const char *dm_ambient_status(void);

#ifdef __cplusplus
}
#endif
