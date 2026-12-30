#include "dm_telemetry.h"
#include "dm_telemetry_priv.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "power";

#define GAUGE_ADDR 0x36 // MAX17048 and MAX17055 alike
#define I2C_TIMEOUT_MS 50

// MAX17048: 16-bit registers, high byte first.
#define M48_VCELL 0x02   // 78.125 µV per bit
#define M48_SOC 0x04     // 1/256 % per bit
#define M48_VERSION 0x08 // 0x001_

static struct {
    dm_power_cfg_t cfg;
    i2c_master_bus_handle_t bus;
    i2c_master_dev_handle_t gauge;
    bool charging; // from the current, with its hysteresis
    dm_charge_done_t done;
    esp_timer_handle_t chg_timer;
    bool chg_sampling;
    dm_chg_blink_t blink;      // esp_timer task only
    volatile bool chg_blinks;  // written by the esp_timer task
} p;

i2c_master_bus_handle_t dm_power_i2c_bus(void)
{
    return p.bus;
}

// ---- register access

static esp_err_t read16(uint8_t reg, uint16_t *v, bool low_first)
{
    uint8_t b[2];
    esp_err_t err = i2c_master_transmit_receive(p.gauge, &reg, 1, b, 2, I2C_TIMEOUT_MS);
    if (err == ESP_OK) {
        *v = low_first ? (uint16_t)(b[1] << 8 | b[0]) : (uint16_t)(b[0] << 8 | b[1]);
    }
    return err;
}

static esp_err_t m55_read(uint8_t reg, uint16_t *v)
{
    return read16(reg, v, true);
}

static esp_err_t m55_write(uint8_t reg, uint16_t v)
{
    uint8_t b[3] = {reg, (uint8_t)(v & 0xFF), (uint8_t)(v >> 8)};
    return i2c_master_transmit(p.gauge, b, sizeof(b), I2C_TIMEOUT_MS);
}

// m55_wait polls reg every 10 ms until (value & mask) == 0.
static esp_err_t m55_wait(uint8_t reg, uint16_t mask, int tries)
{
    for (int i = 0; i < tries; i++) {
        uint16_t v;
        ESP_RETURN_ON_ERROR(m55_read(reg, &v), TAG, "read %02x", reg);
        if ((v & mask) == 0) {
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return ESP_ERR_TIMEOUT;
}

// ---- MAX17055

// max17055_full_thr lets the gauge see the end of a charge. Asked at every
// start: a gauge configured by an older firmware still has the reset value.
static esp_err_t max17055_full_thr(void)
{
    uint16_t thr;
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_FULL_SOC_THR, &thr), TAG, "FullSOCThr");
    if (thr == DM_MAX17055_FULL_SOC_THR_EZ) {
        return ESP_OK;
    }
    ESP_LOGI(TAG, "FullSOCThr %04x -> %04x", thr, DM_MAX17055_FULL_SOC_THR_EZ);
    return m55_write(DM_MAX17055_FULL_SOC_THR, DM_MAX17055_FULL_SOC_THR_EZ);
}

// max17055_setup loads the EZ configuration if the gauge has been reset –
// at the first start, and whenever the cell was out or the protection IC
// had cut it off – or if it was configured for a cell of another capacity
// (the setting was changed). Otherwise the gauge keeps what it has learned.
static esp_err_t max17055_setup(void)
{
    uint16_t status, design;
    dm_max17055_regs_t r;
    ESP_RETURN_ON_FALSE(dm_max17055_regs(&p.cfg.max17055, &r), ESP_ERR_INVALID_ARG, TAG,
                        "cell capacity, sense resistor or termination current out of range");
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_STATUS, &status), TAG, "status");
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_DESIGN_CAP, &design), TAG, "DesignCap");
    if (!(status & DM_MAX17055_STATUS_POR) && design == r.design_cap) {
        return max17055_full_thr();
    }
    ESP_RETURN_ON_ERROR(m55_wait(DM_MAX17055_FSTAT, DM_MAX17055_FSTAT_DNR, 200), TAG, "gauge data not ready");
    // Out of hibernate for the configuration, as the implementation guide has it.
    uint16_t hib;
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_HIB_CFG, &hib), TAG, "HibCfg");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_SOFT_WAKEUP, 0x0090), TAG, "wake");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_HIB_CFG, 0x0000), TAG, "HibCfg");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_SOFT_WAKEUP, 0x0000), TAG, "wake");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_DESIGN_CAP, r.design_cap), TAG, "DesignCap");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_DQACC, r.dqacc), TAG, "dQAcc");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_ICHG_TERM, r.ichg_term), TAG, "IChgTerm");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_VEMPTY, r.vempty), TAG, "VEmpty");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_DPACC, r.dpacc), TAG, "dPAcc");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_MODEL_CFG, r.model_cfg), TAG, "ModelCfg");
    ESP_RETURN_ON_ERROR(m55_wait(DM_MAX17055_MODEL_CFG, DM_MAX17055_MODEL_REFRESH, 100), TAG, "model not loaded");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_HIB_CFG, hib), TAG, "HibCfg");
    // Clear POR, so the next reset of the gauge is seen again.
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_STATUS, &status), TAG, "status");
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_STATUS, status & (uint16_t)~DM_MAX17055_STATUS_POR), TAG, "status");
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_STATUS, &status), TAG, "status");
    ESP_RETURN_ON_FALSE(!(status & DM_MAX17055_STATUS_POR), ESP_FAIL, TAG, "POR does not clear");
    ESP_LOGI(TAG, "MAX17055 configured: %d mAh, %d mΩ, charge ends at %d mA, empty at %d mV", p.cfg.max17055.design_mah,
             p.cfg.max17055.rsense_mohm, p.cfg.max17055.ichg_term_ma, p.cfg.max17055.vempty_mv);
    return max17055_full_thr();
}

// max17055_alert switches the ALRT pin's voltage alert on (above mv) or off.
static esp_err_t max17055_alert(bool on, int mv)
{
    uint16_t config;
    ESP_RETURN_ON_ERROR(m55_write(DM_MAX17055_VALRT_TH, on ? dm_max17055_valrt(mv) : DM_MAX17055_VALRT_OFF), TAG, "VAlrtTh");
    ESP_RETURN_ON_ERROR(m55_read(DM_MAX17055_CONFIG, &config), TAG, "Config");
    config = on ? config | DM_MAX17055_CONFIG_AEN : config & (uint16_t)~DM_MAX17055_CONFIG_AEN;
    return m55_write(DM_MAX17055_CONFIG, config);
}

// ---- which gauge is it?

// Both chips answer at 0x36. Reading one with the other's registers gives
// numbers that look like a battery and are none, so make sure first.
static bool gauge_is(dm_gauge_kind_t want)
{
    uint16_t name = 0, version = 0;
    bool is55 = m55_read(DM_MAX17055_DEV_NAME, &name) == ESP_OK && name == DM_MAX17055_DEV_NAME_VALUE;
    bool is48 = !is55 && read16(M48_VERSION, &version, false) == ESP_OK && (version & 0xFFF0) == 0x0010;
    if (want == DM_GAUGE_MAX17055) {
        if (is48) {
            ESP_LOGE(TAG, "this is a MAX17048 (version %04x), the firmware is built for the MAX17055 – battery unknown",
                     version);
            return false;
        }
        if (!is55) {
            // The value is from the implementation guide, not from a chip seen yet: go on, but say so.
            ESP_LOGW(TAG, "MAX17055 expected, DevName reads %04x instead of %04x", name, DM_MAX17055_DEV_NAME_VALUE);
        }
        return true;
    }
    if (is55) {
        ESP_LOGE(TAG, "this is a MAX17055, the firmware is built for the MAX17048 – battery unknown "
                      "(build with sdkconfig.defaults.pcb)");
        return false;
    }
    if (!is48) {
        ESP_LOGW(TAG, "MAX17048 expected, its version register reads %04x", version);
    }
    return true;
}

// ---- charger

static void chg_sample(void *arg)
{
    (void)arg;
    p.chg_blinks = dm_chg_blink_feed(&p.blink, gpio_get_level(p.cfg.gpio_chg) != 0);
}

// CHG is only watched while USB is plugged in: a timer every 100 ms keeps
// the chip from sleeping long, which costs nothing on a charger.
static void chg_watch(bool usb)
{
    if (p.chg_timer == NULL || usb == p.chg_sampling) {
        return;
    }
    p.chg_sampling = usb;
    if (usb) {
        esp_timer_start_periodic(p.chg_timer, DM_CHG_SAMPLE_MS * 1000);
    } else {
        esp_timer_stop(p.chg_timer);
        p.blink = (dm_chg_blink_t){0};
        p.chg_blinks = false;
    }
}

esp_err_t dm_power_init(const dm_power_cfg_t *cfg)
{
    p.cfg = *cfg;
    uint64_t pins = 0;
    if (cfg->gpio_chg >= 0) {
        pins |= 1ULL << cfg->gpio_chg;
    }
    if (cfg->gpio_pgood >= 0) {
        pins |= 1ULL << cfg->gpio_pgood;
    }
    if (pins) {
        gpio_config_t io = {.pin_bit_mask = pins, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
        ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "charger pins");
    }
    if (cfg->gpio_alert >= 0) {
        // Open drain with its own pull-up on the board.
        gpio_config_t io = {.pin_bit_mask = 1ULL << cfg->gpio_alert, .mode = GPIO_MODE_INPUT};
        ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "alert pin");
    }
    if (cfg->gpio_chg >= 0) {
        const esp_timer_create_args_t args = {.callback = chg_sample, .name = "chg", .skip_unhandled_events = true};
        ESP_RETURN_ON_ERROR(esp_timer_create(&args, &p.chg_timer), TAG, "chg timer");
    }
    if (cfg->gpio_sda < 0 || cfg->gpio_scl < 0) {
        return ESP_OK;
    }
    i2c_master_bus_config_t bc = {
        .i2c_port = -1,
        .sda_io_num = cfg->gpio_sda,
        .scl_io_num = cfg->gpio_scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true, // the STEMMA QT boards and the PCB have their own as well
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bc, &p.bus), TAG, "i2c bus");
    if (i2c_master_probe(p.bus, GAUGE_ADDR, I2C_TIMEOUT_MS) != ESP_OK) {
        ESP_LOGW(TAG, "no fuel gauge – battery unknown (USB build, or no cell in the holder?)");
        return ESP_OK;
    }
    i2c_device_config_t dc = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = GAUGE_ADDR, .scl_speed_hz = 100000};
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(p.bus, &dc, &p.gauge), TAG, "gauge");
    if (!gauge_is(cfg->gauge)) {
        i2c_master_bus_rm_device(p.gauge);
        p.gauge = NULL;
        return ESP_OK;
    }
    if (cfg->gauge == DM_GAUGE_MAX17055) {
        if (max17055_setup() != ESP_OK || max17055_alert(false, 0) != ESP_OK) {
            ESP_LOGE(TAG, "MAX17055 does not take its configuration – battery unknown");
            i2c_master_bus_rm_device(p.gauge);
            p.gauge = NULL;
            return ESP_OK;
        }
        ESP_LOGI(TAG, "MAX17055 fuel gauge found");
    } else {
        ESP_LOGI(TAG, "MAX17048 fuel gauge found");
    }
    return ESP_OK;
}

esp_err_t dm_power_set_cell_mah(int mah)
{
    if (p.gauge == NULL || p.cfg.gauge != DM_GAUGE_MAX17055 || mah == p.cfg.max17055.design_mah) {
        return ESP_OK; // the MAX17048 works from the voltage alone
    }
    int before = p.cfg.max17055.design_mah;
    p.cfg.max17055.design_mah = mah;
    esp_err_t err = max17055_setup();
    if (err != ESP_OK) {
        p.cfg.max17055.design_mah = before;
    }
    return err;
}

static void read_max17055(dm_power_t *out)
{
    // The gauge resets when the cell is taken out – also while the light
    // runs on USB. It then needs its configuration again.
    uint16_t status, vcell, avg, soc, current;
    if (m55_read(DM_MAX17055_STATUS, &status) != ESP_OK) {
        return;
    }
    if ((status & DM_MAX17055_STATUS_POR) && max17055_setup() != ESP_OK) {
        return;
    }
    if (m55_read(DM_MAX17055_VCELL, &vcell) != ESP_OK || m55_read(DM_MAX17055_AVG_VCELL, &avg) != ESP_OK ||
        m55_read(DM_MAX17055_REP_SOC, &soc) != ESP_OK || m55_read(DM_MAX17055_AVG_CURRENT, &current) != ESP_OK) {
        return;
    }
    out->gauge = true;
    out->cell_mv = dm_max17055_mv(vcell);
    out->cell_avg_mv = dm_max17055_mv(avg);
    out->soc_pct = dm_max17055_pct(soc);
    out->has_current = true;
    out->current_ma = dm_max17055_ma(current, p.cfg.max17055.rsense_mohm);
    uint16_t vf, thr, rep, full, nom;
    if (m55_read(DM_MAX17055_VF_SOC, &vf) == ESP_OK && m55_read(DM_MAX17055_FULL_SOC_THR, &thr) == ESP_OK &&
        m55_read(DM_MAX17055_REP_CAP, &rep) == ESP_OK && m55_read(DM_MAX17055_FULL_CAP_REP, &full) == ESP_OK &&
        m55_read(DM_MAX17055_FULL_CAP_NOM, &nom) == ESP_OK) {
        int rs = p.cfg.max17055.rsense_mohm;
        out->has_detail = true;
        out->detail = (dm_gauge_detail_t){
            .vf_pct = dm_max17055_pct(vf),
            .full_at_pct = dm_max17055_pct(thr),
            .rep_mah = dm_max17055_mah(rep, rs),
            .full_mah = dm_max17055_mah(full, rs),
            .nominal_mah = dm_max17055_mah(nom, rs),
        };
    }
}

static void read_max17048(dm_power_t *out)
{
    uint16_t vcell, soc;
    if (read16(M48_VCELL, &vcell, false) != ESP_OK || read16(M48_SOC, &soc, false) != ESP_OK) {
        return;
    }
    out->gauge = true;
    out->cell_mv = (int)((uint32_t)vcell * 78125 / 1000000);
    out->cell_avg_mv = out->cell_mv;
    out->soc_pct = soc / 256.0f;
    if (out->soc_pct > 100.0f) {
        out->soc_pct = 100.0f; // the gauge reports a bit above 100 % when full
    }
}

// learn_full: the charger is done, so the charge the gauge counts is the
// cell's capacity (see dm_charge_done). Only if the gauge itself, by the
// voltage, takes the cell for full enough.
static void learn_full(const dm_power_t *pw)
{
    uint16_t rep;
    if (!pw->has_detail || pw->soc_pct >= 99.0f || pw->detail.vf_pct < pw->detail.full_at_pct ||
        m55_read(DM_MAX17055_REP_CAP, &rep) != ESP_OK || rep == 0) {
        return;
    }
    esp_err_t err = m55_write(DM_MAX17055_FULL_CAP_REP, rep);
    ESP_LOGI(TAG, "charged: full is %d mAh now, was %d (%s)", pw->detail.rep_mah, pw->detail.full_mah,
             esp_err_to_name(err));
}

void dm_power_read(dm_power_t *out)
{
    *out = (dm_power_t){0};
    if (p.gauge != NULL) {
        if (p.cfg.gauge == DM_GAUGE_MAX17055) {
            read_max17055(out);
        } else {
            read_max17048(out);
        }
    }
    // Without a PGOOD pin and without a gauge, it can only be a USB build.
    out->usb = p.cfg.gpio_pgood >= 0 ? gpio_get_level(p.cfg.gpio_pgood) == 0 : !out->gauge;
    chg_watch(out->usb);
    out->charger_fault = p.chg_blinks;
    if (out->has_current) {
        p.charging = dm_charging_from_current(p.charging, out->usb, out->current_ma);
        out->charging = p.charging;
        if (dm_charge_done(&p.done, out->usb && p.cfg.gpio_pgood >= 0, out->charger_fault, out->current_ma,
                           out->cell_avg_mv, esp_timer_get_time() / 1000)) {
            learn_full(out);
        }
    } else {
        // CHG alone: low while charging, but flashing is the charger's fault signal.
        out->charging = p.cfg.gpio_chg >= 0 && gpio_get_level(p.cfg.gpio_chg) == 0 && !out->charger_fault;
    }
}

bool dm_power_alert_above(int mv)
{
    if (p.gauge == NULL || p.cfg.gauge != DM_GAUGE_MAX17055 || p.cfg.gpio_alert < 0) {
        return false;
    }
    return max17055_alert(true, mv) == ESP_OK;
}
