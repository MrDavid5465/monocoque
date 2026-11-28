#ifndef _MOZA_SERIAL_H
#define _MOZA_SERIAL_H

/*
 * Serial helpers shared by the drivers built on the Moza module: stuff and write one frame, and ask a question.
 * Moza devices stream unsolicited frames (the firmware debug log on group 0x0E, ~5 per second from base and wheel),
 * so a reply is never simply the next thing in the input buffer.
 */

#include <stdint.h>

#include "../serialdevice.h"
#include "../simdevice.h"
#include "../moza/protocol/moza_response_parser.h"

/* Write one unstuffed frame; 0 or a negative error. */
int moza_serial_write_frame(SerialDevice* serialdevice, const uint8_t* frame, int length);

/*
 * Drop the queued input, send `frame`, then read until a frame from group `reply_group` / device `reply_device`
 * arrives or `timeout_ms` passes. 0 with the reply in `reply`, -1 when none came.
 */
int moza_serial_query(SerialDevice* serialdevice, const uint8_t* frame, int length,
                      uint8_t reply_group, uint8_t reply_device, int timeout_ms, MozaFrame* reply);

#endif
