/* menulen.c -- src/MENULEN.C: enable the active menu list. */
#include "game.h"

void menu_list_enable(void)
{
    game_active_session()->menu.enabled = 1;
}
