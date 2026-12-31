/* src/HUD.C: HUD panel, tabs, scrolling and the energy meter. */
#include "game.h"

/* ---- F_6FC3 (original code at 0x6FC3) ---- */
dos_int hud_panel_clear(void) { game_active_session()->hud.prompt_kind = 0; return 0; }


/* ---- F_6FCA (original code at 0x6FCA) ---- */
/* F_6FCA -- load record 0x3F into the far block whose pointer lives at
   DS:C0EE.  The `push ds / mov ax,0C0EEh / push ax` pair is the ADDRESS of
   that pointer, F_684A's `char far * far *` OUT parameter. */
void hud_icons_load()
{
    resource_load_record_alloc(0x3f, (uint8_t **)&game_active_session()->hud.icons);
}


/* ---- F_6FDA (original code at 0x6FDA) ---- */
/* F_6FDA -- open the panel: blit its backdrop, draw the five widgets, frame
   it.  gc0ee is a far pointer whose first word is its own length. */
void hud_panel_open(dos_int pieces)
{
    struct hud_state *hud = &game_active_session()->hud;
    hud->panel_visible = 0;
    hud->prompt_kind = 1;
    hud->prompt_background = 1;
    gfx_blit_bitmap(6, 0xa2, (const uint8_t *)(hud->icons + *(dos_int *) hud->icons + 2));
    hud_draw_meter(pieces);
    hud_tab_draw();
    energy_draw();
    f7417();
    hud_panel_node_marker_draw();
    gfx_box(6, 0xa2, 0x134, 0x24);
    hud_frame_draw();
    hud->panel_visible = 1;
}


/* ---- F_703E (original code at 0x703E) ---- */
void ui_overlay_show(void)
{
    struct hud_state *hud = &game_active_session()->hud;
    dos_int c;

    hud->overlay_depth++;
    c = cur_color_index_get();
    switch (hud->prompt_kind) {
    case 1:
        gfx_color_select(hud->prompt_background);
        gfx_clear_rect(14, 184, 102, 12);
        gfx_box(14, 184, 102, 12);
        break;
    case 2:
        gfx_wipe_rect(24, 388, 148, 10, 24, 188);
        gfx_box(24, 188, 148, 10);
        break;
    case 3:
        gfx_color_select(0);
        gfx_clear_rect(0, 188, 320, 12);
        gfx_box(0, 188, 320, 12);
        break;
    case 5:
        gfx_color_select(0);
        rect_border_draw(6, 162, 308, 36);
        gfx_color_select(hud->prompt_background);
        gfx_clear_rect(8, 163, 304, 34);
        gfx_box(6, 162, 308, 36);
        break;
    }
    gfx_color_select(c);
}


/* ---- F_7162 (original code at 0x7162) ---- */
/* PORT: the historical local re-declaration `extern char *gc0ee, *gc0f6,
   *gc0f2;` (near, distinct from the far view used by F_6FCA/F_6FDA) exists
   purely for TC's ABI (the comment: "would change the pushes the call below
   compiles to").  gc0ee/gc0f6/gc0f2 are generated as plain real pointers
   (portable/generated/game_state.h: dos_char *gc0ee, *gc0f6, *gc0f2) -- far
   pointers already flattened, so there is only one portable view; the
   umbrella game_state.h declaration is used throughout instead of a local
   redeclaration. */

void ui_overlay_hide(void)
{
    struct hud_state *hud = &game_active_session()->hud;
    if (--hud->overlay_depth < 0)
        hud->overlay_depth = 0;
    else if (hud->overlay_depth)
        return;
    switch (hud->prompt_kind) {
    case 1:
        gfx_blit_bitmap(14, 0xb8, (const uint8_t *)(hud->icons + ((dos_uint *)hud->icons)[2] + 2));
        gfx_box(14, 0xb8, 0x66, 12);
        break;
    case 2:
        hud_prompt_continue_draw();
        break;
    case 3:
        hud_prompt_select_draw(hud->menu_prompt);
        break;
    case 5:
        hud_prompt_message_draw(hud->message, hud->message_has_response);
        break;
    }
}


/* ---- F_71FB (original code at 0x71FB) ---- */
/* F_71FB -- clear the counter at DS:0B85.  No frame (rule 11).  The pilot
   draft spelled this global `_g_flag`, a hand-chosen name the declared
   naming convention cannot decide; it is spelled by the convention here. */

void ui_overlay_reset()
{
    game_active_session()->hud.overlay_depth = 0;
}


/* ---- F_7202 (original code at 0x7202) ---- */
void hud_draw_meter(dos_int pieces)
{
    struct hud_state *hud = &game_active_session()->hud;
    dos_int i, x;
    dos_int n;

    x = 16;
    n = pieces / 2;
    for (i = 0; i < n; i++) {
        gfx_blit_bitmap(x, 0xb0, (const uint8_t *)(hud->icons + ((dos_uint *)hud->icons)[1] + 2));
        x += 18;
    }
    if (hud->panel_visible)
        gfx_box(16, 0xb0, 0x6a, 4);
}


/* ---- F_726A (original code at 0x726A) ---- */
/* F_726A -- reset the two scroll counters. */

void hud_scroll_reset(void)
{
    game_active_session()->hud.tab = 0;
    game_active_session()->hud.scroll_value = 4;
}


/* ---- F_7277 (original code at 0x7277) ---- */
/* F_7277 -- frameless accessor.  The EB 00 is the return's jump to the
   function exit, which is the next instruction. */

dos_int hud_tab_get(void)
{
    return game_active_session()->hud.tab;
}


/* ---- F_727D (original code at 0x727D) ---- */
dos_int hud_tab_next(void)
{
    struct hud_state *hud = &game_active_session()->hud;
    if (++hud->tab >= 3)
        hud->tab = 0;
    hud_tab_draw();
    return hud->tab;
}


/* ---- F_7298 (original code at 0x7298) ---- */
enum { tool_x = 0x98, tool_y = 0xa6, tool_w = 0x2c, tool_h = 0x1c };

void game_ui_chamber(void)
{
    game_ui_begin(EMPIRES_CHAMBER);
    game_ui_menu_bar();
    game_ui_target(EMPIRES_HUD_TOOL, 0, tool_x, tool_y, tool_w, tool_h);
}

void hud_tab_draw()
{
    struct hud_state *hud = &game_active_session()->hud;
    gfx_blit_bitmap(tool_x, tool_y, (const uint8_t *)(hud->icons + ((dos_uint *)(hud->icons + 6))[hud->tab] + 2));
    if (hud->tab == 2)
        gfx_blit_bitmap(0xa6, 0xae, (const uint8_t *)(hud->icons + ((dos_uint *)(hud->icons + 12))[hud->scroll_value] + 2));
    if (hud->panel_visible)
        gfx_box(tool_x, tool_y, tool_w, tool_h);
}


/* ---- F_7313 (original code at 0x7313) ---- */
/* F_7313 -- advance the 0..4 clamped counter gb80 by n and report it.
   The dead `jmp` at 732A is the skip-over-the-else jump TC 2.0 emits at the
   end of EVERY then-branch that has an else, even when the then-branch ends
   in a `return` and the jump is therefore unreachable.  The `< 0` test uses
   the flags left by `add [gb80],ax`, which is why the += is written inside
   the condition. */

dos_int hud_scroll_move(dos_int n)
{
    struct hud_state *hud = &game_active_session()->hud;
    if ((hud->scroll_value += n) < 0) {
        hud->scroll_value = 0;
        return -1;
    } else {
        if (hud->scroll_value > 4)
            hud->scroll_value = 4;
    }
    hud_tab_draw();
    return hud->scroll_value;
}


/* ---- F_7343 (original code at 0x7343) ---- */
/* Callers pass a promoted int; the stored byte is the low half. */
void energy_set(dos_int value) { game_active_session()->hud.energy = value; }


/* ---- F_734E (original code at 0x734E) ---- */
/* F_734E -- step the signed char energy_meter by n, clamp it at 4, notify f738A,
   and return it.  The reload `mov al,[energy_meter]` before the clamp test is the
   VALUE of the assignment expression: `add [energy_meter],al` leaves the result in
   memory, not in a register, so writing the += inside the condition forces
   TC to read it back.  A separate `energy_meter += n; if (energy_meter > 4)` compares memory
   in place and loses the reload. */

dos_int energy_adjust(dos_int n)
{
    if (game_active_session()->debug.unlimited_energy && n < 0) n = 0;
    struct hud_state *hud = &game_active_session()->hud;
    if (n != 0) {
        if (hud->energy == 2 && n < 0)
            tutorial_hint_dialog_show(4);
        if ((hud->energy += n) > 4)
            hud->energy = 4;
        energy_draw();
    }
    return hud->energy;
}


/* ---- F_738A (original code at 0x738A) ---- */
void energy_draw()
{
    dos_int x, c;

    c = cur_color_index_get();
    x = game_active_session()->hud.energy << 4;
    if (game_active_session()->surface.display == 2)
        gfx_color_select(3);
    else
        gfx_color_select(2);
    if (x > 0)
        gfx_clear_rect(0xf4, 0xa4, x, 10);
    gfx_color_select(8);
    if (x < 64)
        gfx_clear_rect(x + 0xf4, 0xa4, 64 - x, 10);
    if (game_active_session()->hud.panel_visible)
        gfx_box(0xf4, 0xa4, 64, 10);
    gfx_color_select(c);
}


/* ---- F_7417 (original code at 0x7417) ---- */
struct R7417 { dos_char pad[22]; dos_uint offsets[1]; };

void f7417(void) { gfx_blit_bitmap(244,175,(const uint8_t *)((dos_char *)game_active_session()->hud.icons + ((struct R7417 *)game_active_session()->hud.icons)->offsets[tick_div8()] + 2)); }


/* ---- F_7443 (original code at 0x7443) ---- */
struct R7443 { dos_char pad[32]; dos_uint offsets[1]; };

void hud_panel_node_marker_draw(void) { dos_int i; i=campaign_node_index(); gfx_blit_bitmap(244+i*16,186,(const uint8_t *)((dos_char *)game_active_session()->hud.icons + ((struct R7443 *)game_active_session()->hud.icons)->offsets[i] + 2)); }


/* ---- F_747B (original code at 0x747B) ---- */
/* F_747B -- repaint the whole HUD frame: save the current palette/mode word
   f020F returns, switch to 0, lay down the two horizontal rules, the four
   panel fills and the twelve icon blits through the thunks f03A2 / f03A5 /
   f03A8, then restore the saved word. */

void hud_frame_draw(void)
{
    dos_int save;

    save = cur_color_index_get();
    gfx_color_select(0);
    gfx_vline(0, 0xd, 0xba);
    gfx_vline(0x13f, 0xd, 0xba);
    gfx_bar(0, 0xc7, 0x140);
    gfx_bar(6, 0xf, 0x134);
    gfx_bar(6, 0xa0, 0x134);
    gfx_vline(6, 0x10, 0x90);
    gfx_vline(7, 0x10, 0x90);
    gfx_vline(0x138, 0x10, 0x90);
    gfx_vline(0x139, 0x10, 0x90);
    gfx_vline(6, 0xa2, 0x24);
    gfx_vline(7, 0xa2, 0x24);
    gfx_vline(0x138, 0xa2, 0x24);
    gfx_vline(0x139, 0xa2, 0x24);
    gfx_color_select(9);
    gfx_bar(1, 0xd, 0x13e);
    gfx_bar(1, 0xe, 0x13e);
    gfx_bar(6, 0xa1, 0x134);
    gfx_bar(1, 0xc6, 0x13e);
    gfx_clear_rect(1, 0xd, 5, 0xba);
    gfx_clear_rect(0x13a, 0xd, 5, 0xba);
    gfx_color_select(save);
}
