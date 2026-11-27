#ifndef _MOZA_S12_H
#define _MOZA_S12_H

/*
 * MOZA S12 pedal vibration module on its own USB CDC port, built on the Moza
 * module (../moza, ported from AZOM). Each monocoque device entry is one
 * effect on one pedal and drives one of that pedal's nine effect slots:
 *
 *   ABS -> ABS (1)      TYRELOCK -> Lockup (2)    TYRESLIP -> Wheel slip (7)
 *   ENGINE -> Engine (4) GEAR -> Gear shift (6)   SUSPENSION -> Brake threshold (3)
 *
 * The slot names do not matter to the firmware (every slot is an independent
 * oscillator); they only keep two effects on one pedal from sharing a slot.
 */

#include <stdint.h>

#include "../serialdevice.h"
#include "../simdevice.h"
#include "../hapticeffect.h"

/* Tone used when the config gives no frequency. */
#define MOZA_S12_DEFAULT_HZ 50

int moza_s12_slot_for_effect(int effecttype);

int moza_s12_init(SerialDevice* serialdevice, const char* portdev, int pedal, HapticEffect* effect);
int moza_s12_update(SerialDevice* serialdevice, HapticEffect* effect, SimData* simdata);
int moza_s12_update_at(SerialDevice* serialdevice, HapticEffect* effect, SimData* simdata, uint64_t now_ms);
int moza_s12_free(SerialDevice* serialdevice);

#endif
