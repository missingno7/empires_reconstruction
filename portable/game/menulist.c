/* menulist.c -- portable port of src/MENULIST.C.
 *
 * The historical file locally declares `struct catalog_entry`/`struct S`
 * as its own (incomplete) view of the record gc0fe points at; these are
 * the exact same DS:0FE catalog game_structs.h already curates as
 * `struct gc0fe_catalog`/`struct gc0fe_record` (see that header's own
 * comment on gc0fe and portable/game/menuloop.c's `g0fecat` macro), so per
 * tu-porting-rules.md ("Struct tags come from game_structs.h only; never
 * re-declare a struct") this uses the unified struct menu_record:
 * catalog_entry.a/.b/.c are menu_record.label/label_width/x.
 */
#include "game.h"

void menu_list_draw(dos_int n)
{
    dos_int a, b, i, j;
    struct gc0fe_record r;
    dos_int w;
    dos_int x, y;

    a = cur_color_index_get();
    b = sprite_sheet_index_get();
    sprite_sheet_select(0);
    gfx_color_select(0);
    gfx_clear_rect(0, 0, 320, 13);
    gfx_color_select(15);
    gfx_clear_rect(1, 2, 318, 10);
    for (i = game_active_session()->menu.catalog->count - 1; i >= 0; i--) {
        r = game_active_session()->menu.catalog->records[i];
        w = r.label_width;   /* MENULIST.C: r.b (+4) */
        x = r.x;
        y = 2;
        if (i == n) {
            gfx_color_select(12);
            gfx_clear_rect(x, y, w + 2, 10);
            gfx_color_select(15);
            game_text_draw(GAME_TEXT_MENU_LABEL, ++x, y, r.label);   /* r.a (+0) */
        } else {
            for (j = 0; j < 2; j++) {
                gfx_color_select(7);
                gfx_vline(x, y, 9);
                gfx_bar(x, y + 9, w + 2);
                gfx_color_select(0);
                gfx_bar(x++, y-- + 9, 1);
            }
            rect_border_draw(x++, y, w + 2, 10);
            gfx_color_select(15);
            gfx_clear_rect(x, y, w, 9);
            gfx_color_select(0);
            game_text_draw(GAME_TEXT_MENU_LABEL, x, y, r.label);
        }
    }
    gfx_box(0, 0, 320, 12);
    gfx_color_select(a);
    sprite_sheet_select(b);
}
