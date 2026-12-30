#include "dm_gauge.h"

bool dm_max17055_regs(const dm_max17055_cfg_t *cfg, dm_max17055_regs_t *out)
{
    if (cfg->rsense_mohm <= 0 || cfg->design_mah <= 0 || cfg->ichg_term_ma <= 0 || cfg->model_id < 0 ||
        cfg->model_id > 15 || cfg->vempty_mv < 0 || cfg->vempty_mv > 5110) {
        return false;
    }
    // Capacity: 5 µVh / Rsense per bit; current: 1.5625 µV / Rsense per bit.
    int64_t design = (int64_t)cfg->design_mah * cfg->rsense_mohm / 5;
    int64_t term = (int64_t)cfg->ichg_term_ma * cfg->rsense_mohm * 16 / 25;
    if (design < 32 || design > 0xFFFF || term < 1 || term > 0x7FFF) {
        return false;
    }
    out->design_cap = (uint16_t)design;
    out->dqacc = (uint16_t)(design / 32);
    // 44138 for a charge voltage up to 4.275 V (51200 and ModelCfg.VChg above).
    out->dpacc = (uint16_t)((int64_t)out->dqacc * 44138 / design);
    out->ichg_term = (uint16_t)term;
    // VE in bits 15:7 (10 mV), VR in bits 6:0 (40 mV) at its default 3.88 V.
    out->vempty = (uint16_t)((cfg->vempty_mv / 10) << 7 | 3880 / 40);
    out->model_cfg = (uint16_t)(DM_MAX17055_MODEL_REFRESH | cfg->model_id << 4);
    return true;
}

int dm_max17055_mv(uint16_t vcell)
{
    return (int)((uint32_t)vcell * 625 / 8000);
}

float dm_max17055_ma(uint16_t current, int rsense_mohm)
{
    return rsense_mohm > 0 ? (float)(int16_t)current * 1.5625f / (float)rsense_mohm : 0.0f;
}

int dm_max17055_mah(uint16_t cap, int rsense_mohm)
{
    return rsense_mohm > 0 ? (int)((int32_t)cap * 5 / rsense_mohm) : 0;
}

float dm_max17055_pct(uint16_t rep_soc)
{
    float pct = (float)rep_soc / 256.0f;
    return pct > 100.0f ? 100.0f : pct;
}

uint16_t dm_max17055_valrt(int max_mv)
{
    int max = max_mv / 20;
    if (max < 0) {
        max = 0;
    }
    if (max > 0xFF) {
        max = 0xFF;
    }
    return (uint16_t)(max << 8);
}

bool dm_charging_from_current(bool was_charging, bool usb, float avg_ma)
{
    if (!usb) {
        return false;
    }
    return was_charging ? avg_ma >= 20.0f : avg_ma >= 50.0f;
}

bool dm_chg_blink_feed(dm_chg_blink_t *b, bool level)
{
    b->levels = b->levels << 1 | (level ? 1u : 0u);
    if (b->samples < 21) {
        b->samples++;
    }
    if (b->samples < 21) {
        return false; // not two seconds of samples yet
    }
    // 21 samples make 20 pairs of neighbours; a pair that differs is a change.
    uint32_t changes = (b->levels ^ b->levels >> 1) & 0xFFFFFu;
    int n = 0;
    for (; changes; changes &= changes - 1) {
        n++;
    }
    return n >= 4;
}

bool dm_charge_done(dm_charge_done_t *c, bool usb, bool fault, float avg_ma, int avg_mv, int64_t now_ms)
{
    if (!usb || avg_ma >= 50.0f) { // unplugged, or a new charge: starts over
        *c = (dm_charge_done_t){0};
        return false;
    }
    if (fault || avg_ma >= 20.0f || avg_ma <= -20.0f || avg_mv < DM_CHARGE_DONE_MV) {
        c->waiting = false;
        return false;
    }
    if (!c->waiting) {
        c->waiting = true;
        c->since_ms = now_ms;
    }
    if (c->told || now_ms - c->since_ms < DM_CHARGE_DONE_MS) {
        return false;
    }
    c->told = true;
    return true;
}

bool dm_charge_learn(float soc_pct, float vf_pct)
{
    return soc_pct < 99.0f && vf_pct >= DM_CHARGE_LEARN_VF_PCT;
}

bool dm_cell_may_start(bool was_empty, bool gauge, bool usb, int cell_mv, int empty_mv)
{
    if (!gauge || usb || empty_mv <= 0) {
        return true;
    }
    return cell_mv >= (was_empty ? empty_mv + DM_CELL_RECOVER_MV : empty_mv);
}

bool dm_cell_empty(dm_cell_empty_t *e, bool gauge, bool usb, int cell_mv, int empty_mv, int hold)
{
    if (!gauge || usb || empty_mv <= 0 || cell_mv >= empty_mv) {
        e->below = 0;
        return false;
    }
    if (e->below < hold) {
        e->below++;
    }
    return e->below >= hold;
}

int dm_led_supply_mv(bool usb, int usb_mv, bool gauge, int cell_mv)
{
    if (usb && usb_mv > 0) {
        return usb_mv;
    }
    return gauge ? cell_mv : 0;
}
