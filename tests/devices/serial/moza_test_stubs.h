#ifndef _MOZA_TEST_STUBS_H
#define _MOZA_TEST_STUBS_H

/* Serial port and slip-effect stand-ins for the Moza driver tests: every write
 * is recorded, reads return `reply`, slipeffect returns `slip`. */

#include <stdint.h>
#include <string.h>

#include "../../../src/monocoque/devices/serialadapter.h"
#include "../../../src/monocoque/devices/hapticeffect.h"
#include "../../../src/monocoque/devices/moza/protocol/moza_response_parser.h"

#define MAX_WRITES 64
static uint8_t writes[MAX_WRITES][160];
static size_t write_size[MAX_WRITES];
static int nwrites;
static int write_result;
static const uint8_t* reply;
static size_t reply_size;
static double slip;
static int slip_calls_abs, slip_calls_slip;

int monocoque_serial_open(SerialDevice* dev, const char* port)
{
    (void)dev;
    assert_string_equal(port, "test-port");
    return 3;
}

int monocoque_serial_write(uint8_t id, void* data, size_t size, int timeout)
{
    assert_int_equal(id, 3);
    assert_true(timeout > 0);
    if (nwrites < MAX_WRITES)
    {
        memcpy(writes[nwrites], data, size);
        write_size[nwrites] = size;
    }
    nwrites++;
    return write_result < 0 ? write_result : (int)size;
}

/* `reply` is delivered in chunks, as a port does, then reads return nothing. */
static size_t reply_pos;
static int flushes;
int monocoque_serial_read_block(uint8_t id, void* data, size_t size, int timeout)
{
    (void)id; (void)timeout;
    size_t left = reply != NULL && reply_pos < reply_size ? reply_size - reply_pos : 0;
    size_t n = left < size ? left : size;
    if (n > 0)
    {
        memcpy(data, reply + reply_pos, n);
        reply_pos += n;
    }
    return (int)n;
}

int monocoque_serial_flush_input(uint8_t id)
{
    (void)id;
    flushes++;
    return 0;
}

double slipeffect(SimData* simdata, HapticEffect* h)
{
    (void)simdata;
    if (h->effecttype == EFFECT_ABSBRAKES) slip_calls_abs++;
    if (h->effecttype == EFFECT_TYRESLIP) slip_calls_slip++;
    return slip;
}

static void reset_stubs(void)
{
    nwrites = 0;
    write_result = 0;
    reply = NULL;
    reply_size = 0;
    reply_pos = 0;
    flushes = 0;
    slip = 0;
    slip_calls_abs = slip_calls_slip = 0;
}

/* Parse recorded write i back into a frame. */
static inline MozaFrame written(int i)
{
    MozaFrame f;
    memset(&f, 0, sizeof(f));
    assert_true(i < nwrites);
    assert_int_equal(moza_parse_frames(writes[i], write_size[i], &f, 1), 1);
    return f;
}

#endif
