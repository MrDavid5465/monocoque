#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/input.h>

#include "bite_point.h"
#include "../../slog/slog.h"

void bite_point_init(BitePoint* b, const BitePointSettings* settings)
{
    memset(b, 0, sizeof(*b));
    b->settings = *settings;
    b->fd = -1;
}

void bite_point_free(BitePoint* b)
{
    if (b->fd >= 0)
    {
        close(b->fd);
    }
    b->fd = -1;
}

double bite_point_travel(const BitePointSettings* s, int raw)
{
    if (s->pressed == s->released)
    {
        return 0;
    }
    /* Works for axes that count down when pressed too. */
    double travel = (double)(raw - s->released) / (double)(s->pressed - s->released);
    return fmin(fmax(travel, 0), 1);
}

double bite_point_strength(BitePoint* b, double position, uint64_t now)
{
    double point = b->settings.point / 100.0;
    double half = fmax(b->settings.width, 1) / 200.0;
    double from = position - point;
    double last = b->last_position - point;
    bool seen = b->position_seen;
    b->last_position = position;
    b->position_seen = true;

    if (fabs(from) <= half)
    {
        b->pulse_until_ms = 0;
        /* Half strength at the edges, so the zone can be felt to begin. */
        return 1 - 0.5 * fabs(from) / half;
    }
    /* From one side of the zone to the other between two reads. */
    if (seen && fabs(last) > half && (last < 0) != (from < 0))
    {
        b->pulse_until_ms = now + BITE_POINT_PULSE_MS;
    }
    return now < b->pulse_until_ms ? 1 : 0;
}

/* The state is asked for instead of reading events: that also works while
 * another program has the device grabbed. */
static bool read_axis(BitePoint* b, uint64_t now, int* raw)
{
    if (b->fd < 0)
    {
        if (now < b->retry_ms)
        {
            return false;
        }
        b->fd = open(b->settings.input, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (b->fd < 0)
        {
            if (b->retry_ms == 0)
            {
                slogw("Bite point: can't open pedal %s: %s", b->settings.input, strerror(errno));
            }
            b->retry_ms = now + BITE_POINT_RETRY_MS;
            return false;
        }
    }
    struct input_absinfo info;
    if (ioctl(b->fd, EVIOCGABS(b->settings.axis), &info) < 0)
    {
        slogw("Bite point: can't read axis %i of %s: %s", b->settings.axis, b->settings.input, strerror(errno));
        bite_point_free(b);
        b->retry_ms = now + BITE_POINT_RETRY_MS;
        return false;
    }
    *raw = info.value;
    return true;
}

double bite_point_update(BitePoint* b, uint64_t now)
{
    int raw;
    if (!read_axis(b, now, &raw))
    {
        b->position_seen = false;
        return 0;
    }
    return bite_point_strength(b, bite_point_travel(&b->settings, raw), now);
}
