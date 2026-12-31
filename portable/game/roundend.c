/* src/ROUNDEND.C: Round-end sequence. */
#include "game.h"

/* ---- F_9A0E (original code at 0x9A0E) ---- */
/* F_9A0E -- run one entry of the 18h-stride script table g0DCC: notify
   f99E2/f984C, and either draw the "selected" bitmap out of the far blob
   gC5C6 at the offset its own header word 122h names (when the entry is the
   current one and gC354 is clear), or draw the bitmap the entry's byte names
   and dispatch through the handler table g12A1 by its signed byte. */

static void roundend_marker_show(const struct round_trial *trial, dos_int n, dos_int j)
{
    struct archive_state *archive = &game_active_session()->archive;
    const struct score_position panel = score_position_get(n);
    score_panel_clear();
    if (n == trial->marker_panel && trial->marker_revealed == 0) {
        gfx_color_select(5);
        gfx_blit_image(panel.x, panel.y, archive->decoded + dos_rd16(archive->decoded + 0x122) + 2);
        gfx_color_select(0);
    } else {
        static void (*const draw[])(struct score_position) = {
            roundend_draw_marker, marker_cell_draw_highlight, marker_cell_draw_plain,
            score_panel_draw, f99a2, f9962,
        };
        const struct round_script *script = &round_scripts[trial->script_index];
        gfx_blit_image(0, 0x168, archive->decoded + dos_rd16(archive->decoded + 2 * script->markers[j].bitmap) + 2);
        draw[script->markers[j].painter](panel);
    }
}


/* ---- F_9AC7 (original code at 0x9AC7) ---- */
void roundend_flash_panel_icons(void)
{
    dos_int i;

    for (i = 0; i < 3; i++) {
        sound_cue_request(0x15);
        gfx_wipe_rect(0xf4, i * 0x30 + 0x158, 0x30, 0x23, 0xf4, i * 0x30 + 0x10);
        gfx_box(0xf4, i * 0x30 + 0x10, 0x30, 0x23);
        gfx_wipe_rect(0xf4, i * 0x30 + 0x158, 0x30, 0x23, 0xf4, i * 0x30 + 0xc8);
        timer_wait_ticks(0x78);
        sound_stop_reset();
    }
    tutorial_hint_dialog_show(5);
}


/* ---- F_9B68 (original code at 0x9B68) ---- */
/* F_9B68 -- the round opener: clear the three panels, roll a bit out of the
   scenario record, draw the 12 markers, then reset the panels. */

void roundend_round_setup(struct game_session *game, dos_int n)
{
    struct round_trial *trial = &game->trial;
    dos_int other_panels[3];
    dos_int i;
    dos_int x, y;

    x = n;
    for (i = 0; i < 3; i++)
        gfx_wipe_rect(0xf4, i * 0x30 + 0xc8, 0x30, 0x23, 0xf4, i * 0x30 + 0x10);
    /* AEPROG.EXE 9BB3, 9BB6 and 9BB9 perform these stores in order. */
    trial->attempts = 0;
    trial->marker_revealed = false;
    trial->attempts = 0;
    trial->script_index = slot_is_new_game() * 0x14 + x;
    while ((round_scripts[trial->script_index].possible_markers & (1 << (x = game_random_next(&game->random) % 8))) == 0)
        ;
    trial->marker_panel = x + 1;
    resource_load_record(0x1022);
    for (y = 0; y < 0xc; y++) {
        const struct score_position panel = score_position_get(y);
        gfx_color_select(6);
        rect_border_draw(panel.x - 2, panel.y - 2, 0x2e, 0x21);
        gfx_color_select(7);
        rect_border_draw(panel.x - 1, panel.y - 1, 0x2c, 0x1f);
        gfx_color_select(0xf);
        gfx_clear_rect(panel.x, panel.y, 0x2a, 0x1d);
    }
    for (x = 0; x < 9; x++)
        roundend_marker_show(trial, x, x);
    other_panels[0] = 9;
    other_panels[1] = 0xa;
    other_panels[2] = 0xb;
    x = game_random_next(&game->random) % 3;
    trial->winning_panel = x + 9;
    roundend_marker_show(trial, trial->winning_panel, trial->marker_panel);
    other_panels[x] = other_panels[2];
    x = game_random_next(&game->random) % 2;
    roundend_marker_show(trial, other_panels[x], 9);
    roundend_marker_show(trial, other_panels[x ^ 1], 0xa);
    for (x = 0; x < 3; x++) {
        gfx_wipe_rect(0xf4, x * 0x30 + 0xc8, 0x30, 0x23, 0xf4, x * 0x30 + 0x158);
        gfx_wipe_rect(0xf4, x * 0x30 + 0x10, 0x30, 0x23, 0xf4, x * 0x30 + 0xc8);
    }
}


/* ---- F_9D79 (original code at 0x9D79) ---- */
void roundend_wait(void)
{
    sound_stop_reset();
    sound_cue_request(9);
    sound_wait_for_cue();
}
