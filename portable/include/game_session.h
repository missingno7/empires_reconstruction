#ifndef EMPIRES_GAME_SESSION_H
#define EMPIRES_GAME_SESSION_H

#include "game_random.h"
#include "beam_material.h"
#include "game_structs.h"
#include "archive_state.h"
#include "game_text.h"
#include "game_saves.h"
#include "board_state.h"
#include "surface_state.h"
#include "dialog_state.h"
#include "sound_state.h"
#include "clock_state.h"
#include "keyboard_state.h"
#include "opl_state.h"

#include <setjmp.h>

struct campaign_state {
    dos_int node;
    dos_int portrait;
    dos_int portraits_used;
    dos_int used_portraits[4];
    jmp_buf *abort_target;
};

struct slot_state {
    struct c470_record active[10];
    struct c470_record transfer[10];
    dos_int selected;
    dos_int used;
    dos_int selection_error;
    dos_int sign_in_frame;
    dos_char name_entry[9];
    bool editing_name;
};

struct text_state {
    uint8_t *sheets[2];
    uint8_t font_data[2][2500];
    const uint8_t *sheet;
    dos_uint sheet_index;
    dos_uint bitmap_offset;
    dos_uint width_offset;
    dos_uint low_offset;
    dos_uint high_offset;
    dos_int line_height;
    game_text_sink sink;
    void *sink_context;
};

struct player_state {
    dos_int x, y;
    dos_int facing_left;
    dos_int animation_frame;
    dos_int jump_remaining;
    dos_int falling;
    dos_int move_step;
    dos_int last_actor_contact;
    dos_int end_panel_shown;
};

struct hud_state {
    dos_char *icons;
    dos_char *menu_prompt;
    dos_char *message;
    dos_int message_has_response;
    dos_int prompt_kind;
    dos_int prompt_background;
    dos_int overlay_depth;
    dos_int panel_visible;
    dos_int tab;
    dos_int scroll_value;
    dos_int scroll_cooldown;
    dos_char energy;
};

struct raycast_state {
    dos_int active;
    dos_int x[24], y[24];
    dos_int newest, remaining;
    dos_int left, right, top, bottom;
    dos_int direction, delta_index;
    dos_int reflector_x, reflector_y, reflector_frame, reflected;
    dos_char *packed_reflector;
    dos_char *unit_script;
    dos_int unit_triggered;
};

struct intro_state {
    bool active;
    bool skip_requested;
    dos_int skip_at_boot;
    dos_uint *sprite_record;
    dos_char *script;
    dos_char *captions;
    dos_char *sprites[22];
};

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
#include "game_ui.h"
#include "game_scene.h"

struct game_session {
    bool hosted;
    dos_uint host_seed;
    struct run_allocation *allocations;
    struct campaign_state campaign;
    struct slot_state slots;
    struct game_save_record save_records[2];
    struct archive_state archive;
    struct text_state text;
    struct player_state player;
    struct hud_state hud;
    struct board_state board;
    struct surface_state surface;
    struct dialog_state dialog;
    struct menu_state menu;
    struct empires_setting settings[EMPIRES_SETTING_COUNT];
    void (*setting_sink)(void *, struct empires_setting_change);
    void *setting_context;
    struct {
        bool enabled, unlimited_energy, complete_chamber, collect_pieces;
    } debug;
    struct game_ui ui;
    struct game_scene *scene;
    struct art_raster *art;
    uint32_t scene_source;
    struct sound_state sound;
    struct opl_state opl;
    struct clock_state clock;
    struct keyboard_state keyboard;
    struct intro_state intro;
    struct game_random random;
    struct puzzle_state puzzle;
    struct beam_plane beam;
    struct raycast_state raycast;
    struct beam_plane chapter_base_material;
    struct round_trial trial;
};

void game_session_init(struct game_session *game);
struct game_session *game_active_session(void);
struct game_session *game_bind_session(struct game_session *game);
bool game_is_standalone(void);

#endif
