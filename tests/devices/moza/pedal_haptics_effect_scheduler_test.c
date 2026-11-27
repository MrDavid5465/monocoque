#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdint.h>
#include <stdio.h>

#include "../../../src/monocoque/devices/moza/devices/pedal_haptics/pedal_haptics_effect_scheduler.h"

#define NONE MOZA_PEDAL_HAPTICS_DUE_NONE
#define UPDATE MOZA_PEDAL_HAPTICS_DUE_UPDATE
#define ENABLE MOZA_PEDAL_HAPTICS_DUE_ENABLE
#define EXPIRING MOZA_PEDAL_HAPTICS_DUE_EXPIRING
#define DISABLE MOZA_PEDAL_HAPTICS_DUE_DISABLE

static void stream_cadence(void **state)
{
    (void)state;
    MozaPedalHapticsSlotState s = { 0 };

    assert_int_equal(moza_pedal_haptics_classify(&s, 1000, 0, 50), NONE);
    assert_int_equal(moza_pedal_haptics_classify(&s, 1000, 0.5, 50), ENABLE);
    moza_pedal_haptics_mark_sent(&s, ENABLE, 1000, 0.5, 50);

    /* unchanged: nothing until the 100 ms refresh */
    assert_int_equal(moza_pedal_haptics_classify(&s, 1050, 0.5, 50), NONE);
    assert_int_equal(moza_pedal_haptics_classify(&s, 1100, 0.5, 50), UPDATE);
    /* changed: not before 20 ms, then at once */
    assert_int_equal(moza_pedal_haptics_classify(&s, 1010, 0.6, 50), NONE);
    assert_int_equal(moza_pedal_haptics_classify(&s, 1020, 0.6, 50), UPDATE);
    assert_int_equal(moza_pedal_haptics_classify(&s, 1020, 0.5, 60), UPDATE);
    /* half the streamed duration unsent is urgent */
    assert_int_equal(moza_pedal_haptics_classify(&s, 1250, 0.5, 50), EXPIRING);
}

static void silence_disables_once(void **state)
{
    (void)state;
    MozaPedalHapticsSlotState s = { 0 };
    moza_pedal_haptics_mark_sent(&s, ENABLE, 0, 0.5, 50);
    assert_int_equal(moza_pedal_haptics_classify(&s, 5, 0.001, 50), DISABLE);
    moza_pedal_haptics_mark_sent(&s, DISABLE, 5, 0, 0);
    assert_false(s.sent_on);
    assert_int_equal(moza_pedal_haptics_classify(&s, 500, 0, 0), NONE);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(stream_cadence),
        cmocka_unit_test(silence_disables_once),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
