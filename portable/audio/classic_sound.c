#include "game.h"
#include "empires_session.h"
#include "game_alloc.h"

#include <stdlib.h>

struct export_audio {
    empires_audio_sink sink;
    void *context;
};

static void send_write(void *context, int kind, uint16_t a, uint16_t b, bool effects)
{
    const struct export_audio *output = context;
    const struct empires_event event = {.kind = EMPIRES_AUDIO_WRITE,
        .tick = game_active_session()->clock.ticks, .value.audio = {(enum empires_audio_kind)kind, a, b, effects}};
    output->sink(output->context, &event);
}

uint32_t empires_classic_sound(const char *directory, enum empires_audio_backend backend,
                               bool music, unsigned item, empires_audio_sink sink, void *context)
{
    if (!directory || !sink || (unsigned)backend > EMPIRES_OPL ||
        (!music && item > 27) ||
        (music && item != 49 && item != 53 && item != 67 && item != 69 &&
         (item < 0x1073 || item > 0x1081 || !(item & 1)))) return 0;
    struct game_session *game = calloc(1, sizeof(*game));
    if (!game) return 0;
    struct export_audio output = {sink, context};
    game_session_init(game);
    game_saves_use_memory(game);
    struct game_session *previous = game_bind_session(game);
    resource_set_asset_dir(directory);
    resource_staging_init();
    uint32_t length = 0;
    if (resource_archive_open(0) == 0 && resource_archive_open(1) == 0) {
        game->sound.backend = (dos_int)backend;
        game->sound.write_sink = send_write;
        game->sound.cue_context = &output;
        player_record_load_publish();
        if (music) resource_record_cache_reset((dos_int)item);
        else {
            game->sound.music_enabled = 0;
            game->sound.stream_flags = item == 24 || item == 25;
            sound_cue_request((dos_int)item);
        }
        /* One pass, bounded below the shared WAV limit. */
        while ((music ? game->sound.voice_mode != 0 : sound_cue_pending()) && game->clock.ticks < 13700) {
            ++game->clock.ticks;
            sound_tick_entry();
        }
        sound_stop_reset();
        sound_voices_reset();
        length = game->clock.ticks + 4;
    }
    game_release_allocations();
    resource_staging_shutdown();
    resource_archives_close();
    game_bind_session(previous);
    free(game);
    return length;
}
