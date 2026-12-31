#ifndef EMPIRES_GAME_WAIT_H
#define EMPIRES_GAME_WAIT_H

#include <stdint.h>

enum game_wait_reason {
    GAME_WAIT_DEADLINE,
    GAME_WAIT_ACTION,
    GAME_WAIT_CUE,
    GAME_WAIT_CONTENT,
    GAME_CONTENT_READY,
    GAME_WAIT_POLL,
    GAME_WAIT_ACTION_OR_DEADLINE
};

struct game_wait_request {
    enum game_wait_reason reason;
    uint32_t tick;
    uint32_t target; /* Deadline tick, cue number, archive record, or zero for an action. */
    uint32_t size;   /* Decoded bytes in a content-ready event. */
};

/* Standalone host bridge. The callback can service the request synchronously
 * by advancing time, delivering input or making the content available. Call
 * on the game thread. The default services still check readiness afterward. */
typedef void (*game_wait_handler)(void *context, const struct game_wait_request *request);
void game_host_set_wait_handler(game_wait_handler handler, void *context);
void game_host_wait(enum game_wait_reason reason, uint32_t target);
void game_host_content_ready(uint16_t record, uint16_t size);

void game_host_wait_deadline(uint32_t deadline);

#endif
