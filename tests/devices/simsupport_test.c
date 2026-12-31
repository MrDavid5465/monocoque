#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>
#include <cmocka.h>

#include "../../src/monocoque/devices/simsupport.h"

static SimInfo sim(int exe, int mapapi)
{
    SimInfo si = {0};
    si.isSimOn = true;
    si.simulatorexe = exe;
    si.mapapi = mapapi;
    return si;
}

static void a_sim_only_simd_knows_gets_haptics(void** state)
{
    SimInfo si = sim(999999999, SIMULATORAPI_SIMAPI_TEST);
    assert_true(sim_support(&si).SimSupportsHapticEffects);
    assert_false(si.SimSupportsHapticEffects);
}

static void a_known_sim_keeps_its_answer(void** state)
{
    SimInfo truck = sim(SIMULATOREXE_EUROTRUCKS2, SIMULATORAPI_SIMAPI_TEST);
    assert_false(sim_support(&truck).SimSupportsHapticEffects);
    SimInfo ac = sim(SIMULATOREXE_ASSETTO_CORSA, SIMULATORAPI_SIMAPI_TEST);
    ac.SimSupportsHapticEffects = true;
    assert_true(sim_support(&ac).SimSupportsHapticEffects);
}

static void without_simd_an_unknown_sim_has_no_data(void** state)
{
    SimInfo si = sim(999999999, SIMULATORAPI_ASSETTO_CORSA);
    assert_false(sim_support(&si).SimSupportsHapticEffects);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(a_sim_only_simd_knows_gets_haptics),
        cmocka_unit_test(a_known_sim_keeps_its_answer),
        cmocka_unit_test(without_simd_an_unknown_sim_has_no_data),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
