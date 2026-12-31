#include "dosio.h"
#include "timer.h"
#include <time.h>

dos_ulong dosio_bios_ticks(void)
{
    /* 18.2 Hz "BIOS tick" count since midnight -- the exact PIT-derived
     * ratio (1193182 / 65536 Hz, same divisor family as timer.h's
     * TIMER_TICK_HZ) applied to the host wall clock's seconds-since-
     * midnight.  This is used exactly once historically, to seed the RNG
     * (`srand(biostime(0,0L))`, src/GAME.C) -- an approximation of the
     * real DOS BIOS tick counter is all that call site needs. */
    time_t t = time(NULL);
    struct tm tmv;
    double secs_since_midnight;
    double ticks;

    /* Deterministic replays (manual timer) need a fixed seed. */
    if (timer_service_is_manual())
        return 0x1234u;

#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif

    secs_since_midnight = tmv.tm_hour * 3600.0 + tmv.tm_min * 60.0 + tmv.tm_sec;
    ticks = secs_since_midnight * (1193182.0 / 65536.0);
    return (dos_ulong)ticks;
}
