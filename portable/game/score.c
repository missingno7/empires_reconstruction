/* score.c -- portable port of src/SCORE.C: score panel.
 * One translation unit; the sections below were the separate member
 * sources of grouped module C_9962_99E2 and keep their original ids.
 */
#include "game.h"

/* ---- F_9962 (original code at 0x9962) ---- */
void f9962(struct score_position panel)
{
    gfx_copy_rect_split_flip_v(4, 360, 32, 28, 80, 360);
    gfx_wipe_rect(80, 362, 30, 29, panel.x + 6, panel.y);
}

/* ---- F_99A2 (original code at 0x99A2) ---- */
void f99a2(struct score_position panel)
{
    gfx_copy_rect_split(4, 360, 32, 28, 80, 360);
    gfx_wipe_rect(80, 362, 30, 29, panel.x + 5, panel.y);
}

/* ---- F_99E2 (original code at 0x99E2) ---- */
struct score_position score_position_get(dos_int i)
{
    const uint8_t *record = a1271 + 4 * i;
    return (struct score_position){(dos_int)dos_rd16(record), (dos_int)dos_rd16(record + 2)};
}
