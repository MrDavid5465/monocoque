#ifndef _MOZA_PROTOCOL_H
#define _MOZA_PROTOCOL_H

/*
 * Moza wire format: framing, checksum and 0x7E byte stuffing.
 *
 * Port of AZOM Protocol/MozaProtocol.cs (https://github.com/giantorth/AZOM).
 * Reference: AZOM docs/protocol/wire/frame-format.md and checksum.md.
 *
 *   7E [N] [group] [device] [payload: N bytes] [checksum]
 */

#include <stddef.h>
#include <stdint.h>

#define MOZA_MESSAGE_START     0x7E
#define MOZA_MAGIC_VALUE       0x0D
#define MOZA_BAUD_RATE         115200
#define MOZA_VENDOR_ID         0x346E

/* Device ids on the internal serial bus. */
#define MOZA_DEVICE_MAIN       0x12
#define MOZA_DEVICE_BASE       0x13
#define MOZA_DEVICE_DASH       0x14
#define MOZA_DEVICE_WHEEL15    0x15
#define MOZA_DEVICE_WHEEL      0x17
#define MOZA_DEVICE_PEDALS     0x19

/* Groups this module uses. */
#define MOZA_GROUP_HEARTBEAT   0x00
#define MOZA_GROUP_WHEEL_WRITE 0x3F
#define MOZA_GROUP_WHEEL_READ  0x40
#define MOZA_GROUP_TELEMETRY   0x43

/* Payload length bounds: valid N is 1..64 (0 for a bus heartbeat). */
#define MOZA_MAX_PAYLOAD       64
/* Header (start, N, group, device) + payload + checksum. */
#define MOZA_MAX_FRAME         (4 + MOZA_MAX_PAYLOAD + 1)
/* Worst case after stuffing: every byte from index 2 doubled. */
#define MOZA_MAX_WIRE_FRAME    (2 + (MOZA_MAX_FRAME - 2) * 2)

/*
 * Checksum over the first `length` bytes of an unstuffed frame:
 * (0x0D + sum) % 256, with every 0x7E from index 2 counted twice because
 * stuffing doubles it on the wire (MozaProtocol.CalculateWireChecksum).
 */
uint8_t moza_wire_checksum(const uint8_t* frame, size_t length);

/*
 * Assemble 7E N group device payload checksum into `out` (MOZA_MAX_FRAME
 * bytes). Returns the frame length, or -1 when the payload is too long.
 */
int moza_build_frame(uint8_t group, uint8_t device, const uint8_t* payload, size_t payload_len, uint8_t* out);

/* Size of `frame` once stuffed (MozaProtocol.StuffedFrameSize). */
size_t moza_stuffed_frame_size(const uint8_t* frame, size_t length);

/*
 * Stuff `frame` into `dest`: start and N are copied as is, every 0x7E from
 * index 2 on (checksum included) is doubled (MozaProtocol.StuffFrame).
 * Returns the wire length, or -1 when `dest_size` is too small.
 */
int moza_stuff_frame(const uint8_t* frame, size_t length, uint8_t* dest, size_t dest_size);

/* Reply transforms: group with bit 7 set, device nibbles swapped. */
uint8_t moza_reply_group(uint8_t group);
uint8_t moza_swap_nibbles(uint8_t b);

#endif
