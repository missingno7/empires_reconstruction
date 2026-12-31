#ifndef EMPIRES_GAME_TEXT_H
#define EMPIRES_GAME_TEXT_H

#include <stddef.h>
#include <stdint.h>

enum game_text_role {
    GAME_TEXT_GENERIC,
    GAME_TEXT_MENU_LABEL,
    GAME_TEXT_DIALOG_TITLE,
    GAME_TEXT_DIALOG_BODY,
    GAME_TEXT_DIALOG_BUTTON,
    GAME_TEXT_INTRO_CAPTION,
    GAME_TEXT_HUD_PROMPT,
    GAME_TEXT_SLOT_NAME,
    GAME_TEXT_SLOT_STATUS,
    GAME_TEXT_SLOT_VALUE,
    GAME_TEXT_PLAYER_ENTRY,
};

struct game_text_run {
    enum game_text_role role;
    const uint8_t *glyphs;  /* Resolved bytes in the original font's glyph order. */
    size_t length;
    size_t revealed;        /* Number of glyph bytes visible in this run. */
    int x, y;               /* Top left in logical draw coordinates. */
    int width, height;
    unsigned font;
    unsigned color;
    uint8_t palette_index; /* For VGA. */
};

/* Runs are issued in draw order. Copy the run and its bytes during the call.
 * Install or remove the sink on the game thread. */
typedef void (*game_text_sink)(void *context, const struct game_text_run *run);
void game_text_set_sink(game_text_sink sink, void *context);

void game_text_draw(enum game_text_role role, int16_t x, int16_t y, const int8_t *text);
void game_text_draw_entry(int16_t x, int16_t y, const int8_t *text, size_t typed);

#endif
