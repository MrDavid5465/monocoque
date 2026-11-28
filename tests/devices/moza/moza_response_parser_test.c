#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../../src/monocoque/devices/moza/protocol/moza_response_parser.h"

/* Device->host capture (AZOM docs/protocol/wire/checksum.md): frame 1's checksum
 * is 0x7E, so it is doubled, and the third 0x7E starts frame 2. */
static void escaped_checksum_then_next_frame(void **state)
{
    (void)state;
    const uint8_t wire[] = { 0x7e, 0x07, 0x8e, 0x21, 0x00, 0x00, 0x0b, 0x00, 0x00, 0x00, 0x32, 0x7e, 0x7e,
                             0x7e, 0x00, 0x00, 0x17, 0xa2 };
    MozaFrame f[4];
    size_t n = moza_parse_frames(wire, sizeof(wire), f, 4);
    assert_int_equal(n, 2);
    assert_int_equal(f[0].group, 0x8e);
    assert_int_equal(f[0].device, 0x21);
    assert_int_equal(f[0].length, 7);
    assert_int_equal(f[0].payload[6], 0x32);
    assert_int_equal(f[1].group, 0x00);
    assert_int_equal(f[1].device, 0x17);
}

static void bad_checksum_and_noise_are_skipped(void **state)
{
    (void)state;
    const uint8_t wire[] = { 0x01, 0x02, 0x7e, 0x00, 0x00, 0x17, 0xa3,   /* bad checksum */
                             0xff, 0x7e, 0x00, 0x00, 0x17, 0xa2 };
    MozaFrame f[4];
    assert_int_equal(moza_parse_frames(wire, sizeof(wire), f, 4), 1);
    assert_int_equal(f[0].device, 0x17);
}

static void truncated_frame_is_not_returned(void **state)
{
    (void)state;
    const uint8_t wire[] = { 0x7e, 0x07, 0x8e, 0x21, 0x00 };
    MozaFrame f[1];
    assert_int_equal(moza_parse_frames(wire, sizeof(wire), f, 1), 0);
}

/* More frames than fit in one pass: `consumed` lets a reader continue where the pass stopped. */
static void consumed_lets_a_reader_continue(void **state)
{
    (void)state;
    uint8_t wire[5 * 3];
    for (int k = 0; k < 3; k++)
    {
        uint8_t f[5] = { 0x7e, 0x00, 0x00, (uint8_t)(0x12 + k), 0 };
        f[4] = moza_wire_checksum(f, 4);
        memcpy(wire + 5 * k, f, 5);
    }
    MozaFrame out[2];
    size_t consumed = 0;
    assert_int_equal(moza_parse_frames_consumed(wire, sizeof(wire), out, 2, &consumed), 2);
    assert_int_equal(consumed, 10);
    assert_int_equal(moza_parse_frames_consumed(wire + consumed, sizeof(wire) - consumed, out, 2, &consumed), 1);
    assert_int_equal(out[0].device, 0x14);
    assert_int_equal(consumed, 5);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(escaped_checksum_then_next_frame),
        cmocka_unit_test(bad_checksum_and_noise_are_skipped),
        cmocka_unit_test(truncated_frame_is_not_returned),
        cmocka_unit_test(consumed_lets_a_reader_continue),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
