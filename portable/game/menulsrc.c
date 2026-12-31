/* menulsrc.c -- src/MENULSRC.C: point the active menu list at a caller's
 * list, or fall back to the default blank row (g0bb4) and disable the list.
 *
 * generator type issue: gc0fe (DS:C0FE) is historically `struct S far *`
 * (src/MENULIST.C:7 / GC0FE.H) but game_state.h emits it as a fallback
 * `uint8_t *gc0fe;` because "historical 'struct S' has no portable
 * definition yet".  The assignments below are plain pointer-value copies
 * (this file never dereferences gc0fe's pointee), so the fallback uint8_t*
 * type is semantically fine here; the cast is only to satisfy strict
 * pointer-type checking (dos_char* / uint8_t* both being byte pointers).
 */
#include "game.h"

/* F_?  -- point the menu list source at p, or reset to the blank default. */
void menu_list_source_set(const struct menu_catalog *catalog)
{
    static const struct menu_catalog empty = {0};
    struct game_session *game = game_active_session();
    struct menu_state *menu = &game->menu;
    bool options = false;
    for (unsigned i = 0; i < EMPIRES_SETTING_COUNT; ++i)
        if (game->settings[i].step) options = true;
    if (catalog && catalog->count == 3 && (options || game->debug.enabled)) {
        memcpy(menu->port_records, catalog->records, 3 * sizeof menu->port_records[0]);
        menu->port_catalog = (struct menu_catalog){3, menu->port_records};
        if (options) game_options_menu(game, &menu->port_records[2]);
        if (game->debug.enabled) {
            menu->port_records[3] = game_debug_menu();
            menu->port_catalog.count = 4;
        }
        catalog = &menu->port_catalog;
    }
    menu->catalog = catalog ? catalog : &empty;
    if (catalog) {
        menu_list_draw(-1);
        menu_list_enable();
    } else {
        menu_list_disable();
    }
}
