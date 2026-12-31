#ifndef EMPIRES_BOARD_STATE_H
#define EMPIRES_BOARD_STATE_H

#include "game_structs.h"

/* Original board payload. Scripts can also address it by byte offset. */
struct board_layout {
    uint8_t terrain_and_facing;
    uint8_t start_x;
    uint8_t start_y;
    uint8_t puzzle_marker[3];
    uint8_t artifact_boards[6];
    uint8_t artifact_x_half[6];
    uint8_t artifact_y[6];
    int8_t west[10];
    int8_t east[10];
    int8_t north[10];
    int8_t south[10];
    struct record3e8 rooms[10];
};

_Static_assert(offsetof(struct board_layout, rooms) == 64, "DAT board header");
_Static_assert(sizeof(struct board_layout) == 10064, "DAT board payload");

/* The first byte holds the count. The following records share this buffer
 * with their scripts, which use offsets measured from the count byte. */
union actor_payload {
    uint8_t bytes[3000];
    struct {
        uint8_t count;
        struct gb3af_entry entries[93];
    } table;
};

_Static_assert(offsetof(union actor_payload, table.entries) == 1, "DAT actor table");

struct board_state {
    struct board_layout layout;
    union actor_payload actors;
    dos_char actor_sprite_bounds[672];
    dos_int room_index;
    dos_int recorded_room;
    dos_int terrain_index;
    dos_char *room;
    dos_char *room_objects;
    dos_char *animated_tiles;
    dos_char *tile_frames;
    dos_uchar *animated_icons;
    dos_uchar hit_rectangles[162];
    dos_int exit_count;
    dos_int trial_room;
    dos_int place_puzzle_marker;
    dos_int exit_x[5];
    dos_int exit_y[5];
    dos_char platform_horizontal[482];
    dos_char platform_vertical[482];
    dos_char icon_sheet_09[162];
    dos_char climb_tiles[4][226];
    dos_char *terrain_tiles[40];
    dos_char *menu_sheets[3];
    dos_char energy_pickup[162];
    dos_char artifact_pickup[162];
    dos_char solid_tiles[6][187];
    dos_char icon_sheet_2e[187];
    uint8_t exit_markers[5 * 0x319];
    dos_char unit_frames[7][98];
    dos_char terrain_backdrop[2770];
    dos_uchar *scene_units;
    dos_uchar *moving_units;
    dos_uchar cooled_cursor[674];
    dos_char icon_sheet_12[66];
    dos_char *player_sprites;
    dos_char *terrain_sprite_data;
    dos_char lever_set[130];
    dos_char lever_reset[130];
    dos_char switch_reset[142];
    dos_char switch_set[142];
    dos_char trigger[162];
    dos_char moving_unit[482];
    dos_uchar tile_widths[84];
    dos_uchar tile_heights[84];
    dos_char *actor_bitmaps[84];
    dos_char *chapter_sheets[9];
    dos_char *map_sheets[2];
    dos_int loaded_sheets;
    dos_int chapter_switch;
    dos_int chapter_actor;
    uint8_t tile_tick[2];
    dos_char object_markers[8 * (0x82 + 0x62 + 0x92)];
};

#endif
