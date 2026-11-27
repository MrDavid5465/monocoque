#include <math.h>

#include "moza_protocol.h"
#include "moza_pedal_haptics_protocol.h"

bool moza_pedal_haptics_is_timed_slot(uint8_t slot)
{
    return slot != MOZA_SLOT_ENGINE_VIBRATION && slot != MOZA_SLOT_ROAD_TEXTURE;
}

static uint8_t clamp_pedal(uint8_t pedal)
{
    if (pedal < MOZA_PEDAL_THROTTLE)
    {
        return MOZA_PEDAL_THROTTLE;
    }
    if (pedal > MOZA_PEDAL_CLUTCH)
    {
        return MOZA_PEDAL_CLUTCH;
    }
    return pedal;
}

static uint8_t clamp_slot(uint8_t slot)
{
    return slot > MOZA_SLOT_ROAD_TEXTURE ? MOZA_SLOT_ROAD_TEXTURE : slot;
}

uint16_t moza_pedal_haptics_clamp_duration(int ms)
{
    if (ms <= 0)
    {
        return 0;
    }
    if (ms < MOZA_PEDAL_HAPTICS_MIN_MS)
    {
        return MOZA_PEDAL_HAPTICS_MIN_MS;
    }
    if (ms > MOZA_PEDAL_HAPTICS_MAX_MS)
    {
        return MOZA_PEDAL_HAPTICS_MAX_MS;
    }
    return (uint16_t)ms;
}

uint16_t moza_pedal_haptics_encode_frequency(double hz)
{
    if (isnan(hz) || hz <= 0)
    {
        return 0;
    }
    double raw = rint(hz);
    if (raw < MOZA_PEDAL_HAPTICS_MIN_HZ)
    {
        return MOZA_PEDAL_HAPTICS_MIN_HZ;
    }
    if (raw > MOZA_PEDAL_HAPTICS_MAX_HZ)
    {
        return MOZA_PEDAL_HAPTICS_MAX_HZ;
    }
    return (uint16_t)raw;
}

uint16_t moza_pedal_haptics_clamp_road_position(int position)
{
    if (position <= 0)
    {
        return 0;
    }
    if (position >= MOZA_PEDAL_HAPTICS_MAX_ROAD_POS)
    {
        return MOZA_PEDAL_HAPTICS_MAX_ROAD_POS;
    }
    return (uint16_t)position;
}

uint16_t moza_pedal_haptics_encode_strength(double level01)
{
    if (isnan(level01) || level01 <= 0)
    {
        return 0;
    }
    if (level01 >= 1.0)
    {
        return MOZA_PEDAL_HAPTICS_MAX_STRENGTH;
    }
    double raw = rint(level01 * MOZA_PEDAL_HAPTICS_MAX_STRENGTH);
    if (raw <= 0)
    {
        return 0;
    }
    if (raw >= MOZA_PEDAL_HAPTICS_MAX_STRENGTH)
    {
        return MOZA_PEDAL_HAPTICS_MAX_STRENGTH;
    }
    return (uint16_t)raw;
}

static void write_u16(uint8_t* frame, int offset, uint16_t value)
{
    frame[offset] = (uint8_t)(value >> 8);
    frame[offset + 1] = (uint8_t)(value & 0xFF);
}

static int build_payload_frame(MozaPedalHapticsAddressing addressing, uint8_t subcmd, uint8_t pedal, uint8_t slot,
                               uint8_t enable, uint16_t duration, uint16_t frequency, uint16_t strength, uint8_t* out)
{
    bool ext = addressing == MOZA_PEDAL_HAPTICS_EXTENDED;
    int len = ext ? MOZA_PEDAL_HAPTICS_FRAME_EXT : MOZA_PEDAL_HAPTICS_FRAME_USB;

    out[0] = MOZA_MESSAGE_START;
    out[1] = ext ? MOZA_PEDAL_HAPTICS_LEN_EXT : MOZA_PEDAL_HAPTICS_LEN_USB;
    out[2] = MOZA_PEDAL_HAPTICS_GROUP;
    out[3] = ext ? MOZA_PEDAL_HAPTICS_ADDR_EXT : MOZA_PEDAL_HAPTICS_ADDR_USB;
    int p = 4;
    if (ext)
    {
        out[p++] = MOZA_PEDAL_HAPTICS_EXTENDED_ID;
    }
    out[p + 0] = MOZA_PEDAL_HAPTICS_CMD_VIBRATION;
    out[p + 1] = subcmd;
    out[p + 2] = clamp_pedal(pedal);
    out[p + 3] = clamp_slot(slot);
    out[p + 4] = enable;
    write_u16(out, p + 5, duration);
    write_u16(out, p + 7, frequency);
    write_u16(out, p + 9, strength);
    out[len - 1] = moza_wire_checksum(out, len - 1);
    return len;
}

int moza_pedal_haptics_build_set_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal, uint8_t slot,
                                       bool enable, int duration_ms, double frequency_hz, double strength01,
                                       uint8_t* out)
{
    return build_payload_frame(addressing, MOZA_PEDAL_HAPTICS_SUBCMD_SET, pedal, slot,
                               enable ? 1 : 0,
                               enable ? moza_pedal_haptics_clamp_duration(duration_ms) : 0,
                               enable ? moza_pedal_haptics_encode_frequency(frequency_hz) : 0,
                               enable ? moza_pedal_haptics_encode_strength(strength01) : 0,
                               out);
}

int moza_pedal_haptics_build_disable_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal, uint8_t slot, uint8_t* out)
{
    return build_payload_frame(addressing, MOZA_PEDAL_HAPTICS_SUBCMD_SET, pedal, slot, 0, 0, 0, 0, out);
}

int moza_pedal_haptics_build_query_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal, uint8_t slot, uint8_t* out)
{
    return build_payload_frame(addressing, MOZA_PEDAL_HAPTICS_SUBCMD_QUERY, pedal, slot, 0, 0, 0, 0, out);
}

int moza_pedal_haptics_build_road_texture_frame(MozaPedalHapticsAddressing addressing, uint8_t pedal,
                                                bool enable, int position, double strength01, uint8_t* out)
{
    if (!enable)
    {
        return moza_pedal_haptics_build_disable_frame(addressing, pedal, MOZA_SLOT_ROAD_TEXTURE, out);
    }
    return build_payload_frame(addressing, MOZA_PEDAL_HAPTICS_SUBCMD_SET, pedal, MOZA_SLOT_ROAD_TEXTURE, 1,
                               MOZA_PEDAL_HAPTICS_STREAM_DURATION_MS,
                               moza_pedal_haptics_clamp_road_position(position),
                               moza_pedal_haptics_encode_strength(strength01),
                               out);
}

bool moza_pedal_haptics_parse_query_response(const uint8_t* body, size_t length, MozaPedalHapticsAddressing addressing,
                                             uint8_t* pedal, uint8_t* slot, bool* enabled,
                                             uint16_t* remaining_ms, uint16_t* frequency, uint16_t* strength)
{
    if (body == NULL || length < 3 || body[0] != MOZA_PEDAL_HAPTICS_GROUP_REPLY)
    {
        return false;
    }

    size_t p = 2;
    if (addressing == MOZA_PEDAL_HAPTICS_EXTENDED)
    {
        if (length < 4 || body[1] != MOZA_PEDAL_HAPTICS_ADDR_EXT_REPLY || body[2] != MOZA_PEDAL_HAPTICS_EXTENDED_ID)
        {
            return false;
        }
        p = 3;
    }
    else if (body[1] != MOZA_PEDAL_HAPTICS_ADDR_USB_REPLY)
    {
        return false;
    }

    if (length < p + MOZA_PEDAL_HAPTICS_PAYLOAD_BYTES)
    {
        return false;
    }
    if (body[p] != MOZA_PEDAL_HAPTICS_CMD_VIBRATION || body[p + 1] != MOZA_PEDAL_HAPTICS_SUBCMD_QUERY)
    {
        return false;
    }

    *pedal = body[p + 2];
    *slot = body[p + 3];
    *enabled = body[p + 4] != 0;
    *remaining_ms = (uint16_t)((body[p + 5] << 8) | body[p + 6]);
    *frequency = (uint16_t)((body[p + 7] << 8) | body[p + 8]);
    *strength = (uint16_t)((body[p + 9] << 8) | body[p + 10]);
    return true;
}
