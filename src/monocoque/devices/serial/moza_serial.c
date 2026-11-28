#include <string.h>
#include <time.h>

#include "moza_serial.h"
#include "../serialadapter.h"
#include "../moza/protocol/moza_protocol.h"
#include "../../slog/slog.h"

#define MOZA_TIMEOUT    1000
/* Each read waits at most this long, so the overall timeout is kept to within one slice. */
#define MOZA_READ_SLICE 50

static long elapsed_ms(const struct timespec* start)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start->tv_sec) * 1000 + (now.tv_nsec - start->tv_nsec) / 1000000;
}

int moza_serial_write_frame(SerialDevice* serialdevice, const uint8_t* frame, int length)
{
    uint8_t wire[MOZA_MAX_WIRE_FRAME];
    int n = moza_stuff_frame(frame, length, wire, sizeof(wire));
    if (n < 0)
    {
        return -1;
    }
    int result = monocoque_serial_write(serialdevice->id, wire, n, MOZA_TIMEOUT);
    return result < 0 ? result : 0;
}

int moza_serial_query(SerialDevice* serialdevice, const uint8_t* frame, int length,
                      uint8_t reply_group, uint8_t reply_device, int timeout_ms, MozaFrame* reply)
{
    monocoque_serial_flush_input(serialdevice->id);
    if (moza_serial_write_frame(serialdevice, frame, length) < 0)
    {
        slogw("Moza query: write failed");
        return -1;
    }

    /* Frames can straddle two reads: unparsed bytes stay in the buffer for the next pass. */
    uint8_t buf[2048];
    size_t have = 0;
    int total = 0;
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    while (elapsed_ms(&start) < timeout_ms)
    {
        if (have > sizeof(buf) - 256)
        {
            /* cannot happen while parsing drops all but one frame's worth; never overrun regardless */
            have = 0;
        }
        int got = monocoque_serial_read_block(serialdevice->id, buf + have, 256, MOZA_READ_SLICE);
        if (got < 0)
        {
            slogw("Moza query: read failed (%i)", got);
            return -1;
        }
        have += (size_t)got;
        total += got;

        /* there can be more frames queued than fit in one pass: keep parsing, dropping what has been checked */
        size_t n;
        do
        {
            MozaFrame frames[32];
            size_t consumed = 0;
            n = moza_parse_frames_consumed(buf, have, frames, 32, &consumed);
            for (size_t i = 0; i < n; i++)
            {
                if (frames[i].group == reply_group && frames[i].device == reply_device)
                {
                    *reply = frames[i];
                    return 0;
                }
            }
            memmove(buf, buf + consumed, have - consumed);
            have -= consumed;
        }
        while (n == 32);
    }

    slogd("Moza query: no %02x/%02x reply in %i ms (%i bytes of other traffic)", reply_group, reply_device, timeout_ms, total);
    return -1;
}
