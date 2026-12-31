#ifndef _SIMSUPPORT_H
#define _SIMSUPPORT_H

#include "../simulatorapi/simapi/simapi/simapi.h"

/*
 * What the running sim supports, for setting up devices.
 *
 * simd can be newer than the simapi built into monocoque and report a sim this
 * build has never heard of. simapi then says it supports nothing, although simd
 * delivers its telemetry in full. Such a sim gets its haptic effects: without
 * slip or suspension data they stay silent anyway.
 */
SimInfo sim_support(const SimInfo* siminfo);

#endif
