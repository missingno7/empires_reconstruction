#ifndef EMPIRES_DIALOG_STATE_H
#define EMPIRES_DIALOG_STATE_H

#include "game_structs.h"

enum dialog_footer {
    DIALOG_FOOTER_NONE,
    DIALOG_FOOTER_BACK,
    DIALOG_FOOTER_CONTINUE,
};

struct dialog_button_layout {
    dos_char *label;
    dos_int x, label_x, y, width, height;
};

struct dialog_state {
    dos_int x, y, width, height;
    dos_int title_x;
    dos_int body_x, body_y;
    dos_int text_inset_x, text_inset_y, body_inset_x;
    dos_int footer_x, footer_y;
    enum dialog_footer footer;
    struct dialog_button_layout buttons[2];
};

struct menu_state {
    const struct menu_catalog *catalog;
    dos_int enabled;
    struct menu_catalog port_catalog;
    struct menu_record port_records[4];
    char options_text[160];
    void (*options_callbacks[9])(void);
};

#endif
