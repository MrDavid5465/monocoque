#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <stdio.h>

#include "../../../src/monocoque/devices/moza/protocol/moza_pedal_haptics_protocol.h"
#include "moza_test_util.h"

/*
 * Expected bytes are AZOM's tools/pedal-haptics-frame-check vectors: the S12
 * reference frames, frames from moza.pcap (2026-09-11, unit routed behind a
 * wheelbase), and frames worked by hand from the protocol guide.
 */

#define USB MOZA_PEDAL_HAPTICS_USB_DIRECT
#define EXT MOZA_PEDAL_HAPTICS_EXTENDED
#define THROTTLE MOZA_PEDAL_THROTTLE
#define BRAKE MOZA_PEDAL_BRAKE

static uint8_t f[MOZA_PEDAL_HAPTICS_MAX_FRAME];

static void reference_frames(void **state)
{
    (void)state;
    int n;
    n = moza_pedal_haptics_build_set_frame(USB, BRAKE, MOZA_SLOT_TRACTION_CONTROL, true, 500, 50, 32768 / 65535.0, f);
    assert_frame(f, n, "7e0b4d12010102000101f4003280 00a1");
    n = moza_pedal_haptics_build_set_frame(USB, BRAKE, MOZA_SLOT_TRACTION_CONTROL, false, 0, 0, 0, f);
    assert_frame(f, n, "7e0b4d120101020000000000000000f9");
    n = moza_pedal_haptics_build_set_frame(USB, BRAKE, MOZA_SLOT_TRACTION_CONTROL, true, 500, 50, 0.20, f);
    assert_frame(f, n, "7e0b4d12010102000101f40032333387");
    n = moza_pedal_haptics_build_set_frame(USB, BRAKE, MOZA_SLOT_ABS, true, 500, 50, 32768 / 65535.0, f);
    assert_frame(f, n, "7e0b4d12010102010101f4003280 00a2");
    n = moza_pedal_haptics_build_disable_frame(USB, BRAKE, MOZA_SLOT_ABS, f);
    assert_frame(f, n, "7e0b4d120101020100000000000000fa");
    n = moza_pedal_haptics_build_set_frame(USB, BRAKE, MOZA_SLOT_ENGINE_VIBRATION, true, 1000, 60, 0.20, f);
    assert_frame(f, n, "7e0b4d12010102040103e8003c33338b");
    n = moza_pedal_haptics_build_query_frame(USB, BRAKE, MOZA_SLOT_TRACTION_CONTROL, f);
    assert_frame(f, n, "7e0b4d120102020000000000000000fa");
    n = moza_pedal_haptics_build_set_frame(EXT, BRAKE, MOZA_SLOT_TRACTION_CONTROL, true, 500, 50, 32768 / 65535.0, f);
    assert_frame(f, n, "7e0c4d1f1e010102000101f4003280 00cd");
}

static void captured_frames(void **state)
{
    (void)state;
    int n;
    n = moza_pedal_haptics_build_set_frame(EXT, BRAKE, MOZA_SLOT_LOCKUP, true, 50, 50, 32767 / 65535.0, f);
    assert_frame(f, n, "7e0c4d1f1e0101020201003200327fff0a");
    n = moza_pedal_haptics_build_set_frame(EXT, THROTTLE, MOZA_SLOT_TRACTION_CONTROL, true, 200, 81, 40631 / 65535.0, f);
    assert_frame(f, n, "7e0c4d1f1e010101000100c800519eb793");
    n = moza_pedal_haptics_build_set_frame(EXT, THROTTLE, MOZA_SLOT_WHEEL_SLIP, true, 400, 40, 20315 / 65535.0, f);
    assert_frame(f, n, "7e0c4d1f1e0101010701019000284f5b8f");
    n = moza_pedal_haptics_build_disable_frame(EXT, BRAKE, MOZA_SLOT_LOCKUP, f);
    assert_frame(f, n, "7e0c4d1f1e010102020000000000000027");
    n = moza_pedal_haptics_build_road_texture_frame(EXT, BRAKE, false, 0, 0, f);
    assert_frame(f, n, "7e0c4d1f1e01010208000000000000002d");
    n = moza_pedal_haptics_build_disable_frame(EXT, THROTTLE, MOZA_SLOT_TRACTION_CONTROL, f);
    assert_frame(f, n, "7e0c4d1f1e010101000000000000000024");
    n = moza_pedal_haptics_build_disable_frame(EXT, THROTTLE, MOZA_SLOT_WHEEL_SLIP, f);
    assert_frame(f, n, "7e0c4d1f1e01010107000000000000002b");
}

static void streamed_frames(void **state)
{
    (void)state;
    int n;
    /* A firmware-timed burst is one enable frame carrying the pulse length. */
    n = moza_pedal_haptics_build_set_frame(USB, THROTTLE, MOZA_SLOT_GEAR_SHIFT, true, 100, 50, 0.70, f);
    assert_frame(f, n, "7e0b4d12010101060100640032b3327a");
    /* Road texture streams a position with the stream duration. */
    n = moza_pedal_haptics_build_road_texture_frame(USB, BRAKE, true, 73, 0.30, f);
    assert_frame(f, n, "7e0b4d12010102080101f400494ccc58");
    n = moza_pedal_haptics_build_road_texture_frame(USB, THROTTLE, false, 0, 0, f);
    assert_frame(f, n, "7e0b4d12010101080000000000000000");
}

static void encoders(void **state)
{
    (void)state;
    assert_int_equal(moza_pedal_haptics_encode_strength(0.20), 13107);
    assert_int_equal(moza_pedal_haptics_encode_strength(1.0), 65535);
    assert_int_equal(moza_pedal_haptics_encode_strength(0.0), 0);
    assert_int_equal(moza_pedal_haptics_encode_frequency(5), 10);
    assert_int_equal(moza_pedal_haptics_encode_frequency(250), 100);
    assert_int_equal(moza_pedal_haptics_clamp_duration(90000), 60000);
    assert_int_equal(moza_pedal_haptics_clamp_road_position(150), 100);
    assert_false(moza_pedal_haptics_is_timed_slot(MOZA_SLOT_ENGINE_VIBRATION));
    assert_false(moza_pedal_haptics_is_timed_slot(MOZA_SLOT_ROAD_TEXTURE));
    assert_true(moza_pedal_haptics_is_timed_slot(MOZA_SLOT_ABS));
}

/* Reply from the guide: 7e 0b cd 21 01 02 02 00 00 00 00 00 00 00 00 89. */
static void query_reply_parses(void **state)
{
    (void)state;
    const uint8_t body[] = { 0xcd, 0x21, 0x01, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    uint8_t pedal, slot;
    bool enabled;
    uint16_t remaining, frequency, strength;

    assert_true(moza_pedal_haptics_parse_query_response(body, sizeof(body), USB, &pedal, &slot, &enabled,
                                                        &remaining, &frequency, &strength));
    assert_int_equal(pedal, BRAKE);
    assert_int_equal(slot, MOZA_SLOT_TRACTION_CONTROL);
    assert_false(enabled);
    assert_false(moza_pedal_haptics_parse_query_response(body, sizeof(body), EXT, &pedal, &slot, &enabled,
                                                         &remaining, &frequency, &strength));
    assert_false(moza_pedal_haptics_parse_query_response(body, 6, USB, &pedal, &slot, &enabled,
                                                         &remaining, &frequency, &strength));
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(reference_frames),
        cmocka_unit_test(captured_frames),
        cmocka_unit_test(streamed_frames),
        cmocka_unit_test(encoders),
        cmocka_unit_test(query_reply_parses),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
