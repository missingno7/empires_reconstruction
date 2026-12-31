/* slotmenu.c -- portable port of src/SLOTMENU.C: save-slot menus (list,
 * name entry, player type, confirmations).
 * One translation unit; the sections below were the separate member
 * sources of grouped module C_A33F_AD0E and keep their original ids.
 *
 * state-map.md's porting note: SLOTMENU.C uses the scalar spelling of
 * g13ef (LEVEL.C's `int g13ef[]` is generated as `dos_int g13ef[1]`); this
 * file spells it g13ef[0] throughout.
 *
 * `box`/`bar`/`fill` (F_039F/F_03A2/F_03AB) are, per
 * docs/portable/funcs-inventory.md sec 3, the SAME asm routines as
 * gfx_box/gfx_bar/gfx_fill_rect under an alternate PUBLIC label; ported as
 * direct calls to the gfx.h names.
 */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
/* strcpy below matches the historical
                                     call exactly; length is bounded by
                                     the 9-byte slot_table[].text field
                                     the same way the historical far-
                                     pointer strcpy was. */
#include "game.h"
#include "trace.h"

enum { slot_x = 40, slot_y = 60, slot_width = 245, slot_height = 10, slot_stride = 11 };

/* music_track_handle (DS:237E) is ported-C-owned DATA defined by
 * portable/game/rescache.c; no generated header declares it (see that
 * file's own comment), so this file keeps a local extern. */

/* ---- F_A33F (original code at 0xA33F) ---- */
dos_int slot_list_draw(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int i, y;

    gfx_wipe_rect(0, 200, 320, 200, 0, 0);
    gfx_color_select(0);
    y = slot_y - slot_stride;
    for (i = 0; i < slots->used; i++)
        slot_row_draw(slots->active + i, y += slot_stride, 1);
    if (slots->selection_error) {
        hud_prompt_select_draw(g12d9);
        gfx_color_select(0);
        gfx_wipe_rect(0, 0x1b8 + (slots->selection_error - 1) * 17, 192, 17, 66, 38);
        if (slots->selection_error == 1)
            game_text_draw(GAME_TEXT_SLOT_STATUS, 43, y + 11, g1660);
    } else if (!slots->used)
        hud_panel_clear();
    gfx_box(0, 0, 320, 200);
    return 0;   /* PORT: value unused (K&R implicit int) */
}

/* ---- F_A40A (original code at 0xA40A) ---- */
void slot_cursor_box(dos_int x, dos_int y, dos_int c)
{
    gfx_color_select(c);
    gfx_clear_rect(x, y, 8, 10);
    gfx_box(x, y, 8, 10);
}

/* ---- F_A43C (original code at 0xA43C) ---- */
dos_int slot_input_wait_key(dos_int a, dos_int b)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int t, c;

    c = 15;
    t = 0;
    timer_deadline_arm(23);
    while (!keyboard_poll_nonblocking()) {
        if (timer_deadline_reached()) {
            if ((t = !t))
                slot_cursor_box(a, b, c ^= 15);
            if (++slots->sign_in_frame >= 3)
                slots->sign_in_frame = 0;
            gfx_wipe_rect(slots->sign_in_frame * 18, 400, 18, 33, 4, 85);
            gfx_copy_rect_flip_h(4, 85, 18, 33, 0x12a, 85);
            gfx_box(4, 85, 18, 33);
            gfx_box(0x12a, 85, 18, 33);
            timer_deadline_arm(23);
        }
    }
    slot_cursor_box(a, b, 15);
    return keyboard_read_blocking_hotkeys();
}

/* ---- F_A525 (original code at 0xA525) ----
 * RESOLVED: `_ctype[c+1] & 14` is Turbo C 2.0's CTYPE.H classification
 * table, whose bit assignments are `_IS_UP 1, _IS_LOW 2, _IS_DIG 4,
 * _IS_SP 8` (docs/historical-runtime-publics.md's "alnum filter via
 * _ctype" description was imprecise: mask 14 = 2|4|8 = lower|digit|space,
 * NOT upper -- so a directly-typed uppercase letter (e.g. via Shift) is
 * rejected here, matching the BIOS keyboard driver's plain lowercase
 * default and this function's own `if(!i) c=toupper(c)` auto-capitalize
 * of only the first character).  The `case 32:` arm above already
 * consumes space before this default branch runs, so the `_IS_SP` bit is
 * inert here in practice; kept in the predicate for literal fidelity to
 * the historical mask.  cclib.h does not expose Turbo C's raw _ctype
 * table (tu-porting-rules.md sec 4 keeps only the documented CC.LIB call
 * list), so this uses <ctype.h>'s islower()/isdigit()/isspace(), which
 * reproduce the three classification bits exactly.
 */
dos_int player_name_edit(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int c, y;
    dos_int i, x;

    slots->editing_name = true;
    game_ui_begin(EMPIRES_NAME_ENTRY);
    setmem(slots->name_entry, 8, 95);
    y = 100;
    i = 0;
    while (1) {
        gfx_color_select(15);
        gfx_clear_rect(96, 100, 100, 10);
        gfx_color_select(0);
        game_text_draw_entry(96, 100, slots->name_entry, (size_t)i);
        gfx_box(96, 100, 100, 10);
        c = slots->name_entry[i];
        slots->name_entry[i] = 0;
        x = text_line_width(slots->name_entry) + 97;
        slots->name_entry[i] = (dos_char)c;
        switch (c = slot_input_wait_key(x + 1, y)) {
        case 13:
            if (i) {
                slots->name_entry[i] = 0;
                slots->editing_name = false;
                return 0;
            }
            /* fallthrough */
        case 8:
            if (i > 0)
                slots->name_entry[--i] = 95;
            break;
        case 27:
            slots->name_entry[0] = 0;
            slots->editing_name = false;
            return -1;
        case 32:
            if (i && i < 8)
                slots->name_entry[i++] = 32;
            break;
        default:
            if (c < 256 && (islower((unsigned char)c) || isdigit((unsigned char)c) || isspace((unsigned char)c)) && i < 8) {
                if (!i)
                    c = toupper(c);
                slots->name_entry[i++] = (dos_char)c;
            }
        }
    }
}

/* ---- F_A658 (original code at 0xA658) ----
 * The historical argument aliases record 5's zero word, not local storage.
 */
dos_int player_type_select(void)
{
    /* menu_empty_record (DS:13C5) is now generated (game_data.h); no
     * local extern needed. */
    dos_int sel, quit;
    dos_int sv2, sv1;

    sel = 0x10;
    quit = 0;
    sv2 = keyboard_chain_active();
    keyboard_chain_enable(); keyboard_buffer_drain(); ui_overlay_show(); sound_start();
    sv1 = menu_list_active();
    menu_list_disable();
    gfx_box(0, 0, 0x140, 0xc8);
    dialog_draw(&menu_empty_record, 1);
    gfx_color_select(0);
    gfx_bar(0x26, 0x73, 0xf4);
    gfx_box(0x24, 0x73, 0xf6, 1);
    gfx_fill_rect(0x28, 0x7e, 0xee, 0xa);
    gfx_box(0x28, 0x7e, 0xee, 0x14);
    game_ui_begin(EMPIRES_DIALOG);
    game_ui_target(EMPIRES_DIALOG_BUTTON, 0, 0x28, 0x7e, 0xee, 10);
    game_ui_target(EMPIRES_DIALOG_BUTTON, 1, 0x28, 0x88, 0xee, 10);
    while (!quit) {
        int key = menu_wait_key_animated();
        int chosen = game_ui_choice(key, EMPIRES_DIALOG_BUTTON);
        if (chosen >= 0) {
            if (sel != (chosen ? 0x20 : 0x10)) { sel ^= 0x30; player_type_toggle_draw(); }
            key = 13;
        }
        switch (key) {
        case 0x1b:  quit = 1; sel = 0;     break;
        case 0x148:
        case 0x150: sel ^= 0x30; player_type_toggle_draw();    break;
        case 0x0d:  quit = sel;            break;
        }
    }
    dialog_restore_screen();
    if (sv1) menu_list_enable();
    sound_request_count_dec(); ui_overlay_hide();
    if (!sv2) keyboard_chain_disable();
    keyboard_buffer_drain();
    return sel;
}

/* ---- F_A768 (original code at 0xA768) ---- */
dos_int confirm_quit_dialog(void)
{
    dos_int a, b;
    dos_int i, di;

    i = 0;
    di = -1;
    a = keyboard_chain_active();
    sound_start();
    b = menu_list_active();
    menu_list_disable();
    keyboard_chain_enable();
    ui_overlay_show();
    dialog_draw(&dialog_quit_confirm, 1);
    gfx_color_select(0);
    gfx_bar(50, 95, 218);
    gfx_box(50, 95, 218, 1);
    gfx_fill_rect(50, 103, 218, 10);
    gfx_box(50, 103, 218, 20);
    struct game_ui prior = game_active_session()->ui;
    game_ui_begin(EMPIRES_DIALOG);
    game_ui_target(EMPIRES_DIALOG_BUTTON, 0, 50, 103, 218, 10);
    game_ui_target(EMPIRES_DIALOG_BUTTON, 1, 50, 113, 218, 10);
    while (di < 0) {
        int key = keyboard_read_blocking_hotkeys();
        int chosen = game_ui_choice(key, EMPIRES_DIALOG_BUTTON);
        if (chosen >= 0) {
            if (i != chosen) { i = (dos_int)chosen; quit_confirm_toggle_draw(); }
            key = 13;
        }
        switch (key) {
        case 27: di = 1; i = 0; break;
        case 328:
        case 336: i ^= 1; quit_confirm_toggle_draw(); break;
        case 13: di = i; break;
        }
    }
    dialog_restore_screen();
    ui_overlay_hide();
    if (!a) keyboard_chain_disable();
    if (b) menu_list_enable();
    sound_request_count_dec();
    game_active_session()->ui = prior;
    return i;
}

/* ---- F_A85E (original code at 0xA85E) ----
 * PORT: `tbl`/struct tbl_entry (include/TBL.H) is a byte-identical
 * alternate view of slot_table/struct c470_record at the same 27-byte
 * stride and offsets (game_structs.h's own comment on tbl_entry cites the
 * matching offsets); per tu-porting-rules.md ("use the generated one and
 * adapt indexing without changing semantics") this writes through
 * slot_table[]'s named c470_record fields instead of tbl_entry's, with a
 * field-name cross-reference in comments: b11->flags, l21->state,
 * a9->value, d13->sound, f15->music, h17->option, j19->pending.
 */
dos_int player_slot_add_run(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int rc, flag;
    dos_int sv;

    if (slots->used == 10) {
        dialog_run(&dialog_player_name_full);
        slots->selection_error = 2;
        return -2;
    }
    flag = keyboard_chain_active();
    keyboard_chain_enable(); keyboard_buffer_drain(); ui_overlay_show(); sound_start();
    sv = menu_list_active();
    menu_list_disable();
    dialog_draw(&dialog_player_name_entry, 1);
    gfx_color_select(0);
    rect_border_draw(0x58, 0x5f, 0x78, 0x13);
    gfx_box(0x58, 0x5f, 0x78, 0x13);
    rc = player_name_edit();
    dialog_restore_screen();
    if (sv) menu_list_enable();
    sound_request_count_dec(); ui_overlay_hide();
    if (!flag) keyboard_chain_disable();
    keyboard_buffer_drain();
    if (rc > -1) {
        rc = slots->used;
        setmem(&slots->active[rc], 0x1b, 0);
        if ((slots->active[rc].flags = (dos_char)player_type_select()) != 0) {
            slots->active[rc].state = 4;
            slots->active[rc].value = 1;
            slots->active[rc].sound = game_active_session()->sound.effects_enabled;
            slots->active[rc].music = game_active_session()->sound.music_enabled;
            if (slots->active[rc].flags == 0x10) slots->active[rc].option = 1;
            slots->active[rc].pending = -1;
            strcpy((char *)slots->active[rc].text, (char *)slots->name_entry);
        } else {
            slots->selection_error = 1; rc = -2;
        }
    } else if (slots->used != 0) { slots->selection_error = 1; rc = -2; }
    return rc;
}

/* ---- F_AA1F (original code at 0xAA1F) ----
 * Exact Turbo C recovery. Local order and final switch-case fallthrough
 * reproduce the original frame and branch layout.
 */
dos_int slot_list_select_loop(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int old, del_result;
    dos_char buffer[200];
    dos_int selected, count;

    /* g13b8 is now `#define g13b8 (dialog_slot_delete_confirm.text)`
     * (game_data.h); no local extern needed. */

    if (slots->selection_error == 1) { selected = slots->used; count = selected + 1; } else { selected = 0; count = slots->used; }
    game_ui_begin(EMPIRES_SIGN_IN);
    for (int row = 0; row < count; ++row)
        game_ui_target(row == slots->used ? EMPIRES_NEW_SLOT : EMPIRES_SLOT, row,
                       slot_x, slot_y + row * slot_stride, slot_width, slot_height);
    if (slots->selection_error == 1 && slots->used)
        game_ui_target(EMPIRES_REMOVE_SLOT, 0, 0, 0, 0, 0);
    while (1) {
        slot_row_highlight(old = selected); keyboard_buffer_drain();
        int key = menu_wait_key_animated();
        int chosen = game_ui_choice(key, EMPIRES_SLOT);
        if (chosen < 0) chosen = game_ui_choice(key, EMPIRES_NEW_SLOT);
        if (chosen >= 0) { selected = (dos_int)chosen; key = 13; }
        switch (key) {
        case 0x150: ++selected; selected %= count; break;
        case 0x148: --selected; selected = (selected + count) % count; break;
        case 27:
            slot_row_highlight(old); if (slots->selection_error == 1) return -1;
            slots->selection_error = 1; return -2;
        case 13:
            slot_row_highlight(old);
            if (selected == slots->used) { slots->selection_error = 0; return -2; }
            else if (slots->selection_error == 2) {
                str_concat_far_list(buffer, g12e5, (dos_char *)(slots->active + selected), g1356, (dos_char *)0);
                g13b8 = buffer;
                if ((del_result = dialog_run(&dialog_slot_delete_confirm)) >= 0) { slots->selection_error = 1; if (del_result) slot_delete(selected); }
                return -2;
            }
            return selected;
        case 18:
            if (slots->selection_error == 1) { slots->selection_error = 2; slot_row_highlight(old); return -2; }
        }
        slot_row_highlight(old);
    }
}

/* ---- F_AB66 (original code at 0xAB66) ----
 * Exact Turbo C recovery of the 385-byte selection/workspace routine.
 */
dos_int slot_menu_run(void)
{
    struct surface_state *surface = &game_active_session()->surface;
    struct slot_state *slots = &game_active_session()->slots;
    game_ui_begin(EMPIRES_SIGN_IN);
    EMPIRES_TRACE("slot_menu_run");
    dos_int y, saved;
    dos_int selected, i;

    saved = keyboard_chain_active(); menu_list_disable(); sound_stop_reset(); sound_voices_reset();
    game_active_session()->sound.track_record = -1; sound_start(); surface->clip_left_pair = 0; surface->clip_right_pair = 159; slot_menu_draw_header();
    gfx_blit_bitmap(0, 200, game_active_session()->archive.decoded); gfx_color_select(0); slots->used = slot_find_free();
    y = 249;
    for (i = 0; i < slots->used; i++) slot_row_draw(slots->active + i, y += 11, 1);
    anim_step_loop(0, 200, 320, 200, 0, 0);
    gfx_blit_bitmap(0, 200, game_active_session()->archive.decoded); slots->selection_error = 1; keyboard_chain_enable();
    do {
        if (!(slots->used = slot_find_free())) slots->selection_error = 0;
        keyboard_buffer_drain(); slot_list_draw();
        if (slots->selection_error) selected = slot_list_select_loop(); else selected = player_slot_add_run();
        if (selected == -1 && dialog_run(&g139d) != 1) selected = -2;
    } while (selected < -1);
    slot_table_save(); if (!saved) keyboard_chain_disable(); gfx_color_select(1);
    gfx_clear_rect(0, 0, 320, 200); gfx_box(0, 0, 320, 200);
    surface->clip_left_pair = 4; surface->clip_right_pair = 155;
    game_active_session()->sound.effects_enabled = slots->active[selected].sound;
    game_active_session()->sound.music_enabled = slots->active[selected].music;
    sound_request_count_dec(); return slots->selected = selected;
}

/* ---- F_ACE7 (original code at 0xACE7) ---- */
dos_int slot_is_new_game(void)
{
    return (game_active_session()->slots.active[game_active_session()->slots.selected].flags & 0x20) == 0x20;
}

/* ---- F_AD0E (original code at 0xAD0E) ---- */
dos_char slot_flags_get(void)
{
    return game_active_session()->slots.active[game_active_session()->slots.selected].flags;
}
