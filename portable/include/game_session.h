#ifndef EMPIRES_GAME_SESSION_H
#define EMPIRES_GAME_SESSION_H

#include "game_random.h"
#include "beam_material.h"

struct puzzle_tile {
    int8_t kind;
    int8_t rotation;
};

struct puzzle_state {
    struct puzzle_tile grid[4][6];
    struct puzzle_tile held;
    int16_t pieces;
    int8_t row, column;
    int8_t solved;
    uint8_t *tray_art;
    uint8_t *placement_prompt_art;
    int8_t confirm_prompt[2][240];
};

struct round_trial {
    int16_t winning_panel;
    int16_t marker_panel;
    int16_t script_index;
    int16_t attempts;
    bool marker_revealed;
};

struct score_position {
    int16_t x, y;
};

/* State carried through one run. Members migrate here as their callers
 * take the owner explicitly. */
struct game_session {
    struct game_random random;
    struct puzzle_state puzzle;
    struct beam_plane beam;
    struct round_trial trial;
};

#endif
