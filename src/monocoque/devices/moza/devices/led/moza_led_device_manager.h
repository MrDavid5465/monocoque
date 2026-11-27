#ifndef _MOZA_LED_DEVICE_MANAGER_H
#define _MOZA_LED_DEVICE_MANAGER_H

/*
 * Wheel LED frames on group 0x3F, device 0x17: live colour chunks (cmd 0x19)
 * and the active+window bitmask (cmd 0x1A) for the RPM strip and button LEDs.
 *
 * Port of the frame-building parts of AZOM Devices/Led/MozaLedDeviceManager.cs.
 * Reference: AZOM docs/protocol/leds/color-commands.md and
 * wheel-groups-0x3F-0x40.md.
 */

#include <stddef.h>
#include <stdint.h>

#include "../../protocol/moza_protocol.h"

typedef enum
{
    MOZA_LED_GROUP_SHIFT                 = 0,
    MOZA_LED_GROUP_BUTTON                = 1,
    MOZA_LED_GROUP_SINGLE                = 2,
    MOZA_LED_GROUP_ROTARY                = 3,
    MOZA_LED_GROUP_AMBIENT               = 4,
}
MozaLedGroup;

#define MOZA_LED_CMD_LIVE_COLORS         0x19
#define MOZA_LED_CMD_LIVE_BITMASK        0x1A
#define MOZA_LED_CMD_STATIC_COLOR        0x1F
/* A colour chunk carries at most five (index, R, G, B) entries. */
#define MOZA_LED_CHUNK_ENTRIES           5

typedef struct
{
    uint8_t index;
    uint8_t r;
    uint8_t g;
    uint8_t b;
}
MozaLedColor;

/*
 * Colour chunk: 7E [2+4n] 3F 17 19 [group] n x (idx R G B) [chk].
 * Carries only real entries (1..5): zero padding reads as "LED 0 black" and
 * 0xFF filler corrupts the button matrix on stricter firmware.
 * Returns the unstuffed frame length, or -1 for an empty or oversized chunk.
 */
int moza_led_build_color_chunk(MozaLedGroup group, const MozaLedColor* colors, size_t count, uint8_t* out);

/*
 * Bitmask: 7E 0A 3F 17 1A [group] [active u32 LE] [window u32 LE] [chk].
 * The 8-byte form is the one PitHouse sends to every wheel; the 2-byte form
 * leaves the first LED of a CS V2.1 stuck lit.
 */
int moza_led_build_bitmask(MozaLedGroup group, uint32_t active_mask, uint32_t window_mask, uint8_t* out);

/* The 8-byte active+window payload (BuildWindowedBitmaskBytes). */
void moza_led_windowed_bitmask_bytes(uint32_t active_mask, uint32_t window_mask, uint8_t out[8]);

/* Bus heartbeat 7E 00 00 [device] [chk] and keepalive 7E 01 43 [device] 00 [chk]. */
int moza_build_heartbeat_frame(uint8_t device, uint8_t* out);
int moza_build_keepalive_frame(uint8_t device, uint8_t* out);

#endif
