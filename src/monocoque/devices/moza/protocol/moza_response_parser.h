#ifndef _MOZA_RESPONSE_PARSER_H
#define _MOZA_RESPONSE_PARSER_H

/*
 * Split a byte stream from a Moza port into verified frames.
 *
 * Port of the frame-extraction side of AZOM Protocol/MozaResponseParser.cs and
 * its read path. Reference: AZOM docs/protocol/wire/checksum.md (buffer parsing).
 * Replies come back with group | 0x80 and the device id's nibbles swapped.
 */

#include <stddef.h>
#include <stdint.h>

#include "moza_protocol.h"

typedef struct
{
    uint8_t group;
    uint8_t device;
    uint8_t length;
    uint8_t payload[MOZA_MAX_PAYLOAD];
}
MozaFrame;

/*
 * Scan `buf` for frames: resync on 0x7E, undo the doubling of 0x7E in the
 * body and checksum, drop frames with a bad length or checksum. Writes up to
 * `max` frames to `out` and returns how many it found.
 */
size_t moza_parse_frames(const uint8_t* buf, size_t len, MozaFrame* out, size_t max);

#endif
