#include <stdio.h>
#include <string.h>
#include <time.h>

#include "moza_wheel.h"
#include "../serialadapter.h"
#include "../hapticeffect.h"
#include "../moza/protocol/moza_protocol.h"
#include "../moza/protocol/moza_response_parser.h"
#include "../moza/devices/led/moza_led_device_manager.h"
#include "../../slog/slog.h"

#define MOZA_TIMEOUT             1000
#define MOZA_PROBE_TIMEOUT       300
/* Colours are volatile on the live path: resend them, with a keepalive, this often. */
#define MOZA_WHEEL_COLORS_MS     1000
/* An unchanged bitmask is re-sent this often. */
#define MOZA_WHEEL_MASK_MS       250

static const MozaLedColor idle_button = { 0, 0xff, 0xff, 0xff };
static const MozaLedColor abs_color = { 0, 0xff, 0x80, 0x00 };
static const MozaLedColor tc_color = { 0, 0x00, 0x60, 0xff };

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

static int write_frame(SerialDevice* serialdevice, const uint8_t* frame, int length)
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

static MozaLedColor rpm_color(int index, int count)
{
    MozaLedColor c = { (uint8_t)index, 0x00, 0xff, 0x00 };
    if (index >= (count * 7) / 10)
    {
        c.r = 0xff; c.g = 0x00;
    }
    else if (index >= (count * 3) / 10)
    {
        c.r = 0xff; c.g = 0xa0;
    }
    return c;
}

/* Send `count` colours in chunks of at most five. */
static int send_colors(SerialDevice* serialdevice, MozaLedGroup group, const MozaLedColor* colors, int count)
{
    uint8_t frame[MOZA_MAX_FRAME];
    for (int i = 0; i < count; i += MOZA_LED_CHUNK_ENTRIES)
    {
        int n = count - i < MOZA_LED_CHUNK_ENTRIES ? count - i : MOZA_LED_CHUNK_ENTRIES;
        int len = moza_led_build_color_chunk(group, &colors[i], n, frame);
        int result = len < 0 ? -1 : write_frame(serialdevice, frame, len);
        if (result < 0)
        {
            return result;
        }
    }
    return 0;
}

static bool buttons_managed(const MozaWheelState* w)
{
    return w->abs_led >= 0 || w->tc_led >= 0;
}

static MozaLedColor button_color(const MozaWheelState* w, int led)
{
    MozaLedColor c = idle_button;
    if (led == w->abs_led && w->abs_shown)
    {
        c = abs_color;
    }
    if (led == w->tc_led && w->tc_shown)
    {
        c = tc_color;
    }
    c.index = (uint8_t)led;
    return c;
}

static int send_all_colors(SerialDevice* serialdevice)
{
    MozaWheelState* w = &serialdevice->u.mozawheel;
    MozaLedColor colors[32];

    int rpm = w->info->rpm_led_count;
    for (int i = 0; i < rpm && i < 32; i++)
    {
        colors[i] = rpm_color(i, rpm);
    }
    int result = send_colors(serialdevice, MOZA_LED_GROUP_SHIFT, colors, rpm);

    if (result == 0 && buttons_managed(w))
    {
        int buttons = w->info->button_led_count;
        for (int i = 0; i < buttons && i < 32; i++)
        {
            colors[i] = button_color(w, moza_wheel_button_led_index(w->info, i));
        }
        result = send_colors(serialdevice, MOZA_LED_GROUP_BUTTON, colors, buttons);
    }

    if (result == 0)
    {
        uint8_t frame[MOZA_MAX_FRAME];
        int len = moza_build_keepalive_frame(MOZA_DEVICE_WHEEL, frame);
        result = write_frame(serialdevice, frame, len);
    }
    return result;
}

uint32_t moza_wheel_rpm_mask(int led_count, uint32_t rpm, uint32_t maxrpm, uint64_t now)
{
    if (led_count <= 0 || maxrpm == 0)
    {
        return 0;
    }
    uint32_t all = led_count >= 32 ? 0xFFFFFFFFu : (1u << led_count) - 1;
    double f = (double)rpm / (double)maxrpm;
    if (f >= MOZA_WHEEL_RPM_FLASH)
    {
        return (now / MOZA_WHEEL_FLASH_MS) % 2 == 0 ? all : 0;
    }
    if (f < MOZA_WHEEL_RPM_START)
    {
        return 0;
    }
    int lit = 1 + (int)((f - MOZA_WHEEL_RPM_START) / (MOZA_WHEEL_RPM_FULL - MOZA_WHEEL_RPM_START) * (led_count - 1));
    if (lit > led_count)
    {
        lit = led_count;
    }
    return lit >= 32 ? 0xFFFFFFFFu : (1u << lit) - 1;
}

static bool slipping(SimData* simdata, VibrationEffectType type)
{
    HapticEffect h = { 0 };
    h.effecttype = type;
    h.tyre = ALLFOUR;
    h.threshold = MOZA_WHEEL_INDICATOR_SLIP;
    return slipeffect(simdata, &h) > 0;
}

static uint32_t button_active_mask(const MozaWheelState* w, uint64_t now)
{
    uint32_t mask = 0;
    for (int i = 0; i < w->info->button_led_count; i++)
    {
        mask |= 1u << moza_wheel_button_led_index(w->info, i);
    }
    /* A flashing indicator is dark in its off phase: active bit clear, window bit set. */
    bool off_phase = (now / MOZA_WHEEL_FLASH_MS) % 2 == 1;
    if (off_phase && w->abs_shown && w->abs_led >= 0)
    {
        mask &= ~(1u << w->abs_led);
    }
    if (off_phase && w->tc_shown && w->tc_led >= 0)
    {
        mask &= ~(1u << w->tc_led);
    }
    return mask;
}

int moza_wheel_update_at(SerialDevice* serialdevice, SimData* simdata, uint64_t now)
{
    MozaWheelState* w = &serialdevice->u.mozawheel;
    uint8_t frame[MOZA_MAX_FRAME];
    int result = 0;

    if (buttons_managed(w))
    {
        bool abs_on = w->abs_led >= 0 && simdata->brake > 0.05 && slipping(simdata, EFFECT_ABSBRAKES);
        bool tc_on = w->tc_led >= 0 && simdata->gas > 0.05 && slipping(simdata, EFFECT_TYRESLIP);
        if (abs_on != w->abs_shown || tc_on != w->tc_shown)
        {
            w->abs_shown = abs_on;
            w->tc_shown = tc_on;
            w->colors_ms = 0;
        }
    }

    if (w->colors_ms == 0 || now - w->colors_ms >= MOZA_WHEEL_COLORS_MS)
    {
        result = send_all_colors(serialdevice);
        if (result < 0)
        {
            return result;
        }
        w->colors_ms = now;
    }

    uint32_t rpm_mask = moza_wheel_rpm_mask(w->info->rpm_led_count, simdata->rpms, simdata->maxrpm, now);
    if (rpm_mask != w->rpm_mask || w->rpm_mask_ms == 0 || now - w->rpm_mask_ms >= MOZA_WHEEL_MASK_MS)
    {
        slogt("moza wheel rpm mask %04x from rpm %i maxrpm %i", rpm_mask, simdata->rpms, simdata->maxrpm);
        int len = moza_led_build_bitmask(MOZA_LED_GROUP_SHIFT, rpm_mask, moza_wheel_rpm_window_mask(w->info), frame);
        result = write_frame(serialdevice, frame, len);
        if (result < 0)
        {
            return result;
        }
        w->rpm_mask = rpm_mask;
        w->rpm_mask_ms = now;
    }

    if (buttons_managed(w))
    {
        uint32_t button_mask = button_active_mask(w, now);
        if (button_mask != w->button_mask || w->button_mask_ms == 0 || now - w->button_mask_ms >= MOZA_WHEEL_MASK_MS)
        {
            int len = moza_led_build_bitmask(MOZA_LED_GROUP_BUTTON, button_mask, moza_wheel_button_window_mask(w->info), frame);
            result = write_frame(serialdevice, frame, len);
            if (result < 0)
            {
                return result;
            }
            w->button_mask = button_mask;
            w->button_mask_ms = now;
        }
    }

    return 0;
}

int moza_wheel_update(SerialDevice* serialdevice, SimData* simdata)
{
    return moza_wheel_update_at(serialdevice, simdata, now_ms());
}

/* Ask the wheel for its model name (group 0x07 cmd 01); 0 when it answered. */
static int read_model_name(SerialDevice* serialdevice, char* name, size_t size)
{
    uint8_t cmd[] = { 0x01 };
    uint8_t frame[MOZA_MAX_FRAME];
    int len = moza_build_frame(0x07, MOZA_DEVICE_WHEEL, cmd, sizeof(cmd), frame);
    if (write_frame(serialdevice, frame, len) < 0)
    {
        return -1;
    }

    uint8_t buf[512];
    int got = monocoque_serial_read_block(serialdevice->id, buf, sizeof(buf), MOZA_PROBE_TIMEOUT);
    if (got <= 0)
    {
        return -1;
    }

    MozaFrame frames[16];
    size_t n = moza_parse_frames(buf, (size_t)got, frames, 16);
    for (size_t i = 0; i < n; i++)
    {
        MozaFrame* f = &frames[i];
        if (f->group == moza_reply_group(0x07) && f->device == moza_swap_nibbles(MOZA_DEVICE_WHEEL)
            && f->length > 1 && f->payload[0] == 0x01)
        {
            size_t k = 0;
            for (; k + 1 < f->length && k + 1 < size && f->payload[k + 1] != 0; k++)
            {
                name[k] = (char)f->payload[k + 1];
            }
            name[k] = '\0';
            return 0;
        }
    }
    return -1;
}

static int button_led(const MozaWheelModelInfo* info, int button, const char* what)
{
    if (button <= 0)
    {
        return -1;
    }
    if (button > info->button_led_count)
    {
        slogw("%s button %i is past the %i button LEDs of a %s, not used", what, button, info->button_led_count, info->friendly_name);
        return -1;
    }
    return moza_wheel_button_led_index(info, button - 1);
}

int moza_wheel_init(SerialDevice* serialdevice, const char* portdev, const char* model, int abs_button, int tc_button)
{
    serialdevice->baudrate = MOZA_BAUD_RATE;
    int id = monocoque_serial_open(serialdevice, portdev);
    if (id < 0)
    {
        return id;
    }
    serialdevice->id = id;

    char name[MOZA_MAX_PAYLOAD + 1] = "";
    if (model != NULL && model[0] != '\0')
    {
        snprintf(name, sizeof(name), "%s", model);
    }
    else if (read_model_name(serialdevice, name, sizeof(name)) != 0)
    {
        sloge("Moza wheel on %s did not report its model; set model in the device config (e.g. \"CS V2.1\")", portdev);
        return -1;
    }

    MozaWheelState* w = &serialdevice->u.mozawheel;
    memset(w, 0, sizeof(*w));
    w->info = moza_wheel_model_lookup(name);
    if (w->info == NULL)
    {
        sloge("Moza wheel model \"%s\" is not known; see devices/moza/devices/wheel_model_info.c", name);
        return -1;
    }
    if (w->info->uses_legacy_rpm_telemetry)
    {
        slogw("Moza %s also needs the old-protocol rpm frames, which are not ported yet", w->info->friendly_name);
    }
    w->abs_led = button_led(w->info, abs_button, "ABS");
    w->tc_led = button_led(w->info, tc_button, "TC");

    slogi("Moza wheel %s (\"%s\"): %i rpm LEDs, %i button LEDs, ABS LED %i, TC LED %i",
          w->info->friendly_name, name, w->info->rpm_led_count, w->info->button_led_count, w->abs_led, w->tc_led);

    return send_all_colors(serialdevice);
}

int moza_wheel_free(SerialDevice* serialdevice)
{
    MozaWheelState* w = &serialdevice->u.mozawheel;
    if (w->info == NULL)
    {
        return 0;
    }

    /* All off, as AZOM's ClearLedsOnHardware does. */
    uint8_t frame[MOZA_MAX_FRAME];
    int len = moza_led_build_bitmask(MOZA_LED_GROUP_SHIFT, 0, moza_wheel_rpm_window_mask(w->info), frame);
    int result = write_frame(serialdevice, frame, len);
    if (buttons_managed(w))
    {
        len = moza_led_build_bitmask(MOZA_LED_GROUP_BUTTON, 0, moza_wheel_button_window_mask(w->info), frame);
        result = write_frame(serialdevice, frame, len);
    }
    return result;
}
