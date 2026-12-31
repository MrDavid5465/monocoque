#include <math.h>
#include <time.h>

#include <string.h>

#include "moza_s12.h"
#include "moza_serial.h"
#include "../serialadapter.h"
#include "../moza/protocol/moza_protocol.h"
#include "../moza/protocol/moza_pedal_haptics_protocol.h"
#include "../../slog/slog.h"

#define MOZA_PROBE_TIMEOUT 300

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

static int write_frame(SerialDevice* serialdevice, const uint8_t* frame, int length)
{
    return moza_serial_write_frame(serialdevice, frame, length);
}

int moza_s12_slot_for_effect(int effecttype)
{
    switch (effecttype)
    {
        case EFFECT_ABSBRAKES:  return MOZA_SLOT_ABS;
        case EFFECT_TYRELOCK:   return MOZA_SLOT_LOCKUP;
        case EFFECT_TYRESLIP:   return MOZA_SLOT_WHEEL_SLIP;
        case EFFECT_ENGINERPM:  return MOZA_SLOT_ENGINE_VIBRATION;
        case EFFECT_GEARSHIFT:  return MOZA_SLOT_GEAR_SHIFT;
        case EFFECT_SUSPENSION: return MOZA_SLOT_BRAKE_THRESHOLD;
        case EFFECT_BITEPOINT:  return MOZA_SLOT_CLUTCH_BITE_POINT;
        default:                return -1;
    }
}

static double clamp01(double v)
{
    if (isnan(v) || v < 0)
    {
        return 0;
    }
    return v > 1 ? 1 : v;
}

/* Strength 0..1 from the config's amplitude (percent), raised toward amplitudeMax by AMPLIFY. */
static double strength_for(const HapticEffect* h, double play)
{
    double amp = h->baseamplitude;
    if (h->modulationType == HAPTIC_EFFECT_MODULATION_AMPLIFY && h->amplitudeMax > h->baseamplitude)
    {
        amp += (h->amplitudeMax - h->baseamplitude) * clamp01(play);
    }
    return clamp01(amp / 100.0);
}

static double frequency_for(const HapticEffect* h, double play)
{
    double hz = h->basefrequency > 0 ? h->basefrequency : MOZA_S12_DEFAULT_HZ;
    if (h->modulationType == HAPTIC_EFFECT_MODULATION_FREQUENCY && h->frequencyMax > h->basefrequency)
    {
        hz += (h->frequencyMax - h->basefrequency) * clamp01(play);
    }
    return hz;
}

/* Engine: rpm across frequency..frequencyMax when set, else across the unit's 10..100 Hz. */
static double engine_frequency(const HapticEffect* h, const SimData* simdata)
{
    double f = clamp01((double)simdata->rpms / (double)simdata->maxrpm);
    double lo = MOZA_PEDAL_HAPTICS_MIN_HZ;
    double hi = MOZA_PEDAL_HAPTICS_MAX_HZ;
    if (h->frequencyMax > h->basefrequency && h->basefrequency > 0)
    {
        lo = h->basefrequency;
        hi = h->frequencyMax;
    }
    return lo + (hi - lo) * f;
}

int moza_s12_update_at(SerialDevice* serialdevice, HapticEffect* effect, SimData* simdata, uint64_t now)
{
    MozaS12State* s = &serialdevice->u.mozas12;
    uint8_t frame[MOZA_PEDAL_HAPTICS_MAX_FRAME];
    int len;

    if (effect->effecttype == EFFECT_GEARSHIFT)
    {
        /* A firmware-timed burst: one enable frame carrying the pulse, no disable. */
        bool shifted = s->gear_seen && simdata->gear != s->last_gear && simdata->gear > MONOCOQUE_GEAR_NEUTRAL;
        s->last_gear = simdata->gear;
        s->gear_seen = true;
        if (!shifted)
        {
            return 0;
        }
        int ms = (int)lround(effect->duration * 1000);
        len = moza_pedal_haptics_build_set_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, s->pedal, s->slot, true,
                                                 ms > 0 ? ms : 125, frequency_for(effect, 1), strength_for(effect, 1), frame);
        return write_frame(serialdevice, frame, len);
    }

    double gain = 0;
    double hz = 0;
    if (effect->effecttype == EFFECT_ENGINERPM)
    {
        if (simdata->rpms > 0 && simdata->maxrpm > 0)
        {
            gain = strength_for(effect, 0);
            hz = engine_frequency(effect, simdata);
        }
    }
    else if (effect->effecttype == EFFECT_BITEPOINT)
    {
        gain = strength_for(effect, 0) * bite_point_update(&s->bite_point, now);
        hz = frequency_for(effect, 0);
    }
    else
    {
        double play = slipeffect(simdata, effect);
        if (play > 0)
        {
            gain = strength_for(effect, play);
            hz = frequency_for(effect, play);
        }
    }

    uint16_t freq = moza_pedal_haptics_encode_frequency(hz);
    MozaPedalHapticsDue due = moza_pedal_haptics_classify(&s->slot_state, now, gain, freq);
    if (due == MOZA_PEDAL_HAPTICS_DUE_NONE)
    {
        return 0;
    }

    if (due == MOZA_PEDAL_HAPTICS_DUE_DISABLE)
    {
        len = moza_pedal_haptics_build_disable_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, s->pedal, s->slot, frame);
    }
    else
    {
        len = moza_pedal_haptics_build_set_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, s->pedal, s->slot, true,
                                                 MOZA_PEDAL_HAPTICS_STREAM_DURATION_MS, freq, gain, frame);
    }
    int result = write_frame(serialdevice, frame, len);
    if (result == 0)
    {
        moza_pedal_haptics_mark_sent(&s->slot_state, due, now, gain, freq);
    }
    return result;
}

int moza_s12_update(SerialDevice* serialdevice, HapticEffect* effect, SimData* simdata)
{
    return moza_s12_update_at(serialdevice, effect, simdata, now_ms());
}

/* Query our slot; any well-formed answer proves the unit speaks the vibration protocol. */
static bool unit_answers(SerialDevice* serialdevice)
{
    MozaS12State* s = &serialdevice->u.mozas12;
    uint8_t frame[MOZA_PEDAL_HAPTICS_MAX_FRAME];
    int len = moza_pedal_haptics_build_query_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, s->pedal, s->slot, frame);

    MozaFrame f;
    if (moza_serial_query(serialdevice, frame, len, MOZA_PEDAL_HAPTICS_GROUP_REPLY, MOZA_PEDAL_HAPTICS_ADDR_USB_REPLY,
                          MOZA_PROBE_TIMEOUT, &f) != 0)
    {
        return false;
    }
    uint8_t body[2 + MOZA_MAX_PAYLOAD];
    body[0] = f.group;
    body[1] = f.device;
    memcpy(&body[2], f.payload, f.length);
    uint8_t pedal, slot;
    bool enabled;
    uint16_t remaining, frequency, strength;
    return moza_pedal_haptics_parse_query_response(body, 2 + f.length, MOZA_PEDAL_HAPTICS_USB_DIRECT,
                                                   &pedal, &slot, &enabled, &remaining, &frequency, &strength);
}

int moza_s12_init(SerialDevice* serialdevice, const char* portdev, int pedal, HapticEffect* effect)
{
    MozaS12State* s = &serialdevice->u.mozas12;
    /* First, so that freeing after a failed init has no input to close. */
    bite_point_init(&s->bite_point, &effect->bitepoint);
    int slot = moza_s12_slot_for_effect(effect->effecttype);
    if (slot < 0)
    {
        sloge("Moza S12: effect %i has no pedal vibration slot", effect->effecttype);
        return -1;
    }
    if (pedal < MOZA_PEDAL_THROTTLE || pedal > MOZA_PEDAL_CLUTCH)
    {
        sloge("Moza S12: pedal %i is not throttle (1), brake (2) or clutch (3)", pedal);
        return -1;
    }
    s->pedal = (uint8_t)pedal;
    s->slot = (uint8_t)slot;
    s->gear_seen = false;

    serialdevice->baudrate = MOZA_BAUD_RATE;
    int id = monocoque_serial_open(serialdevice, portdev);
    if (id < 0)
    {
        return id;
    }
    serialdevice->id = id;

    if (!unit_answers(serialdevice))
    {
        slogw("Moza S12 on %s did not answer a vibration query; is it the S12's own port?", portdev);
    }
    slogi("Moza S12: effect %i on pedal %i, slot %i", effect->effecttype, pedal, slot);
    return 0;
}

int moza_s12_free(SerialDevice* serialdevice)
{
    MozaS12State* s = &serialdevice->u.mozas12;
    bite_point_free(&s->bite_point);
    if (!s->slot_state.sent_on)
    {
        return 0;
    }
    /* Stopping one slot does not stop the others: each entry disables its own. */
    uint8_t frame[MOZA_PEDAL_HAPTICS_MAX_FRAME];
    int len = moza_pedal_haptics_build_disable_frame(MOZA_PEDAL_HAPTICS_USB_DIRECT, s->pedal, s->slot, frame);
    s->slot_state.sent_on = false;
    return write_frame(serialdevice, frame, len);
}
