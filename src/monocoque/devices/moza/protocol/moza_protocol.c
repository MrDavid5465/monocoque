#include "moza_protocol.h"

uint8_t moza_wire_checksum(const uint8_t* frame, size_t length)
{
    unsigned int sum = MOZA_MAGIC_VALUE;
    for (size_t i = 0; i < length; i++)
    {
        sum += frame[i];
        if (i >= 2 && frame[i] == MOZA_MESSAGE_START)
        {
            sum += MOZA_MESSAGE_START;
        }
    }
    return (uint8_t)(sum & 0xFF);
}

int moza_build_frame(uint8_t group, uint8_t device, const uint8_t* payload, size_t payload_len, uint8_t* out)
{
    if (payload_len > MOZA_MAX_PAYLOAD)
    {
        return -1;
    }

    out[0] = MOZA_MESSAGE_START;
    out[1] = (uint8_t)payload_len;
    out[2] = group;
    out[3] = device;
    for (size_t i = 0; i < payload_len; i++)
    {
        out[4 + i] = payload[i];
    }
    size_t length = 4 + payload_len;
    out[length] = moza_wire_checksum(out, length);
    return (int)(length + 1);
}

size_t moza_stuffed_frame_size(const uint8_t* frame, size_t length)
{
    size_t size = length;
    for (size_t i = 2; i < length; i++)
    {
        if (frame[i] == MOZA_MESSAGE_START)
        {
            size++;
        }
    }
    return size;
}

int moza_stuff_frame(const uint8_t* frame, size_t length, uint8_t* dest, size_t dest_size)
{
    if (moza_stuffed_frame_size(frame, length) > dest_size)
    {
        return -1;
    }

    size_t o = 0;
    for (size_t i = 0; i < length; i++)
    {
        dest[o++] = frame[i];
        if (i >= 2 && frame[i] == MOZA_MESSAGE_START)
        {
            dest[o++] = MOZA_MESSAGE_START;
        }
    }
    return (int)o;
}

uint8_t moza_reply_group(uint8_t group)
{
    return group | 0x80;
}

uint8_t moza_swap_nibbles(uint8_t b)
{
    return (uint8_t)((b << 4) | (b >> 4));
}
