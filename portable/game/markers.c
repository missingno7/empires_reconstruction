/* markers.c -- portable port of src/MARKERS.C.
 * One translation unit; the sections below were the separate member
 * sources of grouped module C_984C_9871 and keep their original ids.
 */
#include "game.h"

/* ---- F_984C (original code at 0x984C) ---- */
void score_panel_clear(void)
{
    gfx_color_select(15);
    gfx_clear_rect(0, 0x168, 150, 50);
    gfx_color_select(0);
}

/* ---- F_9871 (original code at 0x9871) ---- */
void roundend_draw_marker(struct score_position panel)
{
    gfx_wipe_rect(0, 0x168, 40, 29, panel.x, panel.y);
}
