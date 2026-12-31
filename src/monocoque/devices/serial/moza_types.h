#ifndef _MOZA_TYPES_H
#define _MOZA_TYPES_H

/* Per-device state of the drivers built on the Moza module (../moza). */

#include <stdbool.h>
#include <stdint.h>

#include "../moza/devices/wheel_model_info.h"
#include "../moza/devices/pedal_haptics/pedal_haptics_effect_scheduler.h"
#include "bite_point.h"

typedef struct
{
    const MozaWheelModelInfo* info;
    /* Protocol index of the ABS / TC indicator button LED, -1 for none. */
    int abs_led;
    int tc_led;
    bool abs_shown;
    bool tc_shown;
    bool fuel_gauge;
    uint32_t rpm_mask;
    uint32_t gauge_mask;
    uint32_t button_mask;
    uint64_t rpm_mask_ms;
    uint64_t button_mask_ms;
    uint64_t colors_ms;
}
MozaWheelState;

typedef struct
{
    uint8_t pedal;
    uint8_t slot;
    uint32_t last_gear;
    bool gear_seen;
    MozaPedalHapticsSlotState slot_state;
    BitePoint bite_point;
}
MozaS12State;

#endif
