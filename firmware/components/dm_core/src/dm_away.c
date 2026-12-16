#include "dm_away.h"

void dm_away_init(dm_away_t *a, bool looking, uint32_t misses)
{
    a->looking = looking;
    a->misses = looking ? misses : 0;
    a->away_since_ms = -1;
}

dm_away_action_t dm_away_step(const dm_away_cfg_t *cfg, dm_away_t *a, const dm_away_in_t *in)
{
    if (cfg->poll_s == 0 || in->external_power) {
        a->looking = false;
        a->away_since_ms = -1;
        return DM_AWAY_STAY;
    }
    bool away = in->connected && in->have_state && in->fault == DM_FAULT_NONE && in->status == DM_STATUS_AWAY &&
                in->light == DM_LIGHT_OFF;
    if (away) {
        if (a->away_since_ms < 0) {
            a->away_since_ms = in->now_ms;
        }
        a->misses = 0;
        uint32_t wait = a->looking ? cfg->settle_ms : cfg->linger_ms;
        return !in->busy && in->now_ms - a->away_since_ms >= (int64_t)wait ? DM_AWAY_SLEEP : DM_AWAY_STAY;
    }
    a->away_since_ms = -1;
    if (!a->looking) {
        return DM_AWAY_STAY;
    }
    if (in->connected && in->have_state) {
        // Somebody is there, or the hub is in trouble: awake from here on.
        a->looking = false;
        return DM_AWAY_STAY;
    }
    if (in->now_ms < (int64_t)cfg->connect_ms || in->busy) {
        return DM_AWAY_STAY;
    }
    if (a->misses + 1 >= cfg->max_misses) {
        // Enough tries: stay awake, blink yellow like any light that lost its hub.
        a->looking = false;
        return DM_AWAY_STAY;
    }
    a->misses++;
    return DM_AWAY_SLEEP_MISSED;
}
