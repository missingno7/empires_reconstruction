#ifndef EMPIRES_GAME_SAVES_H
#define EMPIRES_GAME_SAVES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct game_session;

enum {
    GAME_SAVE_ACTIVE = 61,
    GAME_SAVE_TRANSFER = 62,
    GAME_SAVE_BYTES = 270,
};

struct game_save_record {
    uint8_t bytes[GAME_SAVE_BYTES];
    bool present;
    bool written;
};

/* Select byte storage and supply any existing payloads before boot. An
 * absent payload leaves the original DAT record as the default. */
void game_saves_use_memory(struct game_session *game);
bool game_saves_import(struct game_session *game, unsigned record,
                       const void *bytes, size_t size);

/* Copy a payload written by the game. False means no write for this record
 * or an invalid request. Read only when the game is stopped or parked. */
bool game_saves_export(const struct game_session *game, unsigned record,
                       void *bytes, size_t size);

#endif
