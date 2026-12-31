#ifndef EMPIRES_GAME_UI_H
#define EMPIRES_GAME_UI_H

#include "empires_session.h"

enum { GAME_UI_TARGETS = 32, GAME_UI_FIRST_SCAN = 0x60 };

struct game_ui {
    enum empires_screen screen;
    struct empires_target targets[GAME_UI_TARGETS];
    unsigned count;
};

void game_ui_begin(enum empires_screen screen);
void game_ui_target(enum empires_target_kind kind, unsigned item, int x, int y, int w, int h);
void game_ui_menu_bar(void);
void game_ui_chamber(void);
void game_ui_dialog(int kind);
int game_ui_choice(int key, enum empires_target_kind kind);
void game_ui_press(unsigned slot);

#endif
