/*
 * Hardware check for the MozaWheel driver: drives a Moza wheel's shift lights at 60 Hz, as `monocoque play` does in
 * a game, with no sim and no monocoque config. `monocoque test` is no good for this: it updates devices once per
 * step (every 3 s), and the wheel takes its strip back after ~1000 ms without a frame, so its idle effect shows.
 *
 *   mozawheelsweep PORT [SECONDS] [MODEL]
 *
 * Each 10 s cycle: rpm rises 1000 -> 8000 over 8 s (first LED at 6000, all by 7600), holds at 8000 for 2 s
 * (flashing), then starts again. Ends by handing the strip back to the wheel.
 * Build (not part of the CMake build, like the rest of tests/manual), from a configured build dir B:
 *   gcc -o mozawheelsweep tests/manual/mozawheelsweep.c $(pkg-config --cflags lua hidapi-hidraw libpulse) \
 *       -Wl,--start-group B/src/monocoque/devices/libdevices.a B/src/monocoque/helper/libhelper.a \
 *       B/src/monocoque/slog/libslog.a B/src/monocoque/simulatorapi/libsimulatorapi.a -Wl,--end-group \
 *       -lserialport -lhidapi-hidraw -lpulse -lconfig -lxml2 -luv -lxdg-basedir -llua -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../src/monocoque/devices/serial/moza_wheel.h"
#include "../../src/monocoque/slog/slog.h"

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s PORT [SECONDS] [MODEL]\n", argv[0]);
        return 2;
    }
    const char* port = argv[1];
    int seconds = argc > 2 ? atoi(argv[2]) : 20;
    const char* model = argc > 3 ? argv[3] : NULL;

    slog_init("mozawheelsweep", SLOG_FLAGS_ALL, 1);

    SerialDevice dev;
    memset(&dev, 0, sizeof(dev));
    if (moza_wheel_init(&dev, port, model, 0, 0) != 0)
    {
        fprintf(stderr, "wheel init failed\n");
        return 1;
    }

    SimData sim;
    memset(&sim, 0, sizeof(sim));
    sim.maxrpm = 8000;
    sim.simstatus = 2;

    uint64_t start = now_ms();
    uint64_t last_print = 0;
    int errors = 0;
    while (now_ms() - start < (uint64_t)seconds * 1000)
    {
        uint64_t t = (now_ms() - start) % 10000;
        sim.rpms = t < 8000 ? 1000 + (uint32_t)(t * 7000 / 8000) : 8000;
        if (moza_wheel_update(&dev, &sim) < 0)
        {
            errors++;
        }
        if (now_ms() - last_print >= 1000)
        {
            printf("t=%2llus rpm %u\n", (unsigned long long)((now_ms() - start) / 1000), sim.rpms);
            fflush(stdout);
            last_print = now_ms();
        }
        struct timespec tick = { 0, 16 * 1000 * 1000 };
        nanosleep(&tick, NULL);
    }

    moza_wheel_free(&dev);
    printf("done, %d failed updates\n", errors);
    return errors ? 1 : 0;
}
