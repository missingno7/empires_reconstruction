#include "game.h"

void game_ui_begin(enum empires_screen screen)
{
    struct game_ui *ui = &game_active_session()->ui;
    ui->screen = screen;
    ui->count = 0;
}

void game_ui_target(enum empires_target_kind kind, unsigned item, int x, int y, int w, int h)
{
    struct game_ui *ui = &game_active_session()->ui;
    if (ui->count < GAME_UI_TARGETS && ((w > 0 && h > 0) || kind == EMPIRES_REMOVE_SLOT))
        ui->targets[ui->count++] = (struct empires_target){kind, x, y, w, h, (uint8_t)item};
}

void game_ui_menu_bar(void)
{
    const struct menu_catalog *catalog = game_active_session()->menu.catalog;
    if (!catalog) return;
    for (int i = 0; i < catalog->count; ++i) {
        const struct gc0fe_record *tab = &catalog->records[i];
        game_ui_target(EMPIRES_MENU_TAB, i, tab->x, 0, tab->label_width + 4, 12);
    }
}

int game_ui_choice(int key, enum empires_target_kind kind)
{
    const struct game_ui *ui = &game_active_session()->ui;
    const unsigned slot = (unsigned)(key - 0x100 - GAME_UI_FIRST_SCAN);
    return slot < ui->count && ui->targets[slot].kind == kind ? ui->targets[slot].item : -1;
}

void game_ui_press(unsigned slot)
{
    const struct game_ui *ui = &game_active_session()->ui;
    if (slot >= ui->count) return;
    const struct empires_target *target = &ui->targets[slot];
    switch (target->kind) {
    case EMPIRES_MENU_TAB: input_key_event((uint8_t)(0x3b + target->item), true, 0); break;
    case EMPIRES_CONTINUE: case EMPIRES_HUD_TOOL: input_key_event(0x1c, true, 13); break;
    case EMPIRES_REMOVE_SLOT: input_key_event(0, true, 18); break;
    case EMPIRES_ROTATE_PIECE: input_key_event(0, true, 'f'); break;
    default: input_key_event((uint8_t)(GAME_UI_FIRST_SCAN + slot), true, 0); break;
    }
}
