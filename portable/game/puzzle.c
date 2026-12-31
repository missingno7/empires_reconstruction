/* src/PUZZLE.C: Grid puzzle: dealing, placing and checking pieces. */
#include "game.h"

void puzzle_piece_origin(int row, int column, dos_int *x, dos_int *y)
{
    *x = column < 3 ? column * 36 + 28 : (column - 3) * 32 + 140;
    *y = column < 3 ? row * 28 + 43 : row * 24 + 54;
}

static void puzzle_targets(const struct puzzle_state *puzzle)
{
    game_ui_begin(EMPIRES_PUZZLE);
    if (puzzle->solved) {
        game_ui_target(EMPIRES_CONTINUE, 0, 0, 188, 320, 12);
        return;
    }
    if (menu_list_active()) game_ui_menu_bar();
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 6; ++col) {
            if ((puzzle->grid[row][col].kind == -1) != (puzzle->held.kind != -1)) continue;
            dos_int x, y;
            puzzle_piece_origin(row, col, &x, &y);
            game_ui_target(EMPIRES_PIECE, row * 6 + col, x, y, 32, 24);
        }
    if (puzzle->held.kind != -1 && slot_is_new_game())
        game_ui_target(EMPIRES_ROTATE_PIECE, 0, 0, 188, 320, 12);
}

static bool choose_piece(struct puzzle_state *puzzle, dos_int *key)
{
    int item = game_ui_choice(*key, EMPIRES_PIECE);
    if (item < 0) return false;
    puzzle->row = (int8_t)(item / 6);
    puzzle->column = (int8_t)(item % 6);
    *key = 13;
    return true;
}

/* ---- F_8A37 (original code at 0x8A37) ---- */
/* F_8A37 -- clear the 4 x 6 slot grid.  Two statements, so two full address
   computations; i is si and j is di (SI is allocated before DI). */
void puzzle_clear_grid(struct puzzle_state *puzzle)
{
    dos_int i, j;

    puzzle->pieces = 0;
    puzzle->solved = 0;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 6; j++) {
            puzzle->grid[i][j].kind = -1;
            puzzle->grid[i][j].rotation = 0;
        }
    puzzle->held.kind = -1;
    puzzle->held.rotation = 0;
    puzzle->row = 0;
    puzzle->column = 0;
}


/* ---- F_8AA2 (original code at 0x8AA2) ---- */
/* F_8AA2 -- deal two entries into the 4x6 slot grid gC316: for each of two
   rounds take the next free index gC130, pick a random offset into the
   remaining free cells, walk the grid cyclically that many free cells on,
   stamp the index there and give it a random 0..3 attribute when fACE7()
   says so.  Returns whether the grid is now full. */
dos_int puzzle_deal_pieces(struct game_session *game)
{
    struct puzzle_state *puzzle = &game->puzzle;
    dos_int row;
    dos_int col;
    dos_int slot, r, k, i;   /* TC 2.0 lays locals out in REVERSE declaration
                            order: the LAST declared gets [bp-2] */

    row = 0;
    col = -1;
    for (i = 0; i < 2; i++) {
        if ((slot = puzzle->pieces++) >= 0xc)
            return -1;
        r = game_random_next(&game->random) % (0xc - slot);
        for (k = 0; k <= r; k++)
            do {
                if (++col == 3) {
                    col = 0;
                    if (++row == 4)
                        row = 0;
                }
            } while ((dos_uchar) puzzle->grid[row][col].kind != 0xff);
        puzzle->grid[row][col].kind = (dos_char)slot;
        if (slot_is_new_game())
            puzzle->grid[row][col].rotation = (dos_char)(game_random_next(&game->random) % 4);
        else
            puzzle->grid[row][col].rotation = 0;
    }
    hud_draw_meter(puzzle->pieces);
    return puzzle->pieces == 0xc;
}


/* ---- F_8BAB (original code at 0x8BAB) ---- */
/* Grid selection, piece placement, and completion state machine. */
dos_int puzzle_run(struct puzzle_state *puzzle)
{
 struct game_ui prior = game_active_session()->ui;
 dos_int key,quit,redraw,flash,saved_input,saved_timer,saved_mode,saved_cursor,level,stage,saved_state;
 dos_int row,col;
 quit=0;redraw=1;flash=1;stage=0;saved_state=game_active_session()->sound.track_record;
 saved_input=cur_color_index_get();saved_timer=sprite_sheet_index_get();saved_cursor=menu_list_active();saved_mode=keyboard_chain_active();
 keyboard_chain_enable();keyboard_buffer_drain();level=campaign_node_index();puzzle_display_init(puzzle);
 if(slot_is_new_game()) tutorial_hint_dialog_show(8);else tutorial_hint_dialog_show(6);
 while(!quit) {
  if(puzzle->solved) {
   puzzle_targets(puzzle);
   menu_list_disable();
   while(stage<2) {
    timer_wait_ticks(118);keyboard_buffer_drain();
    if((key=keyboard_read_blocking_hotkeys())==13) {if(++stage<2) f9440(puzzle, stage);}
    else if(key==27) stage=2;
   }
   if(saved_cursor) menu_list_enable();
   quit=1;
  }
  while(puzzle->held.kind==-1&&!quit) {
   puzzle_targets(puzzle);
   puzzle_cell_backing_swap(puzzle->row,puzzle->column,0,0);puzzle_cell_highlight_draw(puzzle->row,puzzle->column,1,0);puzzle_clear_cell(puzzle->row,puzzle->column);
   row=puzzle->row;col=puzzle->column;key=keyboard_read_blocking_hotkeys();
   choose_piece(puzzle, &key);
   switch(key) {
   case 0x148:if(--puzzle->row<0) puzzle->row=3;break;
   case 0x150:if(++puzzle->row>=4) puzzle->row=0;break;
   case 0x14b:if(--puzzle->column<0) puzzle->column=5;break;
   case 0x14d:if(++puzzle->column>=6) puzzle->column=0;break;
   case 13:
    if(puzzle->grid[puzzle->row][puzzle->column].kind==-1) sound_cue_request(23);
    else {
     puzzle->held=puzzle->grid[puzzle->row][puzzle->column];puzzle->grid[puzzle->row][puzzle->column].kind=-1;
     redraw=1;flash=1;timer_deadline_arm(118);game_scene_cue(14, SCENE_PIECE + (unsigned)puzzle->held.kind);f9402(puzzle, 1);
    }
    break;
   case 27:player_select_restart_confirm();break;
   }
   puzzle_cell_backing_swap(row,col,0,1);
   if(puzzle->held.kind==-1) puzzle_clear_cell(row,col);
   else puzzle_draw_piece(puzzle->grid[puzzle->row][puzzle->column],puzzle->row,puzzle->column);
  }
  while(puzzle->held.kind!=-1&&!quit) {
   puzzle_targets(puzzle);
   if(redraw) {
    puzzle_cell_backing_swap(puzzle->row,puzzle->column,0,0);puzzle_draw_piece(puzzle->held,puzzle->row,puzzle->column);
    puzzle_cell_backing_swap(puzzle->row,puzzle->column,1,0);puzzle_cell_highlight_draw(puzzle->row,puzzle->column,flash,1);puzzle_clear_cell(puzzle->row,puzzle->column);redraw=0;
   }
   if(timer_deadline_reached()) {
    puzzle_cell_backing_swap(puzzle->row,puzzle->column,1,1);flash=!flash;
    puzzle_cell_highlight_draw(puzzle->row,puzzle->column,flash,1);puzzle_clear_cell(puzzle->row,puzzle->column);timer_deadline_arm(118);
   }
   if(keyboard_poll_nonblocking()) {
    row=puzzle->row;col=puzzle->column;key=keyboard_read_blocking_hotkeys();
    bool placed_elsewhere = choose_piece(puzzle, &key) &&
                            (row != puzzle->row || col != puzzle->column);
    switch(key) {
    case 0x148:if(--puzzle->row<0) puzzle->row=3;break;
    case 0x150:if(++puzzle->row>=4) puzzle->row=0;break;
    case 0x14b:if(--puzzle->column<0) puzzle->column=5;break;
    case 0x14d:if(++puzzle->column>=6) puzzle->column=0;break;
    case 'F':case 'f':if(slot_is_new_game()) {if(++puzzle->held.rotation>3) puzzle->held.rotation=0;}break;
    case 13:
     if(puzzle->grid[puzzle->row][puzzle->column].kind!=-1) sound_cue_request(23);
     else {
      unsigned piece = (unsigned)puzzle->held.kind;
      puzzle->grid[puzzle->row][puzzle->column]=puzzle->held;puzzle->held.kind=-1;
      game_scene_cue(26, SCENE_PIECE + piece);f9402(puzzle, 0);
     }
     break;
    case 27:player_select_restart_confirm();break;
    }
    if(puzzle->held.kind!=-1) {puzzle_cell_backing_swap(row,col,0,1);puzzle_clear_cell(row,col);}
    else {
     puzzle_cell_backing_swap(row,col,placed_elsewhere ? 0 : 1,1);puzzle_clear_cell(row,col);
     if (placed_elsewhere) {
      puzzle_draw_piece(puzzle->grid[puzzle->row][puzzle->column],puzzle->row,puzzle->column);
      puzzle_clear_cell(puzzle->row,puzzle->column);
     }
     if((puzzle->solved=(dos_char)puzzle_check_solved(puzzle))) {keyboard_buffer_drain();f9440(puzzle, stage);puzzle_draw_tray_piece(puzzle, level);sound_stop_reset();sound_cue_request(27);}
    }
    redraw=1;
   }
  }
 }
 tutorial_hint_dialog_show(7);puzzle_free_resources(puzzle);gfx_color_select(saved_input);sprite_sheet_select(saved_timer);
 if(!saved_mode) keyboard_chain_disable();
 keyboard_buffer_drain();resource_record_cache_reset(saved_state);game_active_session()->ui = prior;return puzzle->solved;
}


/* ---- F_90A6 (original code at 0x90A6) ---- */
dos_int puzzle_display_init(struct puzzle_state *puzzle)
{
    struct archive_state *archive = &game_active_session()->archive;
    dos_int n, k;
    dos_int i, j;

    n = campaign_node_index();
    resource_load_record_alloc(tick_div8() * 2 + slot_is_new_game() + 4201, &puzzle->tray_art);
    resource_load_record(4159);
    gfx_blit_bitmap(8, 16, archive->decoded);
    gfx_wipe_rect(8, 16, 304, 144, 8, 202);
    resource_load_record(tick_div8() * 8 + campaign_node_index() + slot_is_new_game() * 4 + 4161);
    gfx_blit_bitmap(0, 344, archive->decoded + dos_rd16(archive->decoded) + 2);
    gfx_copy_rect(140, 44, archive->decoded + dos_rd16(archive->decoded + 2) + 2, 0);
    for (k = 0; k < 2; k++)
        strcpy((char *)puzzle->confirm_prompt[k],
               (const char *)(archive->decoded + dos_rd16(archive->decoded + 4 + 2 * k) + 2));
    resource_load_record_alloc(4160, &puzzle->placement_prompt_art);
    if (puzzle->solved) f9440(puzzle, 1); else f9402(puzzle, puzzle->held.kind != -1);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 6; j++)
            puzzle_draw_piece(puzzle->grid[i][j], i, j);
    for (i = 0; i < n; i++)
        puzzle_draw_tray_piece(puzzle, i);
    if (puzzle->solved)
        puzzle_draw_tray_piece(puzzle, n);
    gfx_box(8, 16, 304, 144);
    return 0;
}


/* ---- F_9259 (original code at 0x9259) ---- */
/* F_9259 -- release the two far blocks at DS:0DC8 and DS:0DC4 if they are
   held.  TC 2.0 tests a far pointer against NULL by OR-ing its two halves
   (rule 16), and clearing one writes the SEGMENT half first.  The callee is
   spelled BY THE CONVENTION: the image calls IP 0F3F7h, which is the FFREE
   module's base and NOT `_farfree` -- the declared binding puts farfree at
   0F6C3h, +0x2CC into the same module. */
void puzzle_free_resources(struct puzzle_state *puzzle)
{
    if (puzzle->placement_prompt_art) {
        game_free(puzzle->placement_prompt_art);
        puzzle->placement_prompt_art = 0;
    }
    if (puzzle->tray_art) {
        game_free(puzzle->tray_art);
        puzzle->tray_art = 0;
    }
}


/* ---- F_929E (original code at 0x929E) ---- */
dos_int puzzle_draw_piece(struct puzzle_tile r, dos_int a, dos_int b)
{
    dos_int u, v;
    dos_int x, y;

    puzzle_piece_origin(a, b, &x, &y);
    if (r.kind == -1)
        gfx_wipe_rect(x, y + 186, 32, 24, x, y);
    else {
        u = (r.kind % 3) * 32;
        v = (r.kind / 3) * 24 + 344;
        switch (r.rotation) {
        case 0: gfx_wipe_rect(u, v, 32, 24, x, y); break;
        case 1: gfx_copy_rect_flip_h(u, v, 32, 24, x, y); break;
        case 2: gfx_copy_rect_flip_hv(u, v, 32, 24, x, y); break;
        case 3: gfx_copy_rect_flip_v(u, v, 32, 24, x, y); break;
        }
    }
    return 0;
}


/* ---- F_93AA (original code at 0x93AA) ---- */
dos_int puzzle_draw_tray_piece(const struct puzzle_state *puzzle, dos_int i)
{
    gfx_copy_rect(0x108, 27 + (i << 5), puzzle->tray_art + dos_rd16(puzzle->tray_art + 2 * i) + 2, 0);
    gfx_box(0x108, 27 + (i << 5), 28, 24);
    return 0;
}


/* ---- F_9402 (original code at 0x9402) ---- */
void f9402(const struct puzzle_state *puzzle, dos_int i)
{
    dos_int flag;
    flag = i && !slot_is_new_game();
    hud_prompt_message_draw((dos_char *)(puzzle->placement_prompt_art + dos_rd16(puzzle->placement_prompt_art + 2 * i) + 2), flag);
}


/* ---- F_9440 (original code at 0x9440) ---- */
dos_int f9440(struct puzzle_state *puzzle, dos_int i)
{
    hud_prompt_confirm_draw(puzzle->confirm_prompt[i], 0, 11, 1, 1);
    return 0;
}


/* ---- F_9466 (original code at 0x9466) ---- */
dos_int puzzle_cell_backing_swap(dos_int a, dos_int b, dos_int c, dos_int d)
{
    dos_int x, y;
    dos_int u, v;
    if (b < 3) { x = b * 36 + 26; y = a * 28 + 41; }
    else { b -= 3; x = (b << 5) + 138; y = a * 24 + 52; }
    switch (c) {
    case 0: u = 96; v = 0x158; break;
    case 1: u = 140; v = 0x158; break;
    default: u = 0; v = 0; break;
    }
    if (!d) gfx_wipe_rect(x, y, 42, 30, u, v);
    else gfx_wipe_rect(u, v, 42, 30, x, y);
    return 0;
}


/* ---- F_950C (original code at 0x950C) ---- */
dos_int puzzle_cell_highlight_draw(dos_int a, dos_int b, dos_int c, dos_int d)
{
    dos_int y, w, h, old, n1, n2, n3;
    dos_int i, x;
    puzzle_piece_origin(a, b, &x, &y);
    w = 32; h = 24;
    old = cur_color_index_get();
    n1 = c ? 2 : 0;
    n2 = d ? 5 : 0;
    n3 = d ? 2 : 0;
    if (game_active_session()->surface.display == 2) gfx_color_select(3);
    else if (game_active_session()->surface.display == 3) gfx_color_select(0);
    else gfx_color_select(4);
    for (i = 0; i < n1; i++) { w += 2; h += 2; rect_border_draw(--x, --y, w, h); }
    gfx_color_select(8);
    for (i = 0; i < n2; i++) gfx_vline(x + w + i, y + 2, h);
    for (i = 0; i < n3; i++) gfx_bar(x + 5, y + h + i, w);
    gfx_color_select(old);
    return 0;
}


/* ---- F_963E (original code at 0x963E) ---- */
dos_int puzzle_clear_cell(dos_int a, dos_int b)
{
    dos_int x;
    dos_int y;
    if (b < 3) { x = b * 36 + 26; y = a * 28 + 41; }
    else { b -= 3; x = (b << 5) + 138; y = a * 24 + 52; }
    gfx_box(x, y, 42, 30);
    return 0;
}


/* ---- F_969D (original code at 0x969D) ---- */
dos_int puzzle_check_solved(struct puzzle_state *puzzle)
{
    dos_int r, n;
    dos_int i, j;
    r = 1;
    switch (puzzle->grid[0][3].rotation) {
    case 0:
        for (i = 0, n = 0; i < 4; i++)
            for (j = 3; j < 6; j++, n++)
                if (puzzle->grid[i][j].kind != n || puzzle->grid[i][j].rotation != 0) r = 0;
        break;
    case 1:
        for (i = 0, n = 0; i < 4; i++)
            for (j = 5; j >= 3; j--, n++)
                if (puzzle->grid[i][j].kind != n || puzzle->grid[i][j].rotation != 1) r = 0;
        break;
    case 2:
        for (i = 3, n = 0; i >= 0; i--)
            for (j = 5; j >= 3; j--, n++)
                if (puzzle->grid[i][j].kind != n || puzzle->grid[i][j].rotation != 2) r = 0;
        break;
    case 3:
        for (i = 3, n = 0; i >= 0; i--)
            for (j = 3; j < 6; j++, n++)
                if (puzzle->grid[i][j].kind != n || puzzle->grid[i][j].rotation != 3) r = 0;
        break;
    }
    return r;
}
