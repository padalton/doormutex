#include <stdint.h>

#include "check.h"
#include "dm_pattern.h"

void test_pattern(void)
{
    uint32_t next;
    // Steady patterns never change.
    struct {
        dm_light_t light;
        uint8_t mask;
    } steady[] = {
        {DM_LIGHT_OFF, 0},
        {DM_LIGHT_RED, DM_LAMP_RED},
        {DM_LIGHT_YELLOW, DM_LAMP_YELLOW},
        {DM_LIGHT_GREEN, DM_LAMP_GREEN},
        {DM_LIGHT_RED_YELLOW, DM_LAMP_RED | DM_LAMP_YELLOW},
    };
    for (size_t i = 0; i < sizeof(steady) / sizeof(steady[0]); i++) {
        const dm_pattern_t *p = dm_pattern_for(steady[i].light);
        CHECK_INT(dm_pattern_at(p, 0, &next), steady[i].mask);
        CHECK_INT(dm_pattern_at(p, 123456, &next), steady[i].mask);
        CHECK_INT(next, UINT32_MAX);
    }

    // Green blinks at 1 Hz and starts lit: four blinks in the StVO last call.
    const dm_pattern_t *gb = dm_pattern_for(DM_LIGHT_GREEN_BLINK);
    CHECK_INT(dm_pattern_at(gb, 0, &next), DM_LAMP_GREEN);
    CHECK_INT(next, 500);
    CHECK_INT(dm_pattern_at(gb, 499, &next), DM_LAMP_GREEN);
    CHECK_INT(next, 1);
    CHECK_INT(dm_pattern_at(gb, 500, &next), 0);
    CHECK_INT(next, 500);
    int blinks = 0;
    uint8_t prev = 0;
    for (uint32_t t = 0; t < DM_STVO_LAST_CALL_MS; t += 10) {
        uint8_t m = dm_pattern_at(gb, t, &next);
        blinks += (m && !prev);
        prev = m;
    }
    CHECK_INT(blinks, 4);

    // Fault: yellow blinks.
    const dm_pattern_t *yb = dm_pattern_for(DM_LIGHT_YELLOW_BLINK);
    CHECK_INT(dm_pattern_at(yb, 250, &next), DM_LAMP_YELLOW);
    CHECK_INT(dm_pattern_at(yb, 750, &next), 0);
    CHECK_INT(dm_pattern_at(yb, 1250, &next), DM_LAMP_YELLOW);

    // Red/yellow alternate: always exactly one lamp.
    const dm_pattern_t *ra = dm_pattern_for(DM_LIGHT_RED_YELLOW_ALTERNATE);
    CHECK_INT(dm_pattern_at(ra, 0, &next), DM_LAMP_RED);
    CHECK_INT(dm_pattern_at(ra, 600, &next), DM_LAMP_YELLOW);
    CHECK_INT(next, 400);
    CHECK_INT(dm_pattern_at(ra, 1000, &next), DM_LAMP_RED);

    // Out of range → the fault pattern.
    CHECK(dm_pattern_for(DM_LIGHT_COUNT) == yb);

    // Duty: quadratic brightness, compensation above the reference voltage.
    CHECK_INT(dm_led_duty(0.0f, 4200, 2000, 3000, 4095), 0);
    CHECK_INT(dm_led_duty(1.0f, 0, 2000, 3000, 4095), 4095);
    CHECK_INT(dm_led_duty(0.5f, 0, 2000, 3000, 4095), 1024);
    CHECK_INT(dm_led_duty(2.0f, 3000, 2000, 3000, 4095), 4095);
    // Red at a full cell: (3000-2000)/(4200-2000) = 0.4545…
    CHECK_INT(dm_led_duty(1.0f, 4200, 2000, 3000, 4095), 1861);
    // Below the reference nothing is boosted (can't go above full).
    CHECK_INT(dm_led_duty(1.0f, 2900, 2000, 3000, 4095), 4095);
    // A lit lamp never rounds to dark.
    CHECK_INT(dm_led_duty(0.001f, 4200, 2900, 3000, 4095), 1);

    // Brightness from ambient light: the setting at room light, a quarter
    // in the dark, more in sunlight, never above full.
#define NEAR(a, b) ((a) > (b) - 0.01f && (a) < (b) + 0.01f)
    CHECK(NEAR(dm_brightness_for_lux(0.4f, -1.0f, 0.25f), 0.4f));
    CHECK(NEAR(dm_brightness_for_lux(0.4f, 0.0f, 0.25f), 0.1f));
    CHECK(NEAR(dm_brightness_for_lux(0.4f, 200.0f, 0.25f), 0.4f));
    CHECK(dm_brightness_for_lux(0.4f, 10.0f, 0.25f) > 0.1f && dm_brightness_for_lux(0.4f, 10.0f, 0.25f) < 0.4f);
    CHECK(dm_brightness_for_lux(0.4f, 10000.0f, 0.25f) > 0.6f);
    CHECK(NEAR(dm_brightness_for_lux(0.9f, 100000.0f, 0.25f), 1.0f));
    CHECK(NEAR(dm_brightness_for_lux(0.4f, 1e9f, 0.25f), 0.8f)); // factor capped at 2
    // Monotonic.
    float last = 0.0f;
    for (float lux = 0.0f; lux < 50000.0f; lux = lux * 1.5f + 0.1f) {
        float b = dm_brightness_for_lux(0.4f, lux, 0.25f);
        CHECK(b >= last);
        last = b;
    }
    // A higher floor for lamps that are too dim at a quarter: 60 % in the
    // dark, still the setting at room light, never above full.
    CHECK(NEAR(dm_brightness_for_lux(1.0f, 0.0f, 0.6f), 0.6f));
    CHECK(NEAR(dm_brightness_for_lux(1.0f, 200.0f, 0.6f), 1.0f));
    CHECK(NEAR(dm_brightness_for_lux(1.0f, 50000.0f, 0.6f), 1.0f));
    CHECK(dm_brightness_for_lux(1.0f, 10.0f, 0.6f) > 0.6f && dm_brightness_for_lux(1.0f, 10.0f, 0.6f) < 1.0f);
    CHECK(NEAR(dm_brightness_for_lux(0.5f, 0.0f, 0.6f), 0.3f));
    CHECK(NEAR(dm_brightness_for_lux(0.4f, 0.0f, 7.0f), 0.4f)); // share capped at 1
#undef NEAR
}
