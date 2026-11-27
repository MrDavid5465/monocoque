#include "moza_led_device_manager.h"

int moza_led_build_color_chunk(MozaLedGroup group, const MozaLedColor* colors, size_t count, uint8_t* out)
{
    if (count == 0 || count > MOZA_LED_CHUNK_ENTRIES)
    {
        return -1;
    }

    uint8_t payload[2 + 4 * MOZA_LED_CHUNK_ENTRIES];
    payload[0] = MOZA_LED_CMD_LIVE_COLORS;
    payload[1] = (uint8_t)group;
    for (size_t i = 0; i < count; i++)
    {
        payload[2 + i * 4 + 0] = colors[i].index;
        payload[2 + i * 4 + 1] = colors[i].r;
        payload[2 + i * 4 + 2] = colors[i].g;
        payload[2 + i * 4 + 3] = colors[i].b;
    }
    return moza_build_frame(MOZA_GROUP_WHEEL_WRITE, MOZA_DEVICE_WHEEL, payload, 2 + 4 * count, out);
}

void moza_led_windowed_bitmask_bytes(uint32_t active_mask, uint32_t window_mask, uint8_t out[8])
{
    for (int i = 0; i < 4; i++)
    {
        out[i] = (uint8_t)((active_mask >> (8 * i)) & 0xFF);
        out[4 + i] = (uint8_t)((window_mask >> (8 * i)) & 0xFF);
    }
}

int moza_led_build_bitmask(MozaLedGroup group, uint32_t active_mask, uint32_t window_mask, uint8_t* out)
{
    uint8_t payload[10];
    payload[0] = MOZA_LED_CMD_LIVE_BITMASK;
    payload[1] = (uint8_t)group;
    moza_led_windowed_bitmask_bytes(active_mask, window_mask, &payload[2]);
    return moza_build_frame(MOZA_GROUP_WHEEL_WRITE, MOZA_DEVICE_WHEEL, payload, sizeof(payload), out);
}

int moza_build_heartbeat_frame(uint8_t device, uint8_t* out)
{
    return moza_build_frame(MOZA_GROUP_HEARTBEAT, device, NULL, 0, out);
}

int moza_build_keepalive_frame(uint8_t device, uint8_t* out)
{
    uint8_t payload[1] = { 0x00 };
    return moza_build_frame(MOZA_GROUP_TELEMETRY, device, payload, 1, out);
}
