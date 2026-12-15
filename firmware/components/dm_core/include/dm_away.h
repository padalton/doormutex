// Away mode: while the hub says nobody is in the office the lamps are dark
// anyway. On the cell the light then sleeps (deep sleep, Wi-Fi off) and
// looks every few minutes whether that is still so, instead of holding its
// connection all night. This is only the decision; main.c does the sleeping.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dm_state.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t poll_s;     // asleep this long between two looks; 0 = never sleep
    uint32_t linger_ms;  // awake and "away" this long before the first sleep
    uint32_t settle_ms;  // on a look: this long after the state arrived, for the sign's frame to follow
    uint32_t connect_ms; // a look without the hub's state gives up after this
    uint32_t max_misses; // looks in a row without a state, then the light stays awake and the failsafe takes over
} dm_away_cfg_t;

#define DM_AWAY_DEFAULTS {.poll_s = 120, .linger_ms = 30000, .settle_ms = 1500, .connect_ms = 20000, .max_misses = 3}

typedef struct {
    int64_t now_ms;      // since this start
    bool external_power; // USB power, or a computer on the port: nothing to save
    bool busy;           // the sign is refreshing, a lamp test or an update runs
    bool connected;      // Wi-Fi and MQTT
    bool have_state;
    dm_fault_t fault;
    dm_status_t status;
    dm_light_t light; // the hub's pattern
} dm_away_in_t;

typedef struct {
    bool looking;          // this start is a look from the sleep, until something keeps the light awake
    uint32_t misses;       // looks in a row that got no state
    int64_t away_since_ms; // < 0: not away
} dm_away_t;

typedef enum {
    DM_AWAY_STAY = 0,
    DM_AWAY_SLEEP,        // still away: sleep until the next look
    DM_AWAY_SLEEP_MISSED, // no state this time: sleep, try again (a->misses counts it)
} dm_away_action_t;

// dm_away_init: looking and misses are what the light noted before it went
// to sleep (false and 0 after any other start).
void dm_away_init(dm_away_t *a, bool looking, uint32_t misses);

dm_away_action_t dm_away_step(const dm_away_cfg_t *cfg, dm_away_t *a, const dm_away_in_t *in);

#ifdef __cplusplus
}
#endif
