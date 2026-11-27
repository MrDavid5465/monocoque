#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <stdio.h>

#include "../../../src/monocoque/devices/moza/protocol/moza_protocol.h"
#include "moza_test_util.h"

/* Captured host->device frame (AZOM docs/protocol/wire/checksum.md, 2026-04-18):
 * its checksum is 0x7E, which goes out doubled. */
static void checksum_0x7e_is_doubled_on_the_wire(void **state)
{
    (void)state;
    uint8_t payload[] = { 0x1a, 0x01, 0x3d, 0x3f, 0x00, 0x00 };
    uint8_t frame[MOZA_MAX_FRAME];
    uint8_t wire[MOZA_MAX_WIRE_FRAME];

    int n = moza_build_frame(0x3f, 0x17, payload, sizeof(payload), frame);
    assert_int_equal(n, 11);
    assert_int_equal(frame[10], 0x7e);

    n = moza_stuff_frame(frame, n, wire, sizeof(wire));
    assert_frame(wire, n, "7e 06 3f 17 1a 01 3d 3f 00 00 7e 7e");
}

/* A 0x7E in the body counts twice toward the checksum and is doubled. */
static void body_0x7e_counts_twice(void **state)
{
    (void)state;
    uint8_t payload[] = { 0x7e };
    uint8_t frame[MOZA_MAX_FRAME];
    uint8_t wire[MOZA_MAX_WIRE_FRAME];

    int n = moza_build_frame(0x3f, 0x17, payload, sizeof(payload), frame);
    /* 0x0d + 7e + 01 + 3f + 17 + 7e, plus 7e once more for the stuffing */
    assert_int_equal(frame[4 + 1], (0x0d + 0x7e + 0x01 + 0x3f + 0x17 + 0x7e + 0x7e) & 0xff);
    assert_int_equal(moza_stuffed_frame_size(frame, n), n + 1);
    n = moza_stuff_frame(frame, n, wire, sizeof(wire));
    assert_int_equal(wire[4], 0x7e);
    assert_int_equal(wire[5], 0x7e);
}

static void stuffing_refuses_a_short_buffer(void **state)
{
    (void)state;
    uint8_t payload[] = { 0x1a, 0x01, 0x3d, 0x3f, 0x00, 0x00 };
    uint8_t frame[MOZA_MAX_FRAME];
    uint8_t wire[11];
    int n = moza_build_frame(0x3f, 0x17, payload, sizeof(payload), frame);
    assert_int_equal(moza_stuff_frame(frame, n, wire, sizeof(wire)), -1);
}

static void payload_over_64_bytes_is_rejected(void **state)
{
    (void)state;
    uint8_t payload[MOZA_MAX_PAYLOAD + 1] = { 0 };
    uint8_t frame[MOZA_MAX_FRAME + 1];
    assert_int_equal(moza_build_frame(0x3f, 0x17, payload, sizeof(payload), frame), -1);
}

static void reply_transforms(void **state)
{
    (void)state;
    assert_int_equal(moza_reply_group(0x21), 0xa1);
    assert_int_equal(moza_swap_nibbles(0x13), 0x31);
    assert_int_equal(moza_swap_nibbles(0x17), 0x71);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(checksum_0x7e_is_doubled_on_the_wire),
        cmocka_unit_test(body_0x7e_counts_twice),
        cmocka_unit_test(stuffing_refuses_a_short_buffer),
        cmocka_unit_test(payload_over_64_bytes_is_rejected),
        cmocka_unit_test(reply_transforms),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
