#ifndef EMPIRES_CLOCK_STATE_H
#define EMPIRES_CLOCK_STATE_H

#include "game_wait.h"
#include "timer.h"

struct clock_state {
    volatile dos_ulong ticks;
    dos_ulong deadline;
    bool manual;
    int service_sound;
    timer_tick_observer_fn on_tick;
    timer_frame_observer_fn on_frame;
    game_wait_handler wait_handler;
    void *wait_context;
};

#endif
