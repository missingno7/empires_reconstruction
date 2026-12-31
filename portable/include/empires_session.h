#ifndef EMPIRES_SESSION_H
#define EMPIRES_SESSION_H

#include "game_saves.h"
#include "game_text.h"
#include "game_wait.h"

struct empires_session;

enum empires_action_kind {
    EMPIRES_UP, EMPIRES_DOWN, EMPIRES_LEFT, EMPIRES_RIGHT,
    EMPIRES_ACCEPT, EMPIRES_CANCEL, EMPIRES_USE, EMPIRES_BACKSPACE,
    EMPIRES_TEXT, EMPIRES_MENU,
};

struct empires_action {
    enum empires_action_kind kind;
    bool pressed;
    uint8_t value; /* Legacy glyph byte for text, 1..10 for menu keys. */
};

struct empires_session_config {
    const char *asset_directory;
    uint16_t seed;
    const uint8_t *active_save;   /* GAME_SAVE_BYTES bytes, or NULL. */
    const uint8_t *transfer_save; /* GAME_SAVE_BYTES bytes, or NULL. */
};

enum empires_event_kind { EMPIRES_TEXT_RUN, EMPIRES_CUE_REQUEST };

struct empires_event {
    enum empires_event_kind kind;
    uint32_t tick;
    union {
        struct game_text_run text;
        int16_t cue;
    } value;
};

enum empires_session_status { EMPIRES_WAITING, EMPIRES_FINISHED, EMPIRES_ERROR };

struct empires_frame {
    enum empires_session_status status;
    struct game_wait_request wait;
    const uint8_t *indices; /* 320 by 200, row-major. */
    const uint8_t *rgb6;    /* 256 consecutive RGB triplets. */
    uint32_t picture_generation;
    const struct empires_event *events;
    size_t event_count;
    const char *error;
};

struct empires_session *empires_session_create(const struct empires_session_config *config);

/* Advance through the next handoff using the given absolute tick budget.
 * The actions arrive at that tick, in order, even if an earlier handoff
 * leaves them pending. A host serializes advances across its sessions. A frame's
 * views expire on the next advance or on destroy. Returns false for an
 * invalid call or an allocation failure while queueing the actions. */
bool empires_session_advance(struct empires_session *session, uint32_t time,
                            const struct empires_action *actions, size_t count,
                            struct empires_frame *frame);
bool empires_session_save(const struct empires_session *session, unsigned record,
                         void *bytes, size_t size);
void empires_session_destroy(struct empires_session *session);

#endif
