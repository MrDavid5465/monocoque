#ifndef _MOZA_PEDAL_HAPTICS_EFFECT_SCHEDULER_H
#define _MOZA_PEDAL_HAPTICS_EFFECT_SCHEDULER_H

/*
 * When a pedal vibration slot needs a frame: an effect is held on by
 * re-sending inside its streamed duration, re-sent sooner when its strength or
 * frequency changes, and stopped with an explicit disable.
 *
 * Port of the per-slot rules of AZOM Devices/PedalHaptics/PedalHapticsEffectScheduler.cs
 * (ClassifyLocked). AZOM also picks between 27 slots sharing one paced link;
 * in monocoque every slot is its own device entry, so only the rules are ported.
 */

#include <stdbool.h>
#include <stdint.h>

/* Below this a slot counts as silent (decay tails do nothing audible). */
#define MOZA_PEDAL_HAPTICS_MIN_GAIN 0.002

typedef enum
{
    MOZA_PEDAL_HAPTICS_DUE_NONE      = 0,
    MOZA_PEDAL_HAPTICS_DUE_UPDATE    = 1,
    MOZA_PEDAL_HAPTICS_DUE_ENABLE    = 2,
    MOZA_PEDAL_HAPTICS_DUE_EXPIRING  = 3,
    MOZA_PEDAL_HAPTICS_DUE_DISABLE   = 4,
}
MozaPedalHapticsDue;

typedef struct
{
    bool sent_on;
    uint16_t sent_strength;
    uint16_t sent_frequency;
    uint64_t sent_ms;
}
MozaPedalHapticsSlotState;

/*
 * Classify one slot at `now_ms` for the wanted gain (0..1) and frequency field
 * (Hz, or road position for slot 8, already encoded).
 */
MozaPedalHapticsDue moza_pedal_haptics_classify(const MozaPedalHapticsSlotState* state, uint64_t now_ms,
                                                double gain01, uint16_t frequency);

/* Record that a frame for `due` went out. */
void moza_pedal_haptics_mark_sent(MozaPedalHapticsSlotState* state, MozaPedalHapticsDue due, uint64_t now_ms,
                                  double gain01, uint16_t frequency);

#endif
