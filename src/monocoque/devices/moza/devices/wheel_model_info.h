#ifndef _MOZA_WHEEL_MODEL_INFO_H
#define _MOZA_WHEEL_MODEL_INFO_H

/*
 * LED layout per wheel rim, keyed by the model name the wheel reports on
 * group 0x07 cmd 01.
 *
 * Port of the LED columns of AZOM Devices/WheelModelInfo.cs (KnownModels).
 * Reference: AZOM docs/protocol/identity/known-wheel-models.md.
 */

#include <stdbool.h>
#include <stdint.h>

#define MOZA_MAX_BUTTON_LEDS 16

typedef struct
{
    /* Matched with a prefix compare, in table order (longest prefixes first). */
    const char* prefix;
    const char* friendly_name;
    int rpm_led_count;
    int button_led_count;
    /*
     * Protocol index of each button LED when they are not 0..n-1, or NULL.
     * CS V2.1 lights indices 0,1,3,6,8,9 and its buttons stay dark unless the
     * bitmask window names exactly those.
     */
    const int* button_led_map;
    /* Bare "CS" rim: also needs the old-protocol 0x41 FD DE RPM bitmask. */
    bool uses_legacy_rpm_telemetry;
}
MozaWheelModelInfo;

/* NULL when the model name matches no known rim. */
const MozaWheelModelInfo* moza_wheel_model_lookup(const char* model_name);

/* Bits 0..rpm_led_count-1. */
uint32_t moza_wheel_rpm_window_mask(const MozaWheelModelInfo* info);

/* Bits of button_led_map, or 0 for a contiguous layout (what PitHouse sends). */
uint32_t moza_wheel_button_window_mask(const MozaWheelModelInfo* info);

/* Protocol index of the n-th button LED. */
int moza_wheel_button_led_index(const MozaWheelModelInfo* info, int n);

#endif
