#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "../../../src/monocoque/devices/serial/moza_wheel.h"
#include "../../../src/monocoque/devices/moza/devices/led/moza_led_device_manager.h"
#include "moza_test_stubs.h"

static void rpm_mask_thresholds(void **state)
{
    (void)state;
    assert_int_equal(moza_wheel_rpm_mask(10, 7000, 10000, 0), 0);
    assert_int_equal(moza_wheel_rpm_mask(10, 7500, 10000, 0), 0x001);
    assert_int_equal(moza_wheel_rpm_mask(10, 9500, 10000, 0), 0x3ff);
    assert_int_equal(moza_wheel_rpm_mask(10, 9700, 10000, 0), 0x3ff);
    /* flashing at the limiter */
    assert_int_equal(moza_wheel_rpm_mask(10, 9900, 10000, 0), 0x3ff);
    assert_int_equal(moza_wheel_rpm_mask(10, 9900, 10000, MOZA_WHEEL_FLASH_MS), 0);
    assert_int_equal(moza_wheel_rpm_mask(10, 5000, 0, 0), 0);
}

/* The model name is read from the wheel when the config does not give one. */
static void init_reads_model_and_sends_colors(void **state)
{
    (void)state;
    reset_stubs();
    /* 7e 08 87 71 01 "CS V2.1" [chk] */
    uint8_t answer[16] = { 0x7e, 0x08, 0x87, 0x71, 0x01, 'C', 'S', ' ', 'V', '2', '.', '1' };
    answer[12] = moza_wire_checksum(answer, 12);
    reply = answer;
    reply_size = 13;

    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", NULL, 0, 0, false), 0);
    assert_string_equal(dev.u.mozawheel.info->friendly_name, "CS V2");
    assert_int_equal(dev.baudrate, 115200);

    /* model query, two rpm colour chunks (10 LEDs), keepalive */
    assert_int_equal(nwrites, 4);
    MozaFrame q = written(0);
    assert_int_equal(q.group, 0x07);
    assert_int_equal(written(1).payload[0], MOZA_LED_CMD_LIVE_COLORS);
    assert_int_equal(written(2).length, 2 + 5 * 4);
    assert_int_equal(written(3).group, 0x43);
}

/* The base and wheel stream their firmware debug log (group 0x0E); the answer comes after it.
 * Seen on David's R12 + CS V2.1: a single 512-byte read held only 0x0E frames. */
static void model_reply_behind_debug_chatter(void **state)
{
    (void)state;
    reset_stubs();
    static uint8_t stream[700];
    size_t n = 0;
    while (n < 600)
    {
        uint8_t log[] = { 0x7e, 0x05, 0x0e, 0x21, 0x01, 0x02, 0x03, 0x04, 0x05, 0x00 };
        log[9] = moza_wire_checksum(log, 9);
        memcpy(stream + n, log, sizeof(log));
        n += sizeof(log);
    }
    uint8_t answer[13] = { 0x7e, 0x08, 0x87, 0x71, 0x01, 'C', 'S', ' ', 'V', '2', '.', '1' };
    answer[12] = moza_wire_checksum(answer, 12);
    memcpy(stream + n, answer, sizeof(answer));
    reply = stream;
    reply_size = n + sizeof(answer);

    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", NULL, 0, 0, false), 0);
    assert_string_equal(dev.u.mozawheel.info->friendly_name, "CS V2");
    assert_int_equal(flushes, 1);
}

static void unknown_model_fails(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "Nonsense", 0, 0, false), -1);
    assert_int_equal(moza_wheel_init(&dev, "test-port", NULL, 0, 0, false), -1);   /* no answer */
}

/* The strip stays owned: every bit set in the 8-byte active+window form, lit LEDs carried by colour, unlit black.
 * A bitmask with the dark LEDs cleared lets the wheel's idle effect play in the gaps (seen on the CS V2.1). */
static void update_owns_the_strip(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 0, 0, false), 0);

    SimData sim = { 0 };
    sim.rpms = 1000;
    sim.maxrpm = 10000;
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10000), 0);
    /* two colour chunks + keepalive, then the bitmask */
    assert_int_equal(nwrites, 4);
    MozaFrame c = written(0);
    assert_int_equal(c.payload[0], MOZA_LED_CMD_LIVE_COLORS);
    for (int i = 0; i < 5; i++)
    {
        assert_int_equal(c.payload[2 + 4 * i + 1] | c.payload[2 + 4 * i + 2] | c.payload[2 + 4 * i + 3], 0);   /* black */
    }
    const uint8_t owned[] = { 0x1a, 0x00, 0xff, 0x03, 0x00, 0x00, 0xff, 0x03, 0x00, 0x00 };
    assert_memory_equal(written(3).payload, owned, sizeof(owned));

    /* 75 %: the first LED gets its colour, the bitmask does not change */
    sim.rpms = 7500;
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10016), 0);
    assert_int_equal(nwrites, 3);
    c = written(0);
    assert_int_equal(c.payload[2], 0);
    assert_int_equal(c.payload[3] | c.payload[4] | c.payload[5], 0xff);   /* LED 0 lit */
    assert_int_equal(c.payload[7] | c.payload[8] | c.payload[9], 0);      /* LED 1 black */

    /* unchanged: nothing until the bitmask keepalive at 250 ms */
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10100), 0);
    assert_int_equal(nwrites, 0);
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10250), 0);
    assert_int_equal(nwrites, 1);
    assert_memory_equal(written(0).payload, owned, sizeof(owned));
    assert_int_equal(slip_calls_abs + slip_calls_slip, 0);   /* buttons left alone */
}

/* ABS on button 3: protocol LED 3 (the map is 0,1,3,6,8,9) flashes amber and black while ABS works. */
static void abs_indicator_flashes(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 3, 0, false), 0);
    assert_int_equal(dev.u.mozawheel.abs_led, 3);
    assert_int_equal(dev.u.mozawheel.tc_led, -1);

    SimData sim = { 0 };
    sim.brake = 0.8;
    slip = 0.3;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 2 * MOZA_WHEEL_FLASH_MS), 0);
    assert_true(dev.u.mozawheel.abs_shown);
    assert_int_equal(dev.u.mozawheel.button_mask, 1u << 3);
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 3 * MOZA_WHEEL_FLASH_MS), 0);
    assert_int_equal(dev.u.mozawheel.button_mask, 0);

    /* the button bitmask keeps every mapped button, window 0x34b */
    int found = 0;
    for (int i = 0; i < nwrites && i < MAX_WRITES; i++)
    {
        MozaFrame f = written(i);
        if (f.payload[0] == 0x1a && f.payload[1] == 0x01)
        {
            const uint8_t want[] = { 0x1a, 0x01, 0x4b, 0x03, 0x00, 0x00, 0x4b, 0x03, 0x00, 0x00 };
            assert_memory_equal(f.payload, want, sizeof(want));
            found++;
        }
    }
    assert_true(found > 0);

    /* off the brake: indicator back to steady white */
    sim.brake = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 5 * MOZA_WHEEL_FLASH_MS), 0);
    assert_false(dev.u.mozawheel.abs_shown);
    assert_int_equal(dev.u.mozawheel.button_mask, 0);
}

static void free_turns_leds_off(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 1, 2, false), 0);
    nwrites = 0;
    assert_int_equal(moza_wheel_free(&dev), 0);
    assert_int_equal(nwrites, 2);
    const uint8_t rpm_off[] = { 0x1a, 0x00, 0, 0, 0, 0, 0xff, 0x03, 0, 0 };
    assert_memory_equal(written(0).payload, rpm_off, sizeof(rpm_off));
    const uint8_t buttons_off[] = { 0x1a, 0x01, 0, 0, 0, 0, 0x4b, 0x03, 0, 0 };
    assert_memory_equal(written(1).payload, buttons_off, sizeof(buttons_off));
}

/* The fuel gauge fills the strip in blue below the shift-light range, and gives way to the shift lights in it. */
static void fuel_gauge_fills_under_the_shift_lights(void **state)
{
    (void)state;
    SimData sim = { 0 };
    sim.rpms = 5000;
    sim.maxrpm = 10000;
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0);        /* no capacity: this sim gives no fuel level */
    sim.fuelcapacity = 80;
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0);
    sim.fuel = 1;
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0x001);    /* nearly empty still shows one */
    sim.fuel = 40;
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0x01f);
    sim.fuel = 90;
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0x3ff);
    sim.rpms = 7500;
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0);
    sim.rpms = 10000;                                           /* also in the dark half of the flash */
    assert_int_equal(moza_wheel_fuel_mask(10, &sim), 0);

    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 0, 0, true), 0);
    sim.rpms = 5000;
    sim.fuel = 16;                                              /* 20 %: two LEDs */
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10000), 0);
    MozaFrame c = written(0);
    const uint8_t blue[] = { 0, 0x00, 0x60, 0xff, 1, 0x00, 0x60, 0xff, 2, 0, 0, 0 };
    assert_memory_equal(&c.payload[2], blue, sizeof(blue));

    /* a change of level alone repaints the strip */
    sim.fuel = 24;
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10016), 0);
    assert_int_equal(nwrites, 3);
    c = written(0);
    assert_int_equal(c.payload[2 + 2 * 4 + 3], 0xff);

    /* shift lights take over in their own colour: LED 0 green, LED 1 dark */
    sim.rpms = 7500;
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10032), 0);
    c = written(0);
    const uint8_t shift[] = { 0, 0x00, 0xff, 0x00, 1, 0, 0, 0 };
    assert_memory_equal(&c.payload[2], shift, sizeof(shift));
}

static void fuel_gauge_is_off_by_default(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 0, 0, false), 0);
    SimData sim = { 0 };
    sim.fuel = sim.fuelcapacity = 80;
    sim.maxrpm = 10000;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10000), 0);
    assert_int_equal(dev.u.mozawheel.gauge_mask, 0);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(rpm_mask_thresholds),
        cmocka_unit_test(init_reads_model_and_sends_colors),
        cmocka_unit_test(model_reply_behind_debug_chatter),
        cmocka_unit_test(unknown_model_fails),
        cmocka_unit_test(update_owns_the_strip),
        cmocka_unit_test(fuel_gauge_fills_under_the_shift_lights),
        cmocka_unit_test(fuel_gauge_is_off_by_default),
        cmocka_unit_test(abs_indicator_flashes),
        cmocka_unit_test(free_turns_leds_off),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
