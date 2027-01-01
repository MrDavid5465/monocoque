#ifndef _BITE_POINT_H
#define _BITE_POINT_H

/*
 * The clutch bite point: a pedal motor buzzes while the pedal is in a small
 * zone, building up to the bite point and fading away behind it.
 *
 * The position is read from the pedal itself, not from the sim. Sims report it
 * on different scales, some only after an automatic clutch had its say, and
 * games without a clutch not at all.
 */

#include <stdbool.h>
#include <stdint.h>

#include "../../helper/confighelper.h"

/* An input that can't be read (unplugged) is opened again this often. */
#define BITE_POINT_RETRY_MS 1000

typedef struct
{
    BitePointSettings settings;
    int fd;                     /* -1 when the input is not open */
    uint64_t retry_ms;
}
BitePoint;

void bite_point_init(BitePoint* b, const BitePointSettings* settings);
void bite_point_free(BitePoint* b);

/* Pedal travel of a raw axis value: 0 released, 1 fully pressed. */
double bite_point_travel(const BitePointSettings* settings, int raw);

/* How strongly to play with the pedal at `position` (0 to 1): 1 on the bite point, 0 from the zone's ends on. */
double bite_point_strength(const BitePointSettings* settings, double position);

/* Reads the pedal and returns the strength; 0 while it can't be read. */
double bite_point_update(BitePoint* b, uint64_t now);

#endif
