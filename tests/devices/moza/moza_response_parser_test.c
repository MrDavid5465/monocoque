#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <stdio.h>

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

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(escaped_checksum_then_next_frame),
        cmocka_unit_test(bad_checksum_and_noise_are_skipped),
        cmocka_unit_test(truncated_frame_is_not_returned),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
