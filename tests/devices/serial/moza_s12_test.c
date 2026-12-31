#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "../../../src/monocoque/devices/serial/moza_s12.h"
#include "../../../src/monocoque/devices/moza/protocol/moza_pedal_haptics_protocol.h"
#include "moza_test_stubs.h"

static HapticEffect effect(int type)
{
    HapticEffect h;
    memset(&h, 0, sizeof(h));
    h.effecttype = type;
    h.baseamplitude = 40;
    h.basefrequency = 60;
    h.duration = 0.125;
    return h;
}

static void slots_per_effect(void **state)
{
    (void)state;
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_ABSBRAKES), MOZA_SLOT_ABS);
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_TYRELOCK), MOZA_SLOT_LOCKUP);
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_TYRESLIP), MOZA_SLOT_WHEEL_SLIP);
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_ENGINERPM), MOZA_SLOT_ENGINE_VIBRATION);
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_GEARSHIFT), MOZA_SLOT_GEAR_SHIFT);
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_SUSPENSION), MOZA_SLOT_BRAKE_THRESHOLD);
    assert_int_equal(moza_s12_slot_for_effect(EFFECT_BITEPOINT), MOZA_SLOT_CLUTCH_BITE_POINT);
}

static void init_queries_its_slot(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    HapticEffect h = effect(EFFECT_ABSBRAKES);
    assert_int_equal(moza_s12_init(&dev, "test-port", MOZA_PEDAL_BRAKE, &h), 0);
    assert_int_equal(nwrites, 1);
    const char* q = "\x7e\x0b\x4d\x12\x01\x02\x02\x01\x00\x00\x00\x00\x00\x00\x00";
    assert_memory_equal(writes[0], q, 15);
    assert_int_equal(moza_s12_init(&dev, "test-port", 4, &h), -1);
}

/* ABS streams while the slip effect plays, then stops with one disable. */
static void abs_streams_then_stops(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    HapticEffect h = effect(EFFECT_ABSBRAKES);
    assert_int_equal(moza_s12_init(&dev, "test-port", MOZA_PEDAL_BRAKE, &h), 0);
    SimData sim = { 0 };
    nwrites = 0;

    slip = 0.2;
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 1000), 0);
    assert_int_equal(nwrites, 1);
    uint8_t want[MOZA_PEDAL_HAPTICS_MAX_FRAME];
    int n = moza_pedal_haptics_build_set_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, MOZA_PEDAL_BRAKE, MOZA_SLOT_ABS,
                                               true, 500, 60, 0.40, want);
    assert_int_equal(write_size[0], n);
    assert_memory_equal(writes[0], want, n);

    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 1016), 0);   /* 60 fps tick, unchanged */
    assert_int_equal(nwrites, 1);
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 1100), 0);   /* refresh */
    assert_int_equal(nwrites, 2);

    slip = 0;
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 1116), 0);
    assert_int_equal(nwrites, 3);
    n = moza_pedal_haptics_build_disable_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, MOZA_PEDAL_BRAKE, MOZA_SLOT_ABS, want);
    assert_memory_equal(writes[2], want, n);
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 1300), 0);
    assert_int_equal(nwrites, 3);
}

/* A gear change is one firmware-timed burst, never on the first sample. */
static void gear_change_is_one_burst(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    HapticEffect h = effect(EFFECT_GEARSHIFT);
    assert_int_equal(moza_s12_init(&dev, "test-port", MOZA_PEDAL_THROTTLE, &h), 0);
    SimData sim = { 0 };
    sim.gear = 3;
    nwrites = 0;
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 0), 0);
    assert_int_equal(nwrites, 0);
    sim.gear = 4;
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 16), 0);
    assert_int_equal(nwrites, 1);
    uint8_t want[MOZA_PEDAL_HAPTICS_MAX_FRAME];
    int n = moza_pedal_haptics_build_set_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, MOZA_PEDAL_THROTTLE,
                                               MOZA_SLOT_GEAR_SHIFT, true, 125, 60, 0.40, want);
    assert_memory_equal(writes[0], want, n);
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 32), 0);
    assert_int_equal(nwrites, 1);
    assert_int_equal(moza_s12_free(&dev), 0);   /* nothing streaming, nothing to stop */
    assert_int_equal(nwrites, 1);
}

/* Engine frequency follows rpm across the unit's 10..100 Hz without a range set. */
static void engine_follows_rpm(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    HapticEffect h = effect(EFFECT_ENGINERPM);
    h.basefrequency = 0;
    assert_int_equal(moza_s12_init(&dev, "test-port", MOZA_PEDAL_THROTTLE, &h), 0);
    SimData sim = { 0 };
    sim.rpms = 5000;
    sim.maxrpm = 10000;
    nwrites = 0;
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 0), 0);
    assert_int_equal(writes[0][11], 0);
    assert_int_equal(writes[0][12], 55);
    assert_int_equal(moza_s12_free(&dev), 0);
    assert_int_equal(nwrites, 2);
    assert_int_equal(writes[1][8], 0);   /* enable byte of the disable frame */
}

static BitePoint bite(int point, int width)
{
    BitePoint b;
    BitePointSettings settings = { .input = "/nonexistent", .released = 1000, .pressed = 10, .point = point, .width = width };
    bite_point_init(&b, &settings);
    return b;
}

static void bite_travel_follows_calibration(void **state)
{
    (void)state;
    BitePoint b = bite(30, 10);     /* an axis that counts down when pressed */
    assert_float_equal(bite_point_travel(&b.settings, 1000), 0, 1e-9);
    assert_float_equal(bite_point_travel(&b.settings, 505), 0.5, 1e-9);
    assert_float_equal(bite_point_travel(&b.settings, 0), 1, 1e-9);
    assert_float_equal(bite_point_travel(&b.settings, 1023), 0, 1e-9);
    b.settings.pressed = b.settings.released;
    assert_float_equal(bite_point_travel(&b.settings, 500), 0, 1e-9);
}

static void bite_buzzes_in_its_zone(void **state)
{
    (void)state;
    BitePoint b = bite(30, 10);
    assert_float_equal(bite_point_strength(&b, 0.00, 0), 0, 1e-9);
    assert_float_equal(bite_point_strength(&b, 0.24, 16), 0, 1e-9);
    assert_float_equal(bite_point_strength(&b, 0.275, 32), 0.75, 1e-6);
    assert_float_equal(bite_point_strength(&b, 0.30, 48), 1, 1e-6);
    /* Left the zone: silent at once, no pulse on top. */
    assert_float_equal(bite_point_strength(&b, 0.40, 64), 0, 1e-9);
    assert_float_equal(bite_point_strength(&b, 1.00, 80), 0, 1e-9);
}

static void stomping_through_gives_a_pulse(void **state)
{
    (void)state;
    BitePoint b = bite(30, 10);
    /* Pressed already when the race starts: nothing was crossed. */
    assert_float_equal(bite_point_strength(&b, 1, 0), 0, 1e-9);
    assert_float_equal(bite_point_strength(&b, 0, 1000), 1, 1e-9);
    assert_float_equal(bite_point_strength(&b, 0, 1000 + BITE_POINT_PULSE_MS - 1), 1, 1e-9);
    assert_float_equal(bite_point_strength(&b, 0, 1000 + BITE_POINT_PULSE_MS), 0, 1e-9);
    assert_float_equal(bite_point_strength(&b, 1, 2000), 1, 1e-9);
}

/* An unplugged pedal is silent and doesn't stop the device. */
static void missing_pedal_is_silent(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    HapticEffect h = effect(EFFECT_BITEPOINT);
    h.bitepoint = bite(30, 10).settings;
    assert_int_equal(moza_s12_init(&dev, "test-port", MOZA_PEDAL_CLUTCH, &h), 0);
    SimData sim = { 0 };
    nwrites = 0;
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 1000), 0);
    assert_int_equal(moza_s12_update_at(&dev, &h, &sim, 5000), 0);
    assert_int_equal(nwrites, 0);
    assert_int_equal(moza_s12_free(&dev), 0);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(slots_per_effect),
        cmocka_unit_test(init_queries_its_slot),
        cmocka_unit_test(abs_streams_then_stops),
        cmocka_unit_test(gear_change_is_one_burst),
        cmocka_unit_test(engine_follows_rpm),
        cmocka_unit_test(bite_travel_follows_calibration),
        cmocka_unit_test(bite_buzzes_in_its_zone),
        cmocka_unit_test(stomping_through_gives_a_pulse),
        cmocka_unit_test(missing_pedal_is_silent),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
