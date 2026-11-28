#include "moza_response_parser.h"

size_t moza_parse_frames(const uint8_t* buf, size_t len, MozaFrame* out, size_t max)
{
    size_t consumed;
    return moza_parse_frames_consumed(buf, len, out, max, &consumed);
}

size_t moza_parse_frames_consumed(const uint8_t* buf, size_t len, MozaFrame* out, size_t max, size_t* consumed)
{
    size_t found = 0;
    size_t i = 0;
    size_t done = 0;

    while (i + 1 < len && found < max)
    {
        if (buf[i] != MOZA_MESSAGE_START)
        {
            i++;
            continue;
        }

        uint8_t n = buf[i + 1];
        if (n > MOZA_MAX_PAYLOAD)
        {
            i++;
            continue;
        }

        /* group, device, payload and checksum, with 0x7E doubled on the wire */
        uint8_t body[MOZA_MAX_PAYLOAD + 3];
        size_t want = (size_t)n + 3;
        size_t got = 0;
        size_t j = i + 2;
        while (j < len && got < want)
        {
            uint8_t b = buf[j];
            if (b == MOZA_MESSAGE_START)
            {
                if (j + 1 >= len || buf[j + 1] != MOZA_MESSAGE_START)
                {
                    break;
                }
                j++;
            }
            body[got++] = b;
            j++;
        }
        if (got < want)
        {
            /* truncated, or a lone 0x7E (the next frame) inside it: resync there */
            i += 1;
            continue;
        }

        uint8_t frame[MOZA_MAX_FRAME];
        frame[0] = MOZA_MESSAGE_START;
        frame[1] = n;
        for (size_t k = 0; k < want - 1; k++)
        {
            frame[2 + k] = body[k];
        }
        if (moza_wire_checksum(frame, 2 + want - 1) != body[want - 1])
        {
            i += 1;
            continue;
        }

        out[found].group = body[0];
        out[found].device = body[1];
        out[found].length = n;
        for (size_t k = 0; k < n; k++)
        {
            out[found].payload[k] = body[2 + k];
        }
        found++;
        i = j;
        done = j;
    }

    if (found == 0 && len > MOZA_MAX_WIRE_FRAME)
    {
        /* nothing whole in here: keep only what could still be the start of one frame */
        done = len - MOZA_MAX_WIRE_FRAME;
    }
    *consumed = done;
    return found;
}
