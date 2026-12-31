#ifndef _MOZA_WHEEL_H
#define _MOZA_WHEEL_H

/*
 * Moza wheel LEDs through the base's serial port, built on the Moza module
 * (../moza, ported from AZOM): the RPM strip as shift lights, and optionally
 * two button backlights as ABS and TC indicators.
 */

#include <stdbool.h>
#include <stdint.h>

#include "../serialdevice.h"
#include "../simdevice.h"

/* Shift lights: the first LED at 75 % of max rpm, all of them at 95 %, flashing from 98 %. */
#define MOZA_WHEEL_RPM_START      0.75
#define MOZA_WHEEL_RPM_FULL       0.95
#define MOZA_WHEEL_RPM_FLASH      0.98
#define MOZA_WHEEL_FLASH_MS       125
/* Slip ratio past which a wheel counts as locking (ABS) or spinning (TC). */
#define MOZA_WHEEL_INDICATOR_SLIP 0.1

/*
 * `model` is the name the wheel reports (e.g. "CS V2.1"); NULL or "" reads it
 * from the wheel. `abs_button` / `tc_button` are button LED numbers from 1,
 * 0 for none; with neither set the button backlights are left alone.
 * `fuel_gauge` shows the fuel level on the strip while the shift lights are dark.
 */
int moza_wheel_init(SerialDevice* serialdevice, const char* portdev, const char* model, int abs_button, int tc_button,
                    bool fuel_gauge);
int moza_wheel_update(SerialDevice* serialdevice, SimData* simdata);
int moza_wheel_update_at(SerialDevice* serialdevice, SimData* simdata, uint64_t now_ms);
int moza_wheel_free(SerialDevice* serialdevice);

/* Lit RPM LEDs as a mask over `led_count` LEDs. */
uint32_t moza_wheel_rpm_mask(int led_count, uint32_t rpm, uint32_t maxrpm, uint64_t now_ms);

/* Lit LEDs of the fuel gauge: 0 from the shift-light range up, and when the sim gives no fuel capacity. */
uint32_t moza_wheel_fuel_mask(int led_count, const SimData* simdata);

#endif
