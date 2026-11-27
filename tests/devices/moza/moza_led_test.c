#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <stdio.h>

#include "../../../src/monocoque/devices/moza/devices/led/moza_led_device_manager.h"
#include "../../../src/monocoque/devices/moza/devices/wheel_model_info.h"
#include "moza_test_util.h"

static uint8_t f[MOZA_MAX_FRAME];

/* Windows PitHouse sends to a CS V2.1 (idk.pcapng, MOZA CS V2.pcapng). */
static void cs_v21_windows(void **state)
{
    (void)state;
    const MozaWheelModelInfo* cs = moza_wheel_model_lookup("CS V2.1");
    assert_non_null(cs);
    assert_int_equal(moza_wheel_rpm_window_mask(cs), 0x3ff);
    assert_int_equal(moza_wheel_button_window_mask(cs), 0x34b);
    assert_int_equal(moza_wheel_button_led_index(cs, 2), 3);
}

/* "CS V2.1" must win over the bare "CS" legacy rim. */
static void longer_prefix_matches_first(void **state)
{
    (void)state;
    assert_false(moza_wheel_model_lookup("CS V2.1")->uses_legacy_rpm_telemetry);
    assert_true(moza_wheel_model_lookup("CS")->uses_legacy_rpm_telemetry);
    assert_string_equal(moza_wheel_model_lookup("RS Leather # W00")->friendly_name, "RS Leather Round");
    assert_null(moza_wheel_model_lookup("unknown"));
    /* Contiguous button layouts send window 0, as PitHouse does. */
    assert_int_equal(moza_wheel_button_window_mask(moza_wheel_model_lookup("W17")), 0);
}

/* 8-byte active+window form (AZOM docs/protocol/leds/color-commands.md);
 * checksums worked from AZOM's wire_checksum, not from this builder. */
static void bitmask_frame(void **state)
{
    (void)state;
    int n = moza_led_build_bitmask(MOZA_LED_GROUP_SHIFT, 0x03ff, 0x03ff, f);
    assert_frame(f, n, "7e 0a 3f 17 1a 00 ff 03 00 00 ff 03 00 00 09");
    n = moza_led_build_bitmask(MOZA_LED_GROUP_BUTTON, 0, 0x34b, f);
    assert_frame(f, n, "7e 0a 3f 17 1a 01 00 00 00 00 4b 03 00 00 54");
}

/* A chunk carries only real entries: no zero or 0xFF padding. */
static void color_chunk_has_no_padding(void **state)
{
    (void)state;
    MozaLedColor colors[] = { { 0, 0x00, 0xff, 0x00 }, { 1, 0xff, 0x00, 0x00 } };
    int n = moza_led_build_color_chunk(MOZA_LED_GROUP_SHIFT, colors, 2, f);
    assert_int_equal(n, 4 + 2 + 8 + 1);
    assert_int_equal(f[1], 10);
    assert_int_equal(moza_led_build_color_chunk(MOZA_LED_GROUP_SHIFT, colors, 0, f), -1);
    assert_int_equal(moza_led_build_color_chunk(MOZA_LED_GROUP_SHIFT, colors, 6, f), -1);
}

static void keepalives(void **state)
{
    (void)state;
    int n = moza_build_heartbeat_frame(0x17, f);
    assert_frame(f, n, "7e 00 00 17 a2");
    n = moza_build_keepalive_frame(0x17, f);
    assert_frame(f, n, "7e 01 43 17 00 e6");
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(cs_v21_windows),
        cmocka_unit_test(longer_prefix_matches_first),
        cmocka_unit_test(bitmask_frame),
        cmocka_unit_test(color_chunk_has_no_padding),
        cmocka_unit_test(keepalives),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
