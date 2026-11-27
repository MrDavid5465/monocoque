#ifndef _MOZA_PEDAL_HAPTICS_PROTOCOL_H
#define _MOZA_PEDAL_HAPTICS_PROTOCOL_H

/*
 * Frame builders and value encoders for the MOZA S12 pedal vibration module
 * (group 0x4D): three motor ports, nine concurrent effect slots per port.
 *
 * Port of AZOM Protocol/MozaPedalHapticsProtocol.cs.
 * Reference: AZOM docs/protocol/devices/pedal-haptics.md.
 *
 *   7e 0b 4d 12       01 01 PD SL EN DH DL FH FL SH SL CK   USB CDC
 *   7e 0c 4d 1f 1e    01 01 PD SL EN DH DL FH FL SH SL CK   extended (routed)
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* USB: VID 0x346E, PID 0x002F, CDC at 115200 8N1. */
#define MOZA_PEDAL_HAPTICS_PID           0x002F

typedef enum
{
    MOZA_PEDAL_THROTTLE                  = 0x01,
    MOZA_PEDAL_BRAKE                     = 0x02,
    MOZA_PEDAL_CLUTCH                    = 0x03,
}
MozaPedalHapticsPedal;

/*
 * Effect slot within a pedal. All nine run concurrently; the firmware
 * synthesizes nothing from the name, so a slot is one independent oscillator.
 * Engine (4) and Road texture (8) ignore duration as a timeout and stop after
 * ~1 s without an update; the others stop once their duration elapses.
 */
typedef enum
{
    MOZA_SLOT_TRACTION_CONTROL           = 0x00,
    MOZA_SLOT_ABS                        = 0x01,
    MOZA_SLOT_LOCKUP                     = 0x02,
    MOZA_SLOT_BRAKE_THRESHOLD            = 0x03,
    MOZA_SLOT_ENGINE_VIBRATION           = 0x04,
    MOZA_SLOT_CLUTCH_BITE_POINT          = 0x05,
    MOZA_SLOT_GEAR_SHIFT                 = 0x06,
    MOZA_SLOT_WHEEL_SLIP                 = 0x07,
    MOZA_SLOT_ROAD_TEXTURE               = 0x08,
}
MozaPedalHapticsEffectSlot;

typedef enum
{
    /* Unit plugged straight into the PC on its own CDC port. */
    MOZA_PEDAL_HAPTICS_USB_DIRECT        = 0,
    /* Unit reached through another device's pipe (extended id 0x1E). */
    MOZA_PEDAL_HAPTICS_EXTENDED          = 1,
}
MozaPedalHapticsAddressing;

#define MOZA_PEDAL_HAPTICS_GROUP           0x4D
#define MOZA_PEDAL_HAPTICS_GROUP_REPLY     0xCD
#define MOZA_PEDAL_HAPTICS_ADDR_USB        0x12
#define MOZA_PEDAL_HAPTICS_ADDR_USB_REPLY  0x21
#define MOZA_PEDAL_HAPTICS_ADDR_EXT        0x1F
#define MOZA_PEDAL_HAPTICS_ADDR_EXT_REPLY  0xF1
#define MOZA_PEDAL_HAPTICS_EXTENDED_ID     0x1E
#define MOZA_PEDAL_HAPTICS_LEN_USB         0x0B
#define MOZA_PEDAL_HAPTICS_LEN_EXT         0x0C
#define MOZA_PEDAL_HAPTICS_FRAME_USB       16
#define MOZA_PEDAL_HAPTICS_FRAME_EXT       17
/* Largest frame either envelope builds, before stuffing. */
#define MOZA_PEDAL_HAPTICS_MAX_FRAME       MOZA_PEDAL_HAPTICS_FRAME_EXT

#define MOZA_PEDAL_HAPTICS_CMD_VIBRATION   0x01
#define MOZA_PEDAL_HAPTICS_SUBCMD_SET      0x01
#define MOZA_PEDAL_HAPTICS_SUBCMD_QUERY    0x02
#define MOZA_PEDAL_HAPTICS_PAYLOAD_BYTES   11

#define MOZA_PEDAL_HAPTICS_PEDAL_COUNT     3
#define MOZA_PEDAL_HAPTICS_SLOTS_PER_PEDAL 9

#define MOZA_PEDAL_HAPTICS_MIN_HZ          10
#define MOZA_PEDAL_HAPTICS_MAX_HZ          100
#define MOZA_PEDAL_HAPTICS_MIN_MS          1
#define MOZA_PEDAL_HAPTICS_MAX_MS          60000
#define MOZA_PEDAL_HAPTICS_MAX_STRENGTH    0xFFFF
#define MOZA_PEDAL_HAPTICS_MAX_ROAD_POS    100

/*
 * Streaming cadence. An effect is held on by re-sending inside its duration:
 * streamed frames carry 500 ms, a changed slot goes out at most every 20 ms,
 * an unchanged live slot is refreshed every 100 ms.
 */
#define MOZA_PEDAL_HAPTICS_STREAM_DURATION_MS 500
#define MOZA_PEDAL_HAPTICS_UPDATE_INTERVAL_MS 20
#define MOZA_PEDAL_HAPTICS_REFRESH_INTERVAL_MS 100
/* A dedicated lane must not go silent: query presence this often. */
#define MOZA_PEDAL_HAPTICS_KEEPALIVE_MS    5000

/* True for slots that stop themselves once their duration elapses. */
bool moza_pedal_haptics_is_timed_slot(uint8_t slot);

uint16_t moza_pedal_haptics_clamp_duration(int ms);
uint16_t moza_pedal_haptics_encode_frequency(double hz);
uint16_t moza_pedal_haptics_clamp_road_position(int position);
/* Strength as a fraction 0..1 of full scale 65535. */
uint16_t moza_pedal_haptics_encode_strength(double level01);

/*
 * Each builder writes an unstuffed frame into `out` (at least
 * MOZA_PEDAL_HAPTICS_MAX_FRAME bytes) and returns its length.
 * Stuff it with moza_stuff_frame before writing it to the port.
 */

/* Set frame; enable false emits the stop shape with every parameter zeroed. */
int moza_pedal_haptics_build_set_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal, uint8_t slot,
                                       bool enable, int duration_ms, double frequency_hz, double strength01,
                                       uint8_t* out);

int moza_pedal_haptics_build_disable_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal, uint8_t slot, uint8_t* out);

/* Query must be padded to the full payload; a truncated query is ignored. */
int moza_pedal_haptics_build_query_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal, uint8_t slot, uint8_t* out);

/*
 * Road texture (slot 8): the frequency field carries a suspension position
 * 0..100. The firmware renders texture from movement, so a constant position
 * settles to near silence. Streamed with the stream duration, as AZOM does.
 */
int moza_pedal_haptics_build_road_texture_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal,
                                                bool enable, int position, double strength01, uint8_t* out);

/*
 * Parse a query reply body, i.e. the frame without start, length and
 * checksum: [group][address]([extended id]) then the payload.
 */
bool moza_pedal_haptics_parse_query_response(const uint8_t* body, size_t length, MozaPedalHapticsAddressing addressing,
                                             uint8_t* pedal, uint8_t* slot, bool* enabled,
                                             uint16_t* remaining_ms, uint16_t* frequency, uint16_t* strength);

#endif
