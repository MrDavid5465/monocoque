#include "pedal_haptics_effect_scheduler.h"
#include "../../protocol/moza_pedal_haptics_protocol.h"

MozaPedalHapticsDue moza_pedal_haptics_classify(const MozaPedalHapticsSlotState* state, uint64_t now_ms,
                                                double gain01, uint16_t frequency)
{
    bool silent = gain01 <= MOZA_PEDAL_HAPTICS_MIN_GAIN;

    if (!state->sent_on)
    {
        return silent ? MOZA_PEDAL_HAPTICS_DUE_NONE : MOZA_PEDAL_HAPTICS_DUE_ENABLE;
    }
    if (silent)
    {
        return MOZA_PEDAL_HAPTICS_DUE_DISABLE;
    }

    uint64_t since = now_ms - state->sent_ms;
    if (since >= MOZA_PEDAL_HAPTICS_STREAM_DURATION_MS / 2)
    {
        return MOZA_PEDAL_HAPTICS_DUE_EXPIRING;
    }
    if (since >= MOZA_PEDAL_HAPTICS_REFRESH_INTERVAL_MS)
    {
        return MOZA_PEDAL_HAPTICS_DUE_UPDATE;
    }
    if (since >= MOZA_PEDAL_HAPTICS_UPDATE_INTERVAL_MS
        && (moza_pedal_haptics_encode_strength(gain01) != state->sent_strength
            || frequency != state->sent_frequency))
    {
        return MOZA_PEDAL_HAPTICS_DUE_UPDATE;
    }
    return MOZA_PEDAL_HAPTICS_DUE_NONE;
}

void moza_pedal_haptics_mark_sent(MozaPedalHapticsSlotState* state, MozaPedalHapticsDue due, uint64_t now_ms,
                                  double gain01, uint16_t frequency)
{
    if (due == MOZA_PEDAL_HAPTICS_DUE_NONE)
    {
        return;
    }
    state->sent_ms = now_ms;
    if (due == MOZA_PEDAL_HAPTICS_DUE_DISABLE)
    {
        state->sent_on = false;
        state->sent_strength = 0;
        state->sent_frequency = 0;
        return;
    }
    state->sent_on = true;
    state->sent_strength = moza_pedal_haptics_encode_strength(gain01);
    state->sent_frequency = frequency;
}
