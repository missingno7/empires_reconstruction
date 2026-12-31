#include "game_session.h"
#include "game_wait.h"
#include "timer.h"

void game_host_set_wait_handler(game_wait_handler handler, void *context)
{
    game_active_session()->clock.wait_handler = handler;
    game_active_session()->clock.wait_context = context;
}

static void publish_request(enum game_wait_reason reason, uint32_t target, uint32_t size)
{
    struct clock_state *clock = &game_active_session()->clock;
    if (clock->wait_handler) {
        const struct game_wait_request request = {reason, clock->ticks, target, size};
        clock->wait_handler(clock->wait_context, &request);
    }
}

void game_host_wait(enum game_wait_reason reason, uint32_t target)
{
    publish_request(reason, target, 0);
}

void game_host_content_ready(uint16_t record, uint16_t size)
{
    publish_request(GAME_CONTENT_READY, record, size);
}

void game_host_wait_deadline(uint32_t deadline)
{
    game_host_wait(GAME_WAIT_DEADLINE, deadline);
    while (game_active_session()->clock.ticks < deadline) {
#ifdef EMPIRES_CLASSIC_PROOF
        if (timer_service_is_manual())
            timer_service_tick();
        else
            timer_platform_wait_tick();
#else
        timer_service_tick();
#endif
    }
}

void timer_irq_install(void)
{
#ifdef EMPIRES_CLASSIC_PROOF
    if (!timer_service_is_manual())
        timer_platform_start();
#endif
}

void timer_irq_restore(void)
{
#ifdef EMPIRES_CLASSIC_PROOF
    if (!timer_service_is_manual())
        timer_platform_stop();
#endif
}
