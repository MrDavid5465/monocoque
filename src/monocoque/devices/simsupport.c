#include <string.h>

#include "simsupport.h"
#include "../simulatorapi/simapi/simapi/simmapper.h"
#include "../slog/slog.h"

SimInfo sim_support(const SimInfo* siminfo)
{
    SimInfo si = *siminfo;
    bool from_simd = si.isSimOn && si.mapapi == SIMULATORAPI_SIMAPI_TEST;
    if (from_simd && strcmp(simapi_gametofullstr(si.simulatorexe), "default") == 0)
    {
        slogi("sim %i is newer than this build; using the haptic data simd has for it", si.simulatorexe);
        si.SimSupportsHapticEffects = true;
    }
    return si;
}
