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

double bite_point_strength(const BitePointSettings* s, double position)
{
    double half = fmax(s->width, 1) / 200.0;
    return fmax(1 - fabs(position - s->point / 100.0) / half, 0);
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
    return read_axis(b, now, &raw) ? bite_point_strength(&b->settings, bite_point_travel(&b->settings, raw)) : 0;
}
