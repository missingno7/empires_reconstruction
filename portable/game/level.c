/* level.c -- portable port of src/LEVEL.C: level play (display init,
 * movement loop, chapter driver).
 * One translation unit; the sections below were the separate member
 * sources of grouped module C_AF45_C15E and keep their original ids.
 *
 * generator sizing note: actor_record_table is generated as `dos_uchar[1]`
 * (portable/generated/game_state.h; docs/portable/state-map.md's alias
 * type conflict table shows the historical extern was only ever
 * `char g0b3ae[]`, undimensioned).  This file indexes it far past one byte
 * (as a flat struct-actor_rec array, `actor_record_table[i*32+7]` for i up
 * to 11) exactly as the historical code did -- reported to the supervisor
 * as a generator undersizing issue (the real object needs to be at least
 * ~360 bytes); using the generated symbol here reproduces the historical
 * indexing arithmetic unchanged (no semantics differ), but the DECLARED
 * bound of 1 byte is unsafe until the generator is fixed.
 */
#include "game.h"
#include "gfx_tween.h"
#include "port_debug.h"
#include "raycast.h"
#include "game_wait.h"

/* ---- F_AF45 (original code at 0xAF45) ---- */
dos_int menu_wait_key_animated(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    gfx_wipe_rect(slots->sign_in_frame * 0x12, 0x190, 0x12, 0x21, 0x04, 0x55);
    gfx_copy_rect_flip_h(0x04, 0x55, 0x12, 0x21, 0x12a, 0x55);
    gfx_wipe_rect(0x04, 0x55, 0x12, 0x21, 0x04, 0x11d);
    gfx_wipe_rect(0x12a, 0x55, 0x12, 0x21, 0x12a, 0x11d);
    gfx_box(0x04, 0x55, 0x12, 0x21);
    gfx_box(0x12a, 0x55, 0x12, 0x21);
    timer_deadline_arm(0x17);
    while (!keyboard_poll_nonblocking()) {
        if (timer_deadline_reached()) {
            if (++slots->sign_in_frame >= 3)
                slots->sign_in_frame = 0;
            gfx_wipe_rect(slots->sign_in_frame * 0x12, 0x190, 0x12, 0x21, 0x04, 0x55);
            gfx_copy_rect_flip_h(0x04, 0x55, 0x12, 0x21, 0x12a, 0x55);
            gfx_box(0x04, 0x55, 0x12, 0x21);
            gfx_box(0x12a, 0x55, 0x12, 0x21);
            timer_deadline_arm(0x17);
        }
    }
    /* The historical `return;` after the call returns whatever AX held:
       the key just read (SLOTMENU.C switches on it). */
    return keyboard_read_blocking_hotkeys();
}

static void chapter_project_sprite(struct beam_plane *plane, const struct surface_state *surface,
                                   int x, int row, int row_origin, const uint8_t *sprite)
{
    beam_plane_place_sprite(plane, x, row - row_origin, sprite,
                            surface->clip_left_pair * 2, surface->clip_top - row_origin,
                            (surface->clip_right_pair + 1) * 2,
                            surface->clip_bottom - row_origin + 1);
}

/* ---- F_B09A (original code at 0xB09A) ---- */
dos_int fb09a(struct game_session *game)
{
    struct surface_state *surface = &game->surface;
    beam_plane_reset(&game->chapter_base_material, surface->display == 5);
    resource_load_record(0x47);
    gfx_blit_bitmap(6, 200, game->archive.decoded);
    beam_plane_paint_bitmap(&game->chapter_base_material, 6, 16, game->archive.decoded);
    game->beam = game->chapter_base_material;
    gfx_wipe_rect(6, 200, 0x134, 0x90, 6, 0x158);
    resource_load_record(0x48);
    surface->clip_bottom = 400;
    gfx_copy_rect(0x72, 0xd3, game->archive.decoded, 0);
    chapter_project_sprite(&game->beam, surface, 0x72, 0xd3, 184, game->archive.decoded);
    surface->clip_bottom = 0x9f;
    gfx_wipe_rect(6, 200, 0x134, 0x90, 6, 16);
    return 0;   /* PORT: value unused (K&R implicit int) */
}

/* ---- F_B122 (original code at 0xB122) ----
 * Expand the board descriptor resources into byte-addressed far pointers.
 */
void board_resource_expand(void)
{
    struct board_state *board = &game_active_session()->board;
    dos_int i, j;
    i = 0;
    resource_load_record(0x52); memmove(board->tile_widths, game_active_session()->archive.decoded, 0x54);
    resource_load_record(0x53); memmove(board->tile_heights, game_active_session()->archive.decoded, 0x54);
    resource_load_record_alloc(0x49, (uint8_t **)&board->chapter_sheets[0]);
    for (j = 0; j < 12; j++) board->actor_bitmaps[i++] = board->chapter_sheets[0] + ((dos_int *)board->chapter_sheets[0])[j] + 2;
    resource_load_record_alloc(0x4a, (uint8_t **)&board->chapter_sheets[1]);
    for (j = 0; j < 8; j++) board->actor_bitmaps[i++] = board->chapter_sheets[1] + ((dos_int *)board->chapter_sheets[1])[j] + 2;
    resource_load_record_alloc(0x4b, (uint8_t **)&board->chapter_sheets[2]);
    for (j = 0; j < 10; j++) board->actor_bitmaps[i++] = board->chapter_sheets[2] + ((dos_int *)board->chapter_sheets[2])[j] + 2;
    resource_load_record_alloc(0x4c, (uint8_t **)&board->chapter_sheets[3]);
    for (j = 0; j < 17; j++) board->actor_bitmaps[i++] = board->chapter_sheets[3] + ((dos_int *)board->chapter_sheets[3])[j] + 2;
    resource_load_record_alloc(0x4d, (uint8_t **)&board->chapter_sheets[4]);
    for (j = 0; j < 4; j++) board->actor_bitmaps[i++] = board->chapter_sheets[4] + ((dos_int *)board->chapter_sheets[4])[j] + 2;
    resource_load_record_alloc(0x4e, (uint8_t **)&board->chapter_sheets[5]);
    board->actor_bitmaps[i++] = board->chapter_sheets[5];
    resource_load_record_alloc(0x4f, (uint8_t **)&board->chapter_sheets[6]);
    for (j = 0; j < 12; j++) board->actor_bitmaps[i++] = board->chapter_sheets[6] + ((dos_int *)board->chapter_sheets[6])[j] + 2;
    resource_load_record_alloc(0x50, (uint8_t **)&board->chapter_sheets[7]);
    for (j = 0; j < 4; j++) board->actor_bitmaps[i++] = board->chapter_sheets[7] + ((dos_int *)board->chapter_sheets[7])[j] + 2;
    resource_load_record_alloc(0x51, (uint8_t **)&board->chapter_sheets[8]);
    for (j = 0; j < 1; j++) board->actor_bitmaps[i++] = board->chapter_sheets[8] + ((dos_int *)board->chapter_sheets[8])[j] + 2;
    while (i < 84) board->actor_bitmaps[i++] = board->actor_bitmaps[0];
    board->loaded_sheets = 2;
}

/* ---- F_B3D7 (original code at 0xB3D7) ---- */
void chapter_map_backdrop_draw(void)
{
    resource_load_record(84);
    gfx_blit_bitmap(0, 0, game_active_session()->archive.decoded);
    gfx_wipe_rect(0, 0, 320, 200, 0, 200);
}

/* ---- F_B40F (original code at 0xB40F) ---- */
void level_expand_descriptors(void)
{
    struct board_state *board = &game_active_session()->board;
    dos_int i, j;
    i = 0;
    resource_load_record(0x57); memmove(board->tile_widths, game_active_session()->archive.decoded, 0x54);
    resource_load_record(0x58); memmove(board->tile_heights, game_active_session()->archive.decoded, 0x54);
    resource_load_record_alloc(0x55, (uint8_t **)&board->map_sheets[0]);
    for (j = 0; j < 2; j++) board->actor_bitmaps[i++] = board->map_sheets[0] + ((dos_int *)board->map_sheets[0])[j] + 2;
    resource_load_record_alloc(0x56, (uint8_t **)&board->map_sheets[1]);
    for (j = 0; j < 12; j++) board->actor_bitmaps[i++] = board->map_sheets[1] + ((dos_int *)board->map_sheets[1])[j] + 2;
    while (i < 84) board->actor_bitmaps[i++] = board->actor_bitmaps[0];
}

/* ---- F_B4FB (original code at 0xB4FB) ---- */
dos_int level_actor_sprite_dims_init(void)
{
    struct board_state *board = &game_active_session()->board;
    setmem(board->actor_sprite_bounds, 672, 0);
    board->actor_sprite_bounds[72] = 3;  board->actor_sprite_bounds[73] = 9;
    board->actor_sprite_bounds[74] = 13; board->actor_sprite_bounds[75] = 17;
    board->actor_sprite_bounds[76] = 6;  board->actor_sprite_bounds[77] = 9;
    board->actor_sprite_bounds[78] = 16; board->actor_sprite_bounds[79] = 17;
    board->actor_sprite_bounds[416] = 15; board->actor_sprite_bounds[417] = 5;
    board->actor_sprite_bounds[418] = 47; board->actor_sprite_bounds[419] = 34;
    board->actor_sprite_bounds[420] = 12; board->actor_sprite_bounds[421] = 5;
    board->actor_sprite_bounds[422] = 44; board->actor_sprite_bounds[423] = 34;
    return 0;   /* PORT: value unused (K&R implicit int) */
}

/* ---- F_B55E (original code at 0xB55E) ---- */
void menu_resources_free(void)
{
    struct board_state *board = &game_active_session()->board;
    game_free(board->menu_sheets[0]); game_free(board->menu_sheets[1]); game_free(board->menu_sheets[2]); game_free(board->tile_frames);
}

/* ---- F_B593 (original code at 0xB593) ---- */
void level_free_descriptor_table(void)
{
    struct board_state *board = &game_active_session()->board;
    game_free(board->chapter_sheets[0]);
    game_free(board->chapter_sheets[1]);
    game_free(board->chapter_sheets[2]);
    game_free(board->chapter_sheets[3]);
    game_free(board->chapter_sheets[4]);
    game_free(board->chapter_sheets[5]);
    game_free(board->chapter_sheets[6]);
    game_free(board->chapter_sheets[7]);
    game_free(board->chapter_sheets[8]);
    board->loaded_sheets = 0;
}

/* ---- F_B60F (original code at 0xB60F) ---- */
struct actor_rec { dos_char a, b; dos_int x, y; dos_char c, d, e; dos_char rest[23]; };

dos_int chapter_map_sprites_wipe(void)
{
    struct board_state *board = &game_active_session()->board;
    dos_int x, y;
    dos_int i, r, b;
    struct actor_rec *p;

    p = (struct actor_rec *)(board->actors.bytes + 1);
    for (i = 0; i < board->actors.bytes[0]; i++, p++) {
        if (!p->e && p->b == board->room_index) {
            r = (x = p->x) + board->tile_widths[(dos_uchar)p->c] - 1;
            b = (y = p->y) + board->tile_heights[(dos_uchar)p->c] - 1;
            if (x < 0) x = 0;
            if (y < 0) y = 0;
            if (r >= 0) gfx_wipe_rect(x, y + 200, r - x + 1, b - y + 1, x, y);
        }
    }
    return 0;   /* PORT: value unused (K&R implicit int) */
}

/* ---- F_B6CD (original code at 0xB6CD) ---- */
dos_int level_chapter_driver(struct game_session *game)
{
    dos_int i;
    gfx_tween_scene_reset();
    menu_list_disable(); hud_panel_clear();
    game->board.room_index = game->surface.queue_dirty = game->raycast.active = 0;
    game->player.last_actor_contact = 1; game->surface.clip_top = game->surface.clip_left_pair = 0; game->surface.clip_bottom = 0x1e8; game->surface.clip_right_pair = 160;
    chapter_map_backdrop_draw(); level_expand_descriptors(); board_actors_draw(0);
    gfx_box(0, 0, 320, 200); game->surface.queue_dirty = 1;
    i = 0;
    do {
        timer_deadline_arm(24);
        game->surface.dirty_next = game->archive.record;
        chapter_map_sprites_wipe();
        sprite_script_frame_driver(game);
        if (game->surface.dirty_next != game->archive.record) rect_queue_flush();
        timer_deadline_wait();
        if (++i == 200) game->sound.repeat_flag = 0;
    } while (i < 200 || game->sound.voice_mode);
    return 0;   /* PORT: value unused (K&R implicit int) */
}

/* ---- F_B772 (original code at 0xB772) ---- */
struct R_B772 { dos_char a, b; dos_int x, y; dos_char c; dos_char rest[25]; };

dos_int fb772(void)
{
    struct board_state *board = &game_active_session()->board;
    dos_int i, j;
    dos_int *q;
    dos_int n;

    board->chapter_switch = board->actors.bytes[385] = 0;
    board->chapter_actor = 13;
    n = board->actors.bytes[0];
    j = n * 32 + 1;
    for (i = 5; i <= 11; i += 2) {
        if (board->actors.bytes[i * 32 + 1] == 0 && board->actors.bytes[i * 32 + 7] == 9) {
            q = (dos_int *)(board->actors.bytes + 14 + i * 32);
            q[0] = (i - 5) / 2 * 3 + j;
            q[2] = 0;
        }
    }
    return 0;   /* PORT: value unused (K&R implicit int) */
}

/* ---- F_B7F9 (original code at 0xB7F9) ---- */
void level_display_init(struct game_session *game)
{
    dos_int x, i;

    resource_load_record(0x48); game->surface.queue_dirty = 0;
    ((dos_uchar *)game->board.actors.table.entries)[136] = 1;
    ((dos_uchar *)game->board.actors.table.entries)[200] = 1;
    ((dos_uchar *)game->board.actors.table.entries)[264] = 1;
    ((dos_uchar *)game->board.actors.table.entries)[328] = 1;
    sound_stop_reset(); game->sound.stream_flags = 1; sound_cue_request(25);
    for (x = 118; x <= 198; x += 4) {
        timer_deadline_arm(24);
        gfx_wipe_rect(x - 4, 355, 92, 117, x - 4, 27);
        gfx_copy_rect(x, 27, game->archive.decoded, 0);
        static const uint16_t positions[] = {33, 49, 65, 97, 129, 161};
        for (size_t position = 0; position < sizeof positions / sizeof positions[0]; ++position) {
            uint8_t *word = &game->board.actors.bytes[385 + 2 * positions[position]];
            dos_wr16(word, (dos_uint)(dos_rd16(word) + 4));
        }
        sprite_script_frame_driver(game); sprite_draw_cursor(); gfx_box(x - 4, 27, 96, 117); timer_deadline_wait();
    }
    game->sound.stream_flags = 0; sound_stop_reset(); sprite_draw_cursor();
    game->surface.clip_bottom = 488;
    gfx_copy_rect(x - 4, 355, game->archive.decoded, 0);
    chapter_project_sprite(&game->chapter_base_material, &game->surface,
                           x - 4, 355, 328, game->archive.decoded);
    gfx_wipe_rect(6, 344, 308, 144, 6, 200);
    game->beam = game->chapter_base_material;
    game->surface.clip_bottom = 159; game->surface.queue_dirty = 1; game->board.actors.bytes[801] = 0; resource_record_cache_reset(69);
    for (i = 0; i < 20; i++) {
        timer_deadline_arm(24);
        game->surface.dirty_next = game->archive.record;
        sprite_table_wipe_active(); sprite_script_frame_driver(game); sprite_draw_cursor();
        rect_queue_flush(); timer_deadline_wait();
    }
    for (i = 433; i <= 440; i++) game->board.room[i] = 7;
}

/* ---- F_B967 (original code at 0xB967) ---- */
void level_exit_transition_run(struct game_session *game)
{
    *game->board.room = 7;
    sprite_script_frame_driver(game);
    rect_queue_flush();
    while (!game->board.actors.bytes[801]) {
        timer_deadline_arm(24);
        game->surface.dirty_next = game->archive.record;
        sprite_table_wipe_active();
        sprite_script_frame_driver(game);
        rect_queue_flush();
        timer_deadline_wait();
    }
}

/* ---- F_B99F (original code at 0xB99F) ----
 * Board movement, jumping, collision response, and redraw loop.
 */
dos_int level_run_loop(struct game_session *game)
{
    dos_ulong deadline;
    struct gb3af_entry saved[4];
    dos_int key, hit, last, remaining, ended, delay, hurt, once;
    dos_int i, direction;

    game->board.chapter_actor = hurt = delay = ended = last = game->raycast.active = 0;
    once = game->board.chapter_switch = game->surface.queue_dirty = 1;
    remaining = 2;
    for (i = 0; i < 4; i++) movmem(&game->board.actors.table.entries[i * 2 + 4], &saved[i], 32);
    ((dos_uchar *)game->board.actors.table.entries)[g1684[game->board.chapter_actor] * 32] = 0;
    deadline = 0;
    for (;;) {
        timer_deadline_arm(24); game->player.last_actor_contact = direction = key = 0;
        if (remaining) {
            if (((dos_uchar *)game->board.actors.table.entries)[g1684[game->board.chapter_actor] * 32]) {
                game->board.chapter_actor++; if (g1684[game->board.chapter_actor] < 0) game->board.chapter_actor = 0;
                ((dos_uchar *)game->board.actors.table.entries)[g1684[game->board.chapter_actor] * 32] = 0;
            }
        } else {
            if (!ended && !game->board.actors.table.entries[24].flag) { ended = 1; delay = 20; }
            else if (delay && !--delay) {
                if (slot_is_new_game()) level_display_init(game);
                else {
                    game->surface.queue_dirty = 0;
                    slot_reset_for_new_game();
                    game->sound.repeat_flag = 0;
                    while (game->sound.voice_mode) {
                        if (game->hosted)
                            game_host_wait(GAME_WAIT_POLL, game->clock.ticks + 1);
                    }
                    game->sound.repeat_flag = 1;
                    dialog_run(&g1670); game_abort(GAME_RESTART);
                }
            }
        }
        if (keyboard_poll_nonblocking()) {
            game->surface.queue_dirty = 0; key = keyboard_read_blocking_hotkeys();
            if (key == 13) hud_tab_next(); else if (key == 27) player_select_restart_confirm();
            game->surface.queue_dirty = 1;
        }
        if (game_is_standalone() && port_debug_take_complete_chamber_request()) {
            level_exit_transition_run(game);
            game->surface.queue_dirty = 0;
            return 1;
        }
        game->surface.dirty_next = game->archive.record; board_redraw_view(); sprite_table_wipe_active();
        if (game->raycast.active) sprite_slots_redraw();
        if (game->keyboard.right) {
            game->player.facing_left = 0;
            if (!(board_collision_span_or(game->player.x + 28, game->player.y + 1, 39) & 7)) {
                game->player.x += game->player.move_step; direction = 1;
                if (game->player.animation_frame <= 8) { if (++game->player.animation_frame > 8) game->player.animation_frame = 1; }
                if (game->board.chapter_switch) {
                    for (i = 0; i < 4; i++) movmem(&saved[i], &game->board.actors.table.entries[i * 2 + 4], 32);
                    fb772();
                }
            }
        } else if (game->keyboard.left) {
            game->player.facing_left = 1;
            if (!(board_collision_span_or(game->player.x, game->player.y + 1, 39) & 7)) {
                game->player.x -= game->player.move_step; direction = -1;
                if (game->player.animation_frame <= 8) { if (++game->player.animation_frame > 8) game->player.animation_frame = 1; }
                if (game->board.chapter_switch) {
                    for (i = 0; i < 4; i++) movmem(&saved[i], &game->board.actors.table.entries[i * 2 + 4], 32);
                    fb772();
                }
            }
        }
        if (game->player.jump_remaining) {
            if (!(shadow_bitmap_hit_test(game->player.x + 8, game->player.y - 1, 9) & 7)) {
                game->player.y -= g740[game->player.jump_remaining]; game->player.jump_remaining--; if (++game->player.animation_frame > 11) game->player.animation_frame = 11;
                if (!direction) game->player.animation_frame = 10;
            } else game->player.jump_remaining = 0;
        } else if (!(shadow_bitmap_hit_test(game->player.x + 8, game->player.y + 47, 9) & 7)) {
            if (game->player.falling) game->player.y += 8; else { game->player.falling = 1; game->player.y += 2; }
            game->player.animation_frame = (direction & 1) + 10;
        } else if (!(shadow_bitmap_hit_test(game->player.x + 8, game->player.y + 40, 9) & 7)) {
            game->player.y += ((game->player.y + 48) / 8) * 8 - (game->player.y + 40); game->player.falling = 0;
            game->player.animation_frame = (direction & 1) + 10; sound_cue_request(11);
        } else if (key == 32) {
            if (hud_tab_get() == 1) {
                if (!(shadow_bitmap_hit_test(game->player.x + 8, game->player.y - 1, 9) & 7)) {
                    sound_cue_request(16); game->player.jump_remaining = 8; game->player.animation_frame = 9; game->player.move_step = direction ? 8 : 4;
                } else goto walk;
            } else goto walk;
        } else if (game->keyboard.up && game->keyboard.up_released && !(shadow_bitmap_hit_test(game->player.x + 8, game->player.y - 1, 9) & 7)) {
            game->keyboard.up_released = 0; game->player.jump_remaining = 5; game->player.animation_frame = 9; game->player.move_step = direction ? 8 : 4; sound_cue_request(12);
        } else {
walk:
            if (direction) { if (game->player.animation_frame > 8) game->player.animation_frame = 1; } else game->player.animation_frame = 0;
            game->player.move_step = 4;
            if (game->player.y < 70 && game->player.x > 90 && game->player.x < 210) {
                level_exit_transition_run(game); game->surface.queue_dirty = 0; return 1;
            }
        }
        if (key == 32) {
            if ((i = hud_tab_get()) == 2 && !game->hud.scroll_cooldown) {
                if (hud_scroll_move(-1) != -1) { game->hud.scroll_cooldown = 58; hurt = 0; sound_cue_request(0); }
                else sound_cue_request(17);
            } else if (!i) {
                if (!game->raycast.active) { cursor_trail_arm(); sound_cue_request(20); }
                else sound_cue_request(23);
            }
        }
        if (game->hud.scroll_cooldown == 1) game->hud.scroll_cooldown = 0;
        sprite_script_frame_driver(game);
        if (once && !game->board.chapter_switch && game->board.actors.table.entries[12].flag) {
            game->board.actors.table.entries[12].rest[7] = 1; once = 0;
            game->surface.clip_bottom = 400;
            gfx_copy_rect(160, 274, (const uint8_t *)game->board.actor_bitmaps[29], 0);
            chapter_project_sprite(&game->beam, &game->surface,
                                   160, 274, 184, (const uint8_t *)game->board.actor_bitmaps[29]);
            game->surface.clip_bottom = 159;
        }
        if (game->player.last_actor_contact && last != game->player.last_actor_contact) hit = game->board.actors.bytes[0] - game->player.last_actor_contact; else hit = -1;
        last = game->player.last_actor_contact;
        if (game->player.x < 8) game->player.x = 8; else if (game->player.x > 272) game->player.x = 272;
#ifdef EMPIRES_ROUTE_OBSERVERS
        raycast_verify_board(&game->beam);
#endif
        if (game->raycast.active) board_raycast_step(&game->beam);
        game->surface.tween_tag = GFX_TWEEN_TAG_PLAYER;   /* frame interpolation: the player draws below (observer tag, see gfx_tween.h) */
        if (hurt) {
            hurt--;
            if (hurt > 26) gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + 14828), game->player.facing_left);
            else if (hurt & 1) gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + game->player.animation_frame * 674), game->player.facing_left);
        } else if (game->hud.scroll_cooldown) {
            gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)game->board.cooled_cursor, 0); game->hud.scroll_cooldown--;
            gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + game->player.animation_frame * 674), game->player.facing_left);
        } else if (hit > 4 && hit <= 11) {
            gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + 14828), game->player.facing_left);
            game->surface.tween_tag = 0;
            hurt = 30; sound_cue_request(1); rect_queue_flush(); game->surface.queue_dirty = 0;
            if (energy_adjust(-2) <= 0) { board_record_complete(); return 0; }
            game->surface.queue_dirty = 1; goto frame_end;
        } else gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + game->player.animation_frame * 674), game->player.facing_left);
        game->surface.tween_tag = 0;
        if (hit == 13) {
            if (timer_poll() > deadline) {   /* busy-poll site: see timer_poll() */
                game->player.jump_remaining = game->board.actors.table.entries[13].flag = 0;
                if (--remaining < 0) remaining = 0;
                if (!remaining && !slot_is_new_game()) { rect_queue_flush(); resource_record_cache_reset(69); goto frame_end; }
            }
            deadline = game->clock.ticks + 500;
        }
        rect_queue_flush();
frame_end:
        timer_deadline_wait();
    }
    /* PORT: the historical source had an unreachable `gbc=0;return 1;`
     * epilogue after this point (the infinite for(;;) above only ever
     * exits via the returns inside it); dropped here since /W4 (C4702)
     * flags it and no code path can ever reach it, in the original or
     * the port. */
}

/* ---- F_C0E0 (original code at 0xC0E0) ---- */
dos_int level_play(struct game_session *game)
{
    dos_int r;
    game->surface.queue_dirty = game->raycast.active = 0;
    game->board.room = (dos_char *)game->board.layout.rooms[game->board.room_index = 1].bytes;
    game->player.last_actor_contact = 1;
    menu_resources_free();
    fb09a(game);
    board_resource_expand();
    level_actor_sprite_dims_init();
    board_actors_draw(0);
    game->player.x = 16; game->player.y = 112; game->player.facing_left = 0;
    sprite_draw_cursor();
    gfx_box(8, 16, 304, 144);
    resource_record_cache_reset(67);
    r = level_run_loop(game);
    level_free_descriptor_table();
    return r;
}

/* ---- F_C15E (original code at 0xC15E) ---- */
dos_int level_play_chapter(struct game_session *game)
{
    hud_scroll_reset();
    if (!slot_is_new_game()) hud_scroll_move(-3); else hud_scroll_move(-4);
    beam_plane_reset(&game->beam, false);
    game->campaign.node = 42; game->board.exit_count = 0;
    menu_backdrop_paint();
    if (!level_play(game)) return 0;
    level_chapter_driver(game);
    sound_voices_reset();
    return 1;
}
