#include "game_session.h"

static struct game_session standalone = {
    .slots = {.selected = -1, .name_entry = "________"},
    .player = {.x = 16, .y = 104, .move_step = 4},
    .hud = {.scroll_value = 4, .energy = 4},
    .board = {.recorded_room = -1, .terrain_index = -1},
    .surface = {.row_bytes = GFX_ROW_BYTES, .display = 5, .clip_top = 16,
                .clip_bottom = 159, .clip_left_pair = 4, .clip_right_pair = 155,
                .cga_colors = {0, 0, 170, 85, 170, 170, 0, 255, 0, 85, 170, 85, 170, 170, 255, 255}},
    .sound = {.effects_enabled = 1, .music_enabled = 1, .backend = -1, .voice_index = -1,
              .cue_index = -1, .track_record = -1, .backend_port = 904},
    .clock = {.service_sound = -1},
};

static _Thread_local struct game_session *bound;

void game_session_init(struct game_session *game)
{
    *game = (struct game_session){
        .slots = {.selected = -1, .name_entry = "________"},
        .player = {.x = 16, .y = 104, .move_step = 4},
        .hud = {.scroll_value = 4, .energy = 4},
        .board = {.recorded_room = -1, .terrain_index = -1},
        .surface = {.row_bytes = GFX_ROW_BYTES, .display = 5, .clip_top = 16,
                    .clip_bottom = 159, .clip_left_pair = 4, .clip_right_pair = 155,
                    .cga_colors = {0, 0, 170, 85, 170, 170, 0, 255, 0, 85, 170, 85, 170, 170, 255, 255}},
        .sound = {.effects_enabled = 1, .music_enabled = 1, .backend = -1, .voice_index = -1,
                  .cue_index = -1, .track_record = -1, .backend_port = 904},
        .clock = {.service_sound = -1},
    };
}

struct game_session *game_active_session(void)
{
    return bound ? bound : &standalone;
}

struct game_session *game_bind_session(struct game_session *game)
{
    struct game_session *previous = bound;
    bound = game;
    return previous;
}

bool game_is_standalone(void)
{
    return !bound || bound == &standalone;
}
