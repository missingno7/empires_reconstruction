#include "game_session.h"

#include <string.h>

_Static_assert(sizeof ((struct slot_state *)0)->active == GAME_SAVE_BYTES,
               "active slot payload");
_Static_assert(sizeof ((struct slot_state *)0)->transfer == GAME_SAVE_BYTES,
               "transfer slot payload");

static bool save_record_exists(unsigned record)
{
    return record == GAME_SAVE_ACTIVE || record == GAME_SAVE_TRANSFER;
}

bool game_saves_import(struct game_session *game, unsigned record,
                       const void *bytes, size_t size)
{
    if (!save_record_exists(record) || !bytes || size != GAME_SAVE_BYTES)
        return false;
    struct game_save_record *slot = &game->save_records[record - GAME_SAVE_ACTIVE];
    memcpy(slot->bytes, bytes, size);
    slot->present = true;
    slot->written = false;
    return true;
}

bool game_saves_export(const struct game_session *game, unsigned record,
                       void *bytes, size_t size)
{
    if (!save_record_exists(record) || !bytes || size != GAME_SAVE_BYTES)
        return false;
    const struct game_save_record *slot = &game->save_records[record - GAME_SAVE_ACTIVE];
    if (!slot->written)
        return false;
    memcpy(bytes, slot->bytes, size);
    return true;
}

static const uint8_t *load_payload(void *context, dos_uint record, size_t *size)
{
    const struct game_session *game = context;
    if (!save_record_exists(record))
        return NULL;
    const struct game_save_record *slot = &game->save_records[record - GAME_SAVE_ACTIVE];
    if (!slot->present)
        return NULL;
    *size = GAME_SAVE_BYTES;
    return slot->bytes;
}

static int store_payload(void *context, dos_uint record, const uint8_t *bytes, size_t size)
{
    struct game_session *game = context;
    if (!game_saves_import(game, record, bytes, size))
        return -1;
    game->save_records[record - GAME_SAVE_ACTIVE].written = true;
    return 0;
}

void game_saves_use_memory(struct game_session *game)
{
    game->archive.storage = (resource_save_storage){game, load_payload, store_payload};
}
