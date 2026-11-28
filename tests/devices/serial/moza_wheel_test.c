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
    assert_int_equal(moza_wheel_init(&dev, "test-port", NULL, 0, 0), 0);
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
    assert_int_equal(moza_wheel_init(&dev, "test-port", NULL, 0, 0), 0);
    assert_string_equal(dev.u.mozawheel.info->friendly_name, "CS V2");
    assert_int_equal(flushes, 1);
}

static void unknown_model_fails(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "Nonsense", 0, 0), -1);
    assert_int_equal(moza_wheel_init(&dev, "test-port", NULL, 0, 0), -1);   /* no answer */
}

/* RPM bitmask is the 8-byte active+window form with the CS V2.1's 10-LED window. */
static void update_sends_windowed_rpm_mask(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 0, 0), 0);

    SimData sim = { 0 };
    sim.rpms = 9500;
    sim.maxrpm = 10000;
    nwrites = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10000), 0);
    MozaFrame m = written(nwrites - 1);
    const uint8_t want[] = { 0x1a, 0x00, 0xff, 0x03, 0x00, 0x00, 0xff, 0x03, 0x00, 0x00 };
    assert_int_equal(m.length, sizeof(want));
    assert_memory_equal(m.payload, want, sizeof(want));
    assert_int_equal(slip_calls_abs + slip_calls_slip, 0);   /* buttons left alone */

    /* unchanged within 250 ms: nothing new */
    int before = nwrites;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 10100), 0);
    assert_int_equal(nwrites, before);
}

/* ABS on button 3: protocol LED 3 (the map is 0,1,3,6,8,9) flashes while ABS works. */
static void abs_indicator_flashes(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 3, 0), 0);
    assert_int_equal(dev.u.mozawheel.abs_led, 3);
    assert_int_equal(dev.u.mozawheel.tc_led, -1);

    SimData sim = { 0 };
    sim.brake = 0.8;
    slip = 0.3;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 2 * MOZA_WHEEL_FLASH_MS), 0);
    assert_true(dev.u.mozawheel.abs_shown);
    assert_int_equal(dev.u.mozawheel.button_mask, 0x34b);
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 3 * MOZA_WHEEL_FLASH_MS), 0);
    assert_int_equal(dev.u.mozawheel.button_mask, 0x34b & ~(1u << 3));

    /* off the brake: indicator back to steady */
    sim.brake = 0;
    assert_int_equal(moza_wheel_update_at(&dev, &sim, 5 * MOZA_WHEEL_FLASH_MS), 0);
    assert_false(dev.u.mozawheel.abs_shown);
    assert_int_equal(dev.u.mozawheel.button_mask, 0x34b);
}

static void free_turns_leds_off(void **state)
{
    (void)state;
    reset_stubs();
    SerialDevice dev = { 0 };
    assert_int_equal(moza_wheel_init(&dev, "test-port", "CS V2.1", 1, 2), 0);
    nwrites = 0;
    assert_int_equal(moza_wheel_free(&dev), 0);
    assert_int_equal(nwrites, 2);
    const uint8_t rpm_off[] = { 0x1a, 0x00, 0, 0, 0, 0, 0xff, 0x03, 0, 0 };
    assert_memory_equal(written(0).payload, rpm_off, sizeof(rpm_off));
    const uint8_t buttons_off[] = { 0x1a, 0x01, 0, 0, 0, 0, 0x4b, 0x03, 0, 0 };
    assert_memory_equal(written(1).payload, buttons_off, sizeof(buttons_off));
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(rpm_mask_thresholds),
        cmocka_unit_test(init_reads_model_and_sends_colors),
        cmocka_unit_test(model_reply_behind_debug_chatter),
        cmocka_unit_test(unknown_model_fails),
        cmocka_unit_test(update_sends_windowed_rpm_mask),
        cmocka_unit_test(abs_indicator_flashes),
        cmocka_unit_test(free_turns_leds_off),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
