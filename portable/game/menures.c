/* menures.c -- portable port of src/MENURES.C. */
#include "game.h"
#include "trace.h"

dos_int menu_resources_load(void)
{
    struct board_state *board = &game_active_session()->board;
    struct archive_state *archive = &game_active_session()->archive;
    dos_int i, j;

    EMPIRES_TRACE("menu_resources_load g720=%d", board->loaded_sheets);
    if (board->loaded_sheets == 1) return 0;   /* PORT: original had a bare `return;` on a
                                 * K&R implicit-int function; no caller was
                                 * found to depend on the return value. */
    else if (board->loaded_sheets == 2) level_free_descriptor_table();
    resource_load_record_alloc(20, (uint8_t **)&board->menu_sheets[0]);
    for (j = i = 0; i < 23; i++) board->actor_bitmaps[j++] = board->menu_sheets[0] + ((dos_int *)board->menu_sheets[0])[i] + 2;
    resource_load_record_alloc(21, (uint8_t **)&board->menu_sheets[1]);
    for (i = 0; i < 20; i++) board->actor_bitmaps[j++] = board->menu_sheets[1] + ((dos_int *)board->menu_sheets[1])[i] + 2;
    resource_load_record_alloc(22, (uint8_t **)&board->menu_sheets[2]);
    for (i = 0; i < 41; i++) board->actor_bitmaps[j++] = board->menu_sheets[2] + ((dos_int *)board->menu_sheets[2])[i] + 2;
    resource_load_record_alloc(19, (uint8_t **)&board->tile_frames);
    resource_load_record(23);
    memmove(board->tile_widths, archive->decoded, 84);
    resource_load_record(24);
    memmove(board->tile_heights, archive->decoded, 84);
    resource_load_record(25);
    memmove(board->actor_sprite_bounds, archive->decoded, 672);
    board->loaded_sheets = 1;
    EMPIRES_TRACE("menu_resources_load done: [0]=%p [43]=%p [63]=%p [83]=%p", (void *)board->actor_bitmaps[0], (void *)board->actor_bitmaps[43], (void *)board->actor_bitmaps[63], (void *)board->actor_bitmaps[83]);
    return 0;
}
