/* game.c -- src/GAME.C: turn loop, terrain, level driver, boot and campaign
 * flow.  One translation unit; the sections below were the separate member
 * sources of grouped module C_3A75_4A93 and keep their original ids.
 *
 * PORT (per docs/portable/tu-port-agent-brief.md, this file's specific
 * instructions):
 *  - `main` -> `game_main` (kept void; the historical function never sets
 *    AX before its single `ret`, so no return value was ever read).
 *  - boot_init_seed_rand: `srand(biostime(0,0L))` -> `srand((dos_uint)
 *    dosio_bios_ticks())`; `dos_critical_error_install()` and `asm sti`
 *    dropped outright (no portable equivalent, DOS-only); `ui_gfx_alloc()`
 *    -> `resource_staging_init()`.
 *  - blitter_patch_variant's body becomes a no-op: the portable gfx layer
 *    already selects its driver by display_mode (docs/portable/
 *    architecture.md "Video model"), so there is nothing left to patch.
 *  - video_alloc_framebuffer's one call site is replaced by
 *    gfx_framebuffer_init(); color_lookup_tables_init(); and the palette
 *    load.  src/VIDEO.C's own video_alloc_framebuffer (read to confirm the
 *    exact rule) loads the palette only for two of the five selectors:
 *    `if (display_mode == 5) video_load_palette(g11e); else if
 *    (display_mode == 4) video_load_palette(g41e);` -- selectors 1/2/3
 *    load no palette here at all, so this is reproduced as the same
 *    two-armed if/else-if, not a ternary that would wrongly load g41e for
 *    every non-5 mode.
 *
 * generator type issues (report):
 *  - b4374 (alias g4374, DS:4374): GAME.C itself declares this address
 *    two different ways in two local scopes -- `unsigned char g4374[]`
 *    (menu_backdrop_paint, used as a >=10000-byte buffer base) and
 *    `unsigned char b4374` (level_driver_run, used as a scalar flags
 *    byte, `b4374 & 0x80`).  game_state.h picked the array reading
 *    (`dos_uchar b4374[1]`), so the buffer-base uses (bare `g4374`) need
 *    no change, but the one scalar use needs `game_active_session()->board.layout.terrain_and_facing` to read the byte
 *    value instead of decaying to a pointer -- done below.
 *  - g0b3ae (actor_record_table): RESOLVED -- was declared dos_uchar[1]
 *    (only one byte of unambiguous evidence from its own undimensioned
 *    historical extern) while used as the base of a 0xbb8-byte setmem/
 *    movmem span here; regenerated as dos_uchar[385] (manual override,
 *    tools/portable/datagen_overrides.json) with actor_state_table now a
 *    struct-view macro into it.  No code change needed here (setmem/
 *    movmem already just used the bare pointer).
 *  - g4374 (b4374, DS:4374): still declared dos_uchar[1] and still used as
 *    the base of a >=10000-byte movmem span (menu_backdrop_paint); same
 *    family of issue as the two resolved above, not yet fixed.  Still
 *    compiles (movmem takes an untyped pointer, no static bound check).
 */
#include "game.h"
#include "raycast.h"
#include "trace.h"

/* ---- F_3A75 (original code at 0x3A75) ---- */
/* F_3A75 -- the turn loop.  Entry 13B75; the declared /24 player-query point
   13C08 is the rect_table_hit_id() probe at offset 0x93 of this function. */
dos_int turn_loop_run(struct game_session *game)
{
    dos_int key;                            /* bp-16 */
    dos_int obj;                            /* bp-14 */
    dos_int r;                              /* bp-12 */
    dos_int dir;                            /* bp-10 */
    dos_int oy;                             /* bp-0E */
    dos_int lastobj;                        /* bp-0C */
    dos_int probe;                          /* bp-0A */
    dos_int lastcur;                        /* bp-08 */
    dos_int blink;                          /* bp-06 */
    dos_char *p;                            /* bp-04 */
    dos_int x, d;                           /* si, di */
    unsigned iteration = 0;

    game->player.jump_remaining = game->player.falling = 0;
    x = 0;
    game->player.end_panel_shown = x;
    blink = lastcur = game->raycast.active = lastobj = x;
    game->surface.queue_dirty = game->keyboard.up_released = 1;
    keyboard_chain_disable();
    EMPIRES_TRACE("turn_loop_run enter");
    for (;;) {
        if (++iteration % 200 == 1)
            EMPIRES_TRACE("turn iteration %u ticks=%lu", iteration, (unsigned long)game->clock.ticks);
        timer_deadline_arm(0x18);
        game->player.last_actor_contact = dir = key = 0;
        if (keyboard_poll_nonblocking()) {
            game->surface.queue_dirty = 0;
            key = keyboard_read_blocking_hotkeys();
            if (key == 0xd) hud_tab_next();
            else if (key == 0x1b) player_select_restart_confirm();
            game->surface.queue_dirty = 1;
        }
        if (game->debug.complete_chamber) {
            game->debug.complete_chamber = false;
            game->surface.queue_dirty = 0;
            return 1;
        }
        if (game->debug.collect_pieces) {
            game->debug.collect_pieces = false;
            while (game->puzzle.pieces < 12)
                puzzle_deal_pieces(game);
            game->board.place_puzzle_marker = 1;
            sprite_draw_cursor();
            rect_queue_flush();
            board_scroll_transition(game);
        }
        game->surface.dirty_next = game->archive.record;
        if ((obj = rect_table_hit_id((game->player.x >> 1) + 1, game->player.y + 1, 14, 0x27)) != 0 && obj != lastobj) {
            if (obj < 7) {
                record_table_delete_compact(obj);
                obj--;
                d = game->board.layout.artifact_x_half[obj];
                d <<= 1;
                oy = game->board.layout.artifact_y[obj];
                game->board.layout.artifact_boards[obj] = 0;
                game->board.place_puzzle_marker = puzzle_deal_pieces(game);
                game->surface.dirty_next = game->archive.record;
                gfx_wipe_rect(d, oy + 0x148, 0x10, 0x10, d, oy + 0xb8);
                gfx_wipe_rect(d, oy + 0xb8, 0x10, 0x10, d, oy);
                game_scene_cue(2, SCENE_ARTIFACT + (unsigned)obj + 1);
                if (game->board.place_puzzle_marker != 0) {
                    sprite_draw_cursor();
                    rect_queue_flush();
                    board_scroll_transition(game);
                }
            } else if (obj == 7) {
                energy_adjust(game->slots.active[game->slots.selected].state = 4);
                record_table_delete_compact(obj);
                d = ((dos_uchar *)game->board.room)[0x3e5];
                d <<= 1;
                oy = ((dos_uchar *)game->board.room)[0x3e6];
                game->board.room[0x3e7] = 0;
                gfx_wipe_rect(d, oy + 0x148, 0x10, 0x10, d, oy + 0xb8);
                gfx_wipe_rect(d, oy + 0xb8, 0x10, 0x10, d, oy);
                game_scene_cue(3, SCENE_ARTIFACT + 7);
            } else if (obj < 0x20) {
                p = record_field_skip_n(obj - 8);
                if (p[1] != 2) {
                    game->scene_source = (SCENE_SWITCH + (unsigned)obj) * 16;
                    board_run_unit_script(&game->beam, (dos_uchar *)p);
                    game->scene_source = 0;
                }
            } else if (obj < 0x30) {
                board_advance_unit_moves(obj - 0x20);
            }
        }
        lastobj = obj;
        if (*game->board.animated_tiles != 0) animated_tile_tick(&game->beam);
        if (game->raycast.active != 0) board_unit_script_trigger(&game->beam);
        if (input_action_held(INPUT_UP) && game->board.exit_count != 0) {
            for (obj = 0; obj < game->board.exit_count; obj++) {
                if (game->board.exit_y[obj] - 2 <= game->player.y && game->board.exit_y[obj] + 2 >= game->player.y &&
                    game->board.exit_x[obj] <= game->player.x && game->board.exit_x[obj] + 0x10 >= game->player.x) {
                    if (game->board.trial_room == 0) {
                        game->surface.queue_dirty = 0;
                        board_scan_wipe_effect(obj);
                        return 1;
                    } else {
                        game->surface.queue_dirty = 0;
                        r = anim_frame_advance(&game->trial, obj, game->puzzle.pieces);
                        if (r != 0) {
                            if (r > 0) {
                                board_scan_wipe_effect(obj);
                                return 1;
                            }
                            return 0;
                        }
                        game->surface.dirty_next = game->archive.record;
                        game->surface.queue_dirty = 1;
                        goto scanned;
                    }
                }
            }
        }
scanned:
        board_redraw_view();
        sprite_table_wipe_active();
        if (game->raycast.active != 0) sprite_slots_redraw();
        board_update_moving_records();
        if (*game->board.room_objects != 0) draw_queue_render();
        if (*game->board.animated_icons != 0) icon_list_animate_draw();
        if (input_action_held(INPUT_RIGHT)) {
            EMPIRES_TRACE("turn: right held x=%d cur=(%d,%d)", x, game->player.x, game->player.y);
            if (x == 0 || !input_action_held(INPUT_UP)) {
                x = 0;
                game->player.facing_left = x;
                if ((board_collision_span_or(game->player.x + 0x21, game->player.y + 1, 0x27) & 7) == 0) {
                    game->player.x += game->player.move_step;
                    dir = 1;
                    if (game->player.animation_frame <= 8) {
                        if (++game->player.animation_frame > 8) game->player.animation_frame = 1;
                    }
                }
            }
        } else if (input_action_held(INPUT_LEFT)) {
            if (x == 0 || !input_action_held(INPUT_UP)) {
                game->player.facing_left = 1;
                x = 0;
                if ((board_collision_span_or(game->player.x, game->player.y + 1, 0x27) & 7) == 0) {
                    game->player.x -= game->player.move_step;
                    dir = -1;
                    if (game->player.animation_frame <= 8) {
                        if (++game->player.animation_frame > 8) game->player.animation_frame = 1;
                    }
                }
            }
        }
        if (input_action_held(INPUT_UP) && (board_collision_span_or(game->player.x + 0x10 - (game->player.facing_left << 2), game->player.y + 1, 0x27) & 0x80) != 0) {
                if (x == 0) {
                    if (game->player.x % 8 == 0) {
                        if ((board_collision_span_or(game->player.x + 0x14, game->player.y + 1, 0x1d) & 0x80) != 0)
                            game->player.x += 4;
                        else
                            game->player.x -= 4;
                    }
                    x = 1;
                } else if ((shadow_bitmap_hit_test(game->player.x + 0xf, game->player.y - 4, 2) & 0x80) != 0) {
                    game->player.y -= 4;
                    if (++x > 2) x = 1;
                } else if ((shadow_bitmap_hit_test(game->player.x + 0xf, game->player.y - 2, 2) & 0x80) != 0) {
                    game->player.y -= 2;
                    if (++x > 2) x = 1;
                }
                game->player.move_step = 8;
                game->player.jump_remaining = 0;
                game->player.animation_frame = x + 0x13;
        } else if (input_action_held(INPUT_DOWN) && x != 0) {
            if ((shadow_bitmap_hit_test(game->player.x + 0xf, game->player.y + 0x26, 2) & 0x80) != 0) {
                game->player.y += 4;
                if (++x > 2) x = 1;
                game->player.animation_frame = x + 0x13;
            } else {
                x = 0;
            }
        }
        if (x == 0) {
            if (game->player.jump_remaining != 0) {
                if ((shadow_bitmap_hit_test(game->player.x + 8, game->player.y - 1, 9) & 7) == 0) {
                    game->player.y -= b740[game->player.jump_remaining];
                    game->player.jump_remaining--;
                    if (++game->player.animation_frame > 0xb) game->player.animation_frame = 0xb;
                    if (dir == 0) game->player.animation_frame = 0xa;
                } else {
                    game->player.jump_remaining = 0;
                }
                goto moved;
            }
            if ((shadow_bitmap_hit_test(game->player.x + 8, game->player.y + 0x2f, 9) & 7) == 0) {
                if (game->player.falling != 0) {
                    game->player.y += 8;
                } else {
                    game->player.falling = 1;
                    game->player.y += 2;
                }
                game->player.animation_frame = (dir & 1) + 0xa;
                goto moved;
            }
            if (((probe = shadow_bitmap_hit_test(game->player.x + 8, game->player.y + 0x28, 9)) & 7) == 0) {
                game->player.y += (((game->player.y + 0x30) / 8) << 3) - (game->player.y + 0x28);
                game->player.falling = 0;
                game->player.animation_frame = (dir & 1) + 0xa;
                game_scene_cue(0xb, SCENE_PLAYER);
                goto moved;
            }
            if (key == 0x20) {
                if (hud_tab_get() == 1) {
                    if ((shadow_bitmap_hit_test(game->player.x + 8, game->player.y - 1, 9) & 7) == 0) {
                        game_scene_cue(0x10, SCENE_PLAYER);
                        game->player.jump_remaining = 8;
                        game->player.animation_frame = 9;
                        game->player.move_step = dir ? 8 : 4;
                    } else goto fell;
                } else goto fell;
                goto moved;
            }
            if (input_action_held(INPUT_UP) && input_action_held(INPUT_UP_RELEASED)) {
                if ((shadow_bitmap_hit_test(game->player.x + 8, game->player.y - 1, 9) & 7) == 0) {
                    game->keyboard.up_released = 0;
                    game->player.jump_remaining = 5;
                    game->player.animation_frame = 9;
                    game->player.move_step = dir ? 8 : 4;
                    game_scene_cue(0xc, SCENE_PLAYER);
                    goto moved;
                }
            }
fell:
            if (dir != 0) {
                if (game->player.animation_frame > 8) game->player.animation_frame = 1;
            } else {
                game->player.animation_frame = 0;
            }
            if (probe & 8) {
                if (probe & 0x10) {
                    if ((board_collision_span_or(game->player.x, game->player.y + 1, 0x27) & 7) == 0) {
                        game->player.x -= game->player.move_step;
                        if (game->player.x <= -4) game->player.x = -0x11;
                    }
                } else {
                    if ((board_collision_span_or(game->player.x + 0x21, game->player.y + 1, 0x27) & 7) == 0) {
                        game->player.x += game->player.move_step;
                        if (game->player.x >= 0x130) game->player.x = 0x131;
                    }
                }
            }
            game->player.move_step = 4;
        }
moved:
        if (key == 0x20) {
            if ((obj = hud_tab_get()) == 2 && game->hud.scroll_cooldown == 0) {
                    if (hud_scroll_move(-1) != -1) {
                        game->hud.scroll_cooldown = 0x3a;
                        blink = 0;
                        game_scene_cue(0, SCENE_PLAYER);
                    } else {
                        game_scene_cue(0x11, SCENE_PLAYER);
                    }
            } else if (obj == 0 && x == 0) {
                if (game->raycast.active == 0) {
                    cursor_trail_arm();
                    game_scene_cue(0x14, SCENE_PLAYER);
                } else {
                    game_scene_cue(0x17, SCENE_PLAYER);
                }
            }
        }
        if (game->hud.scroll_cooldown == 1) game->hud.scroll_cooldown = 0;
        sprite_script_frame_driver(game);
        if (game->player.y < 0) {
            if (game->board.layout.north[game->board.room_index] != 0) {
                game->player.y = 0x90;
                if (game->board.layout.north[game->board.room_index] - 1 != game->board.room_index) {
                    game->board.room_index = game->board.layout.north[game->board.room_index] - 1;
                    game->raycast.active = lastcur = lastobj = 0;
                    board_record_index_select(&game->beam);
                }
            } else {
                game->player.y = 0;
            }
        } else if (game->player.y > 0x90) {
            if (game->board.layout.south[game->board.room_index] != 0) {
                game->player.y = 0;
                if (game->board.layout.south[game->board.room_index] - 1 != game->board.room_index) {
                    game->board.room_index = game->board.layout.south[game->board.room_index] - 1;
                    game->raycast.active = lastcur = lastobj = 0;
                    board_record_index_select(&game->beam);
                }
            } else {
                game->player.y = 0x90;
            }
        }
        if (game->player.x < -0x10) {
            if (game->board.layout.west[game->board.room_index] != 0) {
                game->player.x = 0x120;
                if (game->board.layout.west[game->board.room_index] - 1 != game->board.room_index) {
                    game->board.room_index = game->board.layout.west[game->board.room_index] - 1;
                    game->raycast.active = lastcur = lastobj = 0;
                    board_record_index_select(&game->beam);
                }
            } else {
                game->player.x = -0x10;
            }
        } else if (game->player.x > 0x130) {
            if (game->board.layout.east[game->board.room_index] != 0) {
                game->player.x = 0;
                if (game->board.layout.east[game->board.room_index] - 1 != game->board.room_index) {
                    game->board.room_index = game->board.layout.east[game->board.room_index] - 1;
                    game->raycast.active = lastcur = lastobj = 0;
                    board_record_index_select(&game->beam);
                }
            } else {
                game->player.x = 0x130;
            }
        }
#ifdef EMPIRES_ROUTE_OBSERVERS
        raycast_verify_board(&game->beam);
#endif
        if (game->raycast.active != 0) board_raycast_step(&game->beam);
        game->surface.object_tag = SCENE_PLAYER;
        if (blink != 0) {
            blink--;
            if (blink > 0x1a) {
                gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + 0x39ec), game->player.facing_left);
            } else if (blink & 1) {
                gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + game->player.animation_frame * 0x2a2), game->player.facing_left);
            }
        } else if (game->hud.scroll_cooldown != 0) {
            gfx_copy_rect(game->player.x, game->player.y, game->board.cooled_cursor, 0);
            game->hud.scroll_cooldown--;
            gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + game->player.animation_frame * 0x2a2), game->player.facing_left);
        } else {
            if (game->player.last_actor_contact != 0 && lastcur != game->player.last_actor_contact) {
            gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + 0x39ec), game->player.facing_left);
            game->surface.object_tag = 0;
            blink = 0x1e;
            game_scene_cue(1, SCENE_PLAYER);
            rect_queue_flush();
            game->surface.queue_dirty = 0;
            if (energy_adjust(-1) == 0) {
                board_record_complete();
                return 0;
            }
            game->slots.active[game->slots.selected].state = (dos_char)energy_adjust(0);
            game->surface.queue_dirty = 1;
            x = 0;
            lastcur = game->player.last_actor_contact;
            goto tail;
            } else {
            gfx_copy_rect(game->player.x, game->player.y, (const uint8_t *)(game->board.player_sprites + game->player.animation_frame * 0x2a2), game->player.facing_left);
            }
            lastcur = game->player.last_actor_contact;
        }
        game->surface.object_tag = 0;
        rect_queue_flush();
tail:
        timer_deadline_wait();
        if (game->board.trial_room != 0 && game->player.end_panel_shown == 0 && game->player.x > 0xbe) {
            roundend_flash_panel_icons();
            game->player.end_panel_shown = 1;
        }
    }
    /* Historically unreachable (the for(;;) above only ever exits through
     * an internal `return`).  PORT: dropped rather than kept as dead code
     * under an unreliable pragma -- `#pragma warning(disable:4702)` does
     * not suppress MSVC's unreachable-code diagnostic here, and the
     * brief's zero-warnings rule leaves no other option; this has no
     * behavioral effect either way since the statements below could never
     * execute: `gbc = 0; return 1;`. */
}


/* ---- F_4517 (original code at 0x4517) ---- */
void board_terrain_resources_load(dos_int di)
{
    struct board_state *board = &game_active_session()->board;
    dos_char *d;
    dos_int i;

    if (board->terrain_index == di)
        return;
    board->terrain_index = di;
    resource_load_record(di + 0x1015);
    d = (dos_char *)(game_active_session()->archive.decoded + 2);
    for (i = 0; i < 5; i++, d += 0x31b)
        movmem(d, board->exit_markers + i * 0x319, 0x319);
    /* PORT: a74a2 is generated as `dos_char a74a2[6][187]` (2D, matching
     * BOARD.C's own `char a74a2[][0xbb]` extern); this file's OWN local
     * extern declared it flat (`char a74a2[];`, GAME.C:407) and indexed by
     * hand (`a74a2 + i*0xbb`) -- rewritten as row indexing a74a2[i], the
     * generated type. */
    for (i = 0; i < 6; i++, d += 0xbd)
        movmem(d, board->solid_tiles[i], 0xbb);
    movmem(d, board->terrain_backdrop, 0xad2);
    resource_load_record_into(di + 0x1019, (uint8_t *)board->terrain_sprite_data);
    i = 0;
    /* PORT: `((unsigned far *)g99d6)[i]` reinterprets a byte buffer through
     * a wider pointer type -- dos_types.h: "never reinterpret buffers
     * through wider pointer types"; use the little-endian word reader
     * instead (the historical table is an array of 16-bit offsets). */
    for (; i < g724[board->terrain_index]; i++)
        board->terrain_tiles[i] = board->terrain_sprite_data + dos_rd16((const uint8_t *)(board->terrain_sprite_data + i * 2)) + 2;
    for (; i < 0x28; i++)
        board->terrain_tiles[i] = board->terrain_tiles[0];
}


/* ---- F_462E (original code at 0x462E) ---- */
/* F_462E -- paint the title/menu backdrop for the current mode.  si is the
   mode, di the row offset chosen by the two-term disjunction at 4698. */
void menu_backdrop_paint(void)
{
    struct board_state *board = &game_active_session()->board;
    struct archive_state *archive = &game_active_session()->archive;
    dos_int m, d;

    menu_resources_load();
    if (value_parity(game_active_session()->campaign.node))
        m = 0x14;
    else
        m = game_active_session()->campaign.node / 2;
    if (m == 0x15)
        resource_load_record(0x42);
    else
        resource_load_record(m + 0x1000);
    if (m == 0x14) {
        movmem(archive->decoded, &board->layout, 0x2750);
        setmem(board->actors.bytes, 0xbb8, 0);
    } else {
        if (slot_is_new_game() == 0 || m > 0x14)
            d = 0;
        else
            d = 0x330c;
        movmem(archive->decoded + d + 2, &board->layout, 0x2750);
        movmem(archive->decoded + d + 0x2754, board->actors.bytes, 0xbb8);
    }
    if (m < 0x14)
        board_terrain_resources_load(board->layout.terrain_and_facing & 0x7f);
    board->room = (dos_char *)&board->layout.rooms[board->room_index = 0];
}


/* ---- F_4713 (original code at 0x4713) ---- */
/* F_4713 -- the level driver: set the map geometry, build the view, then run
   the turn loop in F_3A75 and hand back its result.  No frame at all (no
   parameters, no locals, one register variable), which is what -k- gives. */
dos_int level_driver_run(struct game_session *game)
{
    EMPIRES_TRACE("level_driver_run node=%d", game->campaign.node);
    dos_int r;
    game_scene_cut();

    menu_backdrop_paint();
    menu_list_source_set_default();
    game_ui_chamber();
    game->player.x = game->board.layout.start_x;
    game->player.x <<= 1;
    game->player.x = ((game->player.x + 3) >> 2) << 2;
    game->player.y = game->board.layout.start_y;
    /* PORT: b4374 is generated as dos_uchar[1] (array); the scalar byte
     * read needs the explicit [0] -- see file header "generator type
     * issues". */
    if (game->board.layout.terrain_and_facing & 0x80) game->player.facing_left = 1;
    else game->player.facing_left = 0;
    game->hud.scroll_cooldown = game->board.place_puzzle_marker = game->player.animation_frame = 0;
    if (value_parity(game->campaign.node)) {
        game->board.exit_count = 3;
        /* PORT: g8bea/g8bf4 are still #define aliases for the WHOLE xa/ya
         * arrays (`#define g8bea xa`), not scalars, so they cannot appear
         * on the left of `=` directly -- xa[0]/ya[0] spell the same
         * DS:8BEA/DS:8BF4 storage the historical scalar assignment
         * targeted.  g8bec/g8bee/g8bf6/g8bf8 (unlike g8bea/g8bf4) ARE now
         * proper element-alias macros (xa[1]/xa[2]/ya[1]/ya[2], following
         * the xa[5]/ya[5] regeneration -- see file header), so they are
         * used bare below, matching the historical spelling exactly. */
        game->board.exit_x[0] = game->board.exit_x[1] = game->board.exit_x[2] = 0xf4;
        game->board.exit_y[0] = 0x12;
        game->board.exit_y[1] = 0x42;
        game->board.exit_y[2] = 0x72;
        game->board.trial_room = 1;
        board_redraw_paint(&game->beam);
        roundend_round_setup(game, game->campaign.node >> 1);
    } else {
        game->board.exit_count = game->board.trial_room = 0;
        puzzle_clear_grid(&game->puzzle);
        hud_scroll_reset();
        board_redraw_paint(&game->beam);
    }
    if (game->board.recorded_room == 0) {
        gfx_color_select(1);
        gfx_clear_rect(8, 0x10, 0x130, 0x90);
    }
    anim_step_loop(8, 0xc8, 0x130, 0x90, 8, 0x10);
    board_actors_draw(0);
    sprite_draw_cursor();
    hud_panel_open(game->puzzle.pieces);
    gfx_box(0, 0, 0x140, 0xc8);
    if (tick_div8() != 4 && (game->campaign.node & 7) == 0) {
        tutorial_hint_dialog_show(0);
        tutorial_hint_dialog_show(1);
        if (tick_div8() == 1) tutorial_hint_dialog_show(2);
        else if (tick_div8() == 2) tutorial_hint_dialog_show(3);
    }
    game->sound.repeat_flag = 1;
    if (value_parity(game->campaign.node) == 0) {
        if (tick_div8() != 4)
            resource_record_cache_reset((tick_div8() << 2) + (game->campaign.node & 2) + 0x1073);
        else
            resource_record_cache_reset((campaign_node_index() << 2) + 0x1073);
    }
    r = turn_loop_run(game);
    if (r != 0 && game->campaign.node == 0x27) {
        r = level_play_chapter(game);
        game->campaign.node = 0x27;
    }
    return r;
}


/* ---- F_48BE (original code at 0x48BE) ---- */
/* F_48BE -- historically patched the blitter at IP 0x039C in place with the
 * variant record for the current display mode.  PORT: no-op -- the
 * portable gfx layer selects its driver by display_mode directly (see
 * docs/portable/architecture.md "Video model"), so there is no blitter
 * jump table left to patch. */
void blitter_patch_variant(void)
{
}


/* ---- F_490D (original code at 0x490D) ---- */
/* F_490D -- boot init.  Entry 14A0D, 54 bytes.  A straight-line sequence
   of twelve calls, no branches. */
void boot_init_seed_rand(struct game_session *game)
{
#ifdef EMPIRES_CLASSIC_PROOF
    game_random_seed(&game->random, game->hosted ? game->host_seed : (dos_uint)dosio_bios_ticks());
#else
    game_random_seed(&game->random, game->host_seed);
#endif
    timer_irq_install();
    /* PORT: dos_critical_error_install() dropped -- DOS-only, no portable
     * equivalent (tu-porting-rules.md sec 4). */
    resource_staging_init();               /* PORT: ui_gfx_alloc() -> resource_staging_init() */
    blitter_patch_variant();
    /* PORT: video_alloc_framebuffer() -> gfx_framebuffer_init() +
     * color_lookup_tables_init() + the palette load src/VIDEO.C's own
     * video_alloc_framebuffer performs (see file header comment for the
     * exact two-armed rule, verified against src/VIDEO.C). */
    gfx_framebuffer_init();
    color_lookup_tables_init();
    if (game_active_session()->surface.display == 5)
        video_load_palette(g11e);
    else if (game_active_session()->surface.display == 4)
        video_load_palette(g41e);
    player_record_load_publish();
    keyboard_irq_install();
    /* PORT: `asm sti` dropped -- DOS interrupt-flag mechanics, no portable
     * equivalent (tu-porting-rules.md sec 5's `__sti__()`/`enable()` row). */
    resource_stripe_table_load();
    sprite_load_boot_sheets();
    sprite_sheet_select(0);
}


/* ---- F_4943 (original code at 0x4943) ---- */
void campaign_chapter_advance(struct game_session *game, dos_int i)
{
    game->slots.active[game->slots.selected].resume_round = (dos_char)(i + 1);
    game->campaign.node = game->slots.active[game->slots.selected].round_progress[i] * 2 + i * 8;
    game->board.recorded_room = -1;
    while (1) {
        if (value_parity(game->campaign.node)) {
            if (!level_driver_run(game))
                game->campaign.node -= 2;
            else {
                game->slots.active[game->slots.selected].round_progress[i]++;
                if ((game->campaign.node & 7) == 7)
                    break;
            }
        } else {
            while (!level_driver_run(game))
                ;
        }
        game->campaign.node++;
    }
}


/* ---- F_49E3 (original code at 0x49E3) ---- */
void game_shutdown(void)
{
    sound_stop_reset();
    sound_voices_reset();
    keyboard_irq_restore();
    timer_irq_restore();
    resource_staging_shutdown();
    resource_archives_close();
}


/* ---- F_49F0 (original code at 0x49F0) ---- */
/* F_49F0 -- "THE GAME": the top-level sequencer that calls the intro driver
   intro_run_chapter (157C6) and then runs the per-level record sequence.  Entry 14AF0,
   163 bytes, 16 activations per cold boot. */
void game_run(struct game_session *game)
{
    dos_int n;                              /* bp-2 */
    dos_int s, d;                           /* si, di */
    jmp_buf abort_target;

    game_ui_begin(EMPIRES_TITLE);
    game_scene_cut();
    game_ui_target(EMPIRES_CONTINUE, 0, 0, 0, 320, 200);
    if (intro_run_chapter() == -1) return;
    hud_arena_init();
    game->campaign.abort_target = &abort_target;
    switch (setjmp(abort_target)) {
    case GAME_RESTART: d = GAME_RESTART; break;
    case GAME_RETURN_MAP: d = GAME_RETURN_MAP; break;
    case GAME_EXIT: d = GAME_EXIT; break;
    default: d = GAME_FRESH; break;
    }
    s = -1;
    ui_overlay_reset();
    sound_request_count_clear();
    puzzle_free_resources(&game->puzzle);
    if (d == GAME_EXIT) return;
    if (d < GAME_RETURN_MAP) {   /* GAME_FRESH or GAME_RESTART */
        if (slot_menu_run() == -1) return;
        energy_set(game->slots.active[game->slots.selected].state);
        if ((n = game->slots.active[game->slots.selected].resume_round) != 0) {
            n--;
            campaign_chapter_advance(game, s = n);
        }
    }
    while (s != 4) {
        s = player_select_run(s);
        campaign_chapter_advance(game, s);
    }
    slot_archive_and_delete();
}


/* Phase 11: the only longjmp in the port (see game_flow.h). */
void game_abort(enum GameRunResult how)
{
    longjmp(*game_active_session()->campaign.abort_target, (int)how);
}

/* ---- F_4A93 (original code at 0x4A93) ---- */
/* F_4A93 -- main() (renamed game_main() -- rule: keep historical function
   names except main in GAME.C).  Entry 14B93, 20 bytes.  A straight-line
   sequence of five calls: video_mode_select() gates whether the rest ever
   runs (init failure -> immediate return with no side effects on the four
   other calls), then boot_init_seed_rand (boot init), game_run (the game),
   game_shutdown (shutdown), video_set_text_mode (exit).  No MOV sets ax
   before the single ret historically, so no "return <value>" appears; kept
   void here. */
void game_main(void)
{
    struct game_session *game = game_active_session();
#ifdef EMPIRES_CLASSIC_PROOF
    if (!game->hosted && !video_mode_select()) return;
#endif
    boot_init_seed_rand(game);
    game_run(game);
    game->campaign.abort_target = NULL;
    game_shutdown();
#ifdef EMPIRES_CLASSIC_PROOF
    video_set_text_mode();
#endif
}
