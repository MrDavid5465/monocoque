#ifndef _BITE_POINT_H
#define _BITE_POINT_H

/*
 * The clutch bite point: a pedal motor buzzes while the pedal travels through
 * a small zone, strongest at its centre.
 *
 * The position is read from the pedal itself, not from the sim. Sims report it
 * on different scales, some only after an automatic clutch had its say, and
 * games without a clutch not at all.
 */

#include <stdbool.h>
#include <stdint.h>

#include "../../helper/confighelper.h"

/* A pedal pushed straight through the zone still gives a pulse this long. */
#define BITE_POINT_PULSE_MS 60
/* An input that can't be read (unplugged) is opened again this often. */
#define BITE_POINT_RETRY_MS 1000

typedef struct
{
    BitePointSettings settings;
    int fd;                     /* -1 when the input is not open */
    uint64_t retry_ms;
    bool position_seen;
    double last_position;
    uint64_t pulse_until_ms;
}
BitePoint;

void bite_point_init(BitePoint* b, const BitePointSettings* settings);
void bite_point_free(BitePoint* b);

/* Pedal travel of a raw axis value: 0 released, 1 fully pressed. */
double bite_point_travel(const BitePointSettings* settings, int raw);

/* How strongly to play, 0 to 1, with the pedal at `position` (0 to 1). */
double bite_point_strength(BitePoint* b, double position, uint64_t now);

/* Reads the pedal and returns the strength; 0 while it can't be read. */
double bite_point_update(BitePoint* b, uint64_t now);

#endif
