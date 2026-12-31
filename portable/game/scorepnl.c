/* Score panel backing and border. */
#include "game.h"

void score_panel_draw(struct score_position panel)
{
    gfx_copy_rect_flip_h(0, 0x168, 40, 29, 80, 0x168);
    gfx_copy_rect_flip_v(80, 0x168, 40, 29, 160, 0x168);
    gfx_wipe_rect(160, 0x168, 40, 29, panel.x, panel.y);
}
