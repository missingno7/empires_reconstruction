/* timer.c -- historical 236.7 Hz tick service (src/TIMER.C), platform-agnostic
 * half.  See docs/portable/architecture.md "Timing model" and timer.h.
 *
 * timer_service_tick() is the body of the historical INT 8 handler
 * (src/TIMER.C F_6BCF) minus the DOS/PIC plumbing it was wrapped in
 * (PUSHF/STI, the 13:1 chain to the saved BIOS vector, OUT 0x20,0x20 EOI):
 * those are DOS interrupt mechanics, not game state, and are dropped per
 * timer.h's "Dropped" note.
 *
 * Manual mode ("no platform thread; time advances only when someone waits
 * or steps"): timer_platform_wait_tick() returns immediately in manual mode
 * (see clock.c / test stand-ins), so a wait loop that only blocked on it
 * would spin forever without timer_ticks ever advancing.  timer_wait_ticks()
 * and timer_deadline_wait() therefore call timer_service_tick() themselves,
 * once per loop iteration, whenever manual mode is set -- that is what
 * actually advances the clock during a manual-mode wait.
 */
#include "game_session.h"
#include "timer.h"
#include "game_wait.h"

#include <stdbool.h>
#include <stdlib.h>

/* Sound engine hooks (src/TIMER.C F_6BCF).  The real driver lives in
 * portable/audio (not written yet as of Phase 7); portable/audio/sound_stub.c
 * defines these four so timer.c links today -- see that file's header
 * comment for the removal plan. */
extern void sound_tick_entry(void);

void timer_set_tick_observer(timer_tick_observer_fn fn) { game_active_session()->clock.on_tick = fn; }
void timer_set_frame_observer(timer_frame_observer_fn fn) { game_active_session()->clock.on_frame = fn; }

void timer_service_tick(void)
{
    struct sound_state *sound = &game_active_session()->sound;
    struct clock_state *clock = &game_active_session()->clock;
    ++clock->ticks;
    if (clock->service_sound < 0)
        clock->service_sound = getenv("EMPIRES_NOSOUND") == NULL;   /* bring-up switch */
    if (clock->service_sound && !sound->suspended_requests && (sound->effects_enabled || sound->music_enabled))
        sound_tick_entry();
    if (clock->on_tick)
        clock->on_tick();
}

dos_ulong timer_poll(void)
{
    if (game_active_session()->clock.manual && !game_active_session()->hosted)
        timer_service_tick();
    return game_active_session()->clock.ticks;
}

dos_ulong timer_poll_until(dos_ulong target)
{
    struct game_session *game = game_active_session();
    if (game->hosted) {
        if (game->clock.ticks < target)
            game_host_wait(GAME_WAIT_POLL, target);
        return game->clock.ticks;
    }
    return timer_poll();
}

/* F_6C26: t = n + timer_ticks.  n is a signed 16-bit int (dos_int); the
 * historical codegen sign-extends it with `cwd` before the 32-bit add
 * (tc20-codegen rule 5), so the cast chain below goes dos_int -> dos_long
 * (sign-extend) -> dos_ulong (reinterpret as the unsigned operand of the
 * add).  The loop compares timer_ticks < t UNSIGNED, literally, including
 * across 0xFFFFFFFF wraparound -- see timer_deadline_reached() below for the
 * same literal-unsigned-compare rule applied to the deadline helpers. */
void timer_wait_ticks(dos_int n)
{
    game_host_wait_deadline((dos_ulong)(dos_long)n + game_active_session()->clock.ticks);
}

/* F_6C57: gc0d0 = n + timer_ticks, same sign-extension as timer_wait_ticks. */
void timer_deadline_arm(dos_int n)
{
    game_active_session()->clock.deadline = (dos_ulong)(dos_long)n + game_active_session()->clock.ticks;
}

/* F_6C6F: spin until the armed deadline passes (same manual-mode rule as
 * timer_wait_ticks -- see file header comment). */
void timer_frame_boundary(dos_ulong next_ticks)
{
    struct clock_state *clock = &game_active_session()->clock;
    game_scene_commit(next_ticks);
    if (clock->on_frame)
        clock->on_frame(clock->ticks, next_ticks);
}

void timer_deadline_wait(void)
{
    /* Frame boundary for the presenter (frame interpolation): everything
     * the game wanted on screen for this deadline window has been drawn. */
    timer_frame_boundary(game_active_session()->clock.deadline);
    game_host_wait_deadline(game_active_session()->clock.deadline);
}

/* F_6C87: `if (timer_ticks < gc0d0) return 0; return 1;` -- both sides
 * compared UNSIGNED (ja/jb/jae on the raw 32-bit halves per tc20-codegen
 * rule 5).  Preserved literally: a deadline that has wrapped past
 * 0xFFFFFFFF while timer_ticks has not yet wrapped reads as "already
 * reached" even though real elapsed time has not caught up -- this is the
 * historical quirk, not a bug to fix here. */
dos_int timer_deadline_reached(void)
{
    struct game_session *game = game_active_session();
    /* Manual (deterministic replay) mode: a polled deadline costs one tick,
     * so poll loops such as intro_wait_key elapse in virtual time. */
    if (game->hosted) {
        if (game->clock.ticks < game->clock.deadline && !game->keyboard.fifo_count)
            game_host_wait(GAME_WAIT_ACTION_OR_DEADLINE, game->clock.deadline);
    } else if (game->clock.manual) {
        timer_service_tick();
    }
    if (game->clock.ticks < game->clock.deadline)
        return 0;
    return 1;
}

void timer_service_set_manual(bool manual)
{
    game_active_session()->clock.manual = manual;
}

bool timer_service_is_manual(void)
{
    return game_active_session()->clock.manual;
}
