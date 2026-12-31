/* options.c -- portable port of src/OPTIONS.C: option/music/sound toggles
 * and the two record listings.
 */
#include "game.h"

/* RESOLVED: game_data.h now declares `extern struct dialog
 * dialog_toggle_music;` (DS:2160, 20 bytes) -- the earlier 160-byte
 * `struct dialog_toggle_music_record_s[8]` misattribution (an unrelated
 * catalog picked up by a name-text-match heuristic) is gone.
 * dialog_toggle_option, dialog_toggle_sound, dialog_slot_backup_list and
 * dialog_slot_list still have no generated symbol at all and are declared
 * locally below (harmless for a standalone, non-linked compile-check). */
extern struct dialog dialog_toggle_option;
extern struct dialog dialog_toggle_sound;
extern struct dialog dialog_slot_backup_list;
extern struct dialog dialog_slot_list;

dos_int options_toggle_option(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int rc;
    struct dialog prompt = dialog_toggle_option;
    prompt.initial = (dos_uchar)!slots->active[slots->selected].option;
    rc = dialog_run(&prompt);
    if (rc >= 0) {
        slots->active[slots->selected].option = rc;
        if (rc) slots->active[slots->selected].pending = -1;
    }
    return 0;
}

dos_int options_toggle_music(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int rc;
    struct dialog prompt = dialog_toggle_music;
    prompt.initial = (dos_uchar)!slots->active[slots->selected].music;
    rc = dialog_run(&prompt);
    if (rc >= 0) {
        game_active_session()->sound.music_enabled = slots->active[slots->selected].music = rc;
        if (!rc) sound_voices_reset();
        else music_resume_if_valid();
    }
    return 0;
}

dos_int options_toggle_sound(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int rc;
    struct dialog prompt = dialog_toggle_sound;
    prompt.initial = (dos_uchar)!slots->active[slots->selected].sound;
    rc = dialog_run(&prompt);
    if (rc >= 0) {
        game_active_session()->sound.effects_enabled = slots->active[slots->selected].sound = rc;
        if (!rc) sound_stop_reset();
    }
    return 0;
}

dos_int slot_backup_list_show(void)
{
    struct game_ui prior = game_active_session()->ui;
    dos_int height;
    dos_int i, y;

    dialog_draw(&dialog_slot_backup_list, 1);
    gfx_color_select(0);
    gfx_bar(43, 50, 39); gfx_bar(157, 50, 38); gfx_bar(223, 50, 35);
    height = dialog_line_height_get();
    for (i = 0, y = 0; i < 10; i++, y += height + 1)
        slot_row_draw(&game_active_session()->slots.transfer[i], y + 52, 0);
    gfx_box(8, 0, 304, 200);
    game_ui_dialog(dialog_slot_backup_list.kind);
    do { i = keyboard_read_blocking_hotkeys(); } while (i != 27 && i != 13);
    dialog_restore_screen();
    game_active_session()->ui = prior;
    return 0;
}

dos_int slot_list_show(void)
{
    struct game_ui prior = game_active_session()->ui;
    dos_int height;
    dos_int i, y;

    dialog_draw(&dialog_slot_list, 1);
    gfx_color_select(0);
    gfx_bar(43, 50, 39); gfx_bar(153, 50, 38); gfx_bar(220, 50, 55);
    height = dialog_line_height_get();
    for (i = 0, y = 0; i < 10; i++, y += height + 1)
        slot_row_draw(&game_active_session()->slots.active[i], y + 52, 1);
    gfx_box(8, 0, 304, 200);
    game_ui_dialog(dialog_slot_list.kind);
    do { i = keyboard_read_blocking_hotkeys(); } while (i != 27 && i != 13);
    dialog_restore_screen();
    game_active_session()->ui = prior;
    return 0;
}
