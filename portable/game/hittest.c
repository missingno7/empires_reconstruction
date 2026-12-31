/* src/HITTEST.C: Tile and sprite hit testing. */
#include "game.h"
#include "gfx_tween.h"
#include "raycast.h"

struct B3 { dos_uchar a, b, c; };

/* ---- F_5A3B (original code at 0x5A3B) ---- */
/* F_5A3B -- arm the 0x18-slot cursor/marker trail at the current hot spot,
   but only when that spot is inside the play window.  The four-term guard
   is an OR of the four out-of-window tests with a plain `return`, so the
   last term is inverted and jumps INTO the body while the fall-through is
   the return's jump to the epilogue. */
void cursor_trail_arm()
{
    struct raycast_state *raycast = &game_active_session()->raycast;
    dos_int i, x, y;

    raycast->newest = 0x17;
    x = game_active_session()->player.x + 0x10;
    y = game_active_session()->player.y + 4;
    if (x < 8 || x > 0x137 || y < 0x10 || y > 0x9f)
        return;
    for (i = 0; i < 0x18; i++) {
        raycast->x[i] = x;
        raycast->y[i] = y;
    }
    if (game_active_session()->player.facing_left)
        raycast->direction = 9;
    else
        raycast->direction = 3;
    raycast->delta_index = 0;
    raycast->remaining = 0x18;
    raycast->active = 1;
    raycast->reflected = 0;
}


/* ---- F_5AC3 (original code at 0x5AC3) ---- */
/* F_5AC3 -- the beam walk: step the ray eight times through the tile grid,
   test each step against the shadow bitmap and the object list, then rebuild
   the dirty rectangle from the 24 recorded points. */
void board_raycast_step(const struct beam_plane *beam)
{
    struct surface_state *surface = &game_active_session()->surface;
    struct board_state *board = &game_active_session()->board;
    dos_int savemode;                       /* bp-1A */
    dos_int i;                              /* bp-18 */
    dos_int fx;                             /* bp-16 */
    dos_int fy;                             /* bp-14 */
    dos_int dx;                             /* bp-12 */
    dos_int dy;                             /* bp-10 */
    dos_int cell;                           /* bp-0E */
    dos_int recheck;                        /* bp-0C */
    dos_int obj;                            /* bp-0A */
    dos_int hit;                            /* bp-08 */
    dos_int live;                           /* bp-06 */
    struct B3 b;                            /* bp-04 .. bp-02 */
    dos_int x, y;                  /* si, di */

    recheck = 1;
    live = 0;
    savemode = cur_color_index_get();
    game_active_session()->raycast.unit_triggered = 0;
    x = game_active_session()->raycast.x[game_active_session()->raycast.newest];
    y = game_active_session()->raycast.y[game_active_session()->raycast.newest];
    fx = x & 7;
    fy = y & 7;
    cell = ((y >> 3) - 2) * 0x26 + (x >> 3) - 1;
    for (i = 0; i < 8; i++) {
        if (x != 0) {
            /* PORT: `((int far *)((char far *)wig + raycast_beam_direction_index
               * 0x18))[gc0b0]` -- wig is `int wig[24][12]` historically
               (include/GC316... actually include/G0DCC.H is unrelated; see
               docs/portable/state-map.md "Porting notes": the true DATA
               image only backs 12 rows, so the generator clips the outer
               dimension to 12 (`dos_int wig[12][12]`, portable/generated/
               game_data.h), stride unchanged at 24 bytes/12 dos_int per row.
               A row is 12 dos_int = 24 bytes, so
               `(char far *)wig + idx*0x18` is exactly `&wig[idx][0]`, and
               indexing that as `(int far *)...[k]` is `wig[idx][k]` --
               confirmed equivalent.  raycast_beam_direction_index is kept in
               0..11 by the wrap loop below, matching the clipped 12 rows. */
            dx = wig[game_active_session()->raycast.direction][game_active_session()->raycast.delta_index];
            game_active_session()->raycast.delta_index++;
            dy = wig[game_active_session()->raycast.direction][game_active_session()->raycast.delta_index];
            game_active_session()->raycast.delta_index++;
            if (game_active_session()->raycast.delta_index >= 12) game_active_session()->raycast.delta_index = 0;
            x += dx;
            y += dy;
            fx += dx;
            fy += dy;
            if (fx & 8) {
                if (fx < 0) cell--;
                else cell++;
                fx &= 7;
                recheck = 1;
            }
            if (fy & 8) {
                if (fy < 0) cell -= 0x26;
                else cell += 0x26;
                fy &= 7;
                recheck = 1;
            }
            if (x < 8 || x > 0x137 || y < 0x10 || y > 0x9f) {
                x = 0;
            } else if (recheck != 0) {
                if (board->room[cell] & 7) x = 0;
                recheck = 0;
            }
            if ((i & 3) == 0 && x != 0) {
                if ((obj = rect_table_hit_id(x >> 1, y, 1, 1)) >= 8 && obj <= 0x1f) {
                    if ((game_active_session()->raycast.unit_script = record_field_skip_n(obj - 8))[1] == 2) {
                        game_active_session()->raycast.unit_triggered = 1;
                        x = 0;
                        live = game_active_session()->raycast.reflected = 0;
                        goto after;
                    }
                }
                if (obj >= 0x30 && obj <= 0x4f) {
                    live = 1;
                    b = *(struct B3 *)(board->animated_tiles + (obj - 0x30) * 3 + 1);
                    game_active_session()->raycast.reflector_x = b.a << 1;
                    game_active_session()->raycast.reflector_y = b.b;
                    game_active_session()->raycast.reflector_frame = b.c & 0x1f;
                    game_active_session()->raycast.packed_reflector = board->tile_frames + game_active_session()->raycast.reflector_frame * 0x1e6 + 0x24;
                } else {
                    live = game_active_session()->raycast.reflected = 0;
                }
            }
after:
            if (live != 0 && game_active_session()->raycast.reflected == 0) {
                if ((hit = board_raycast_hit_test(beam, x, y)) == 1) {
                    game_active_session()->raycast.direction = game_active_session()->raycast.reflector_frame - game_active_session()->raycast.direction;
                    game_active_session()->raycast.reflected = 1;
                    sound_cue_request(15);
                } else if (hit == 2) {
                    game_active_session()->raycast.direction = game_active_session()->raycast.reflector_frame - game_active_session()->raycast.direction - 8;
                    game_active_session()->raycast.reflected = 1;
                    sound_cue_request(15);
                } else if (hit == 3) {
                    game_active_session()->raycast.direction = game_active_session()->raycast.reflector_frame - game_active_session()->raycast.direction + 8;
                    game_active_session()->raycast.reflected = 1;
                    sound_cue_request(15);
                }
                if (game_active_session()->raycast.reflected != 0) {
                    while (game_active_session()->raycast.direction < 0) game_active_session()->raycast.direction += 12;
                    while (game_active_session()->raycast.direction >= 12) game_active_session()->raycast.direction -= 12;
                }
            }
        } else {
            x = 0;
            if (--game_active_session()->raycast.remaining <= 0) game_active_session()->raycast.active = 0;
        }
        if (++game_active_session()->raycast.newest >= 0x18) game_active_session()->raycast.newest = 0;
        game_active_session()->raycast.x[game_active_session()->raycast.newest] = x;
        game_active_session()->raycast.y[game_active_session()->raycast.newest] = y;
    }
    game_active_session()->raycast.left = 0x140;
    game_active_session()->raycast.top = 0xc8;
    game_active_session()->raycast.right = 0;
    game_active_session()->raycast.bottom = 0;
    gfx_color_select(14);
    for (i = 0; i < 0x18; i++) {
        if ((x = game_active_session()->raycast.x[i]) != 0) {
            /* frame interpolation: trail pixel tagged by age (gc04e is the
             * newest slot) -- observer tag only, see gfx_tween.h */
            surface->tween_tag = GFX_TWEEN_TAG_BEAM((game_active_session()->raycast.newest - i + 0x18) % 0x18);
            gfx_set_pixel(x, y = game_active_session()->raycast.y[i]);
            surface->tween_tag = 0;
            if (x < game_active_session()->raycast.left) game_active_session()->raycast.left = x;
            if (game_active_session()->raycast.right < x) game_active_session()->raycast.right = x;
            if (y < game_active_session()->raycast.top) game_active_session()->raycast.top = y;
            if (game_active_session()->raycast.bottom < y) game_active_session()->raycast.bottom = y;
        }
    }
    if (game_active_session()->raycast.right != 0) {
        /* PORT: `edge` (src/HITTEST.C local extern, `char far *edge;
           /@ DS:40C4 @/`) and `rect_queue_write_ptr` (used explicitly in
           sprite_slots_redraw below) are the SAME DS:40C4 object under two
           historical local names -- rect_queue_write_ptr is subsystem-owned
           by portable/gfx (docs/portable/architecture.md, portable/include/
           gfx.h), so this uses that one canonical name instead of
           redeclaring `edge`. */
        *surface->dirty_next = (dos_uchar)(game_active_session()->raycast.left >> 1);
        surface->dirty_next++;
        *surface->dirty_next = (dos_uchar)game_active_session()->raycast.top;
        surface->dirty_next++;
        *surface->dirty_next = (dos_uchar)((game_active_session()->raycast.right - game_active_session()->raycast.left + 4) >> 1);
        surface->dirty_next++;
        *surface->dirty_next = (dos_uchar)((dos_char)game_active_session()->raycast.bottom - (dos_char)game_active_session()->raycast.top + 1);
        surface->dirty_next++;
    }
    gfx_color_select(savemode);
}


/* ---- F_5E98 (original code at 0x5E98) ---- */
/* F_5E98 -- redraw the 0x18 sprite slots, then append four bytes to the
   command stream at rect_queue_write_ptr.  Plain C. */
void sprite_slots_redraw(void)
{
    struct surface_state *surface = &game_active_session()->surface;
    struct raycast_state *raycast = &game_active_session()->raycast;
    dos_int w4, saved;
    dos_int i, p;

    saved = cur_color_index_get();
    for (i = 0; i < 0x18; i++) {
        if ((p = raycast->x[i]) != 0) {
            surface->ink = gfx_get_pixel(p, (w4 = raycast->y[i]) + 0xb8);
            gfx_set_pixel(p, w4);
        }
    }
    if (raycast->right != 0) {
        *surface->dirty_next++ = (dos_uchar)(raycast->left >> 1);
        *surface->dirty_next++ = *(dos_uchar *)&raycast->top;
        *surface->dirty_next++ = (dos_uchar)((raycast->right - raycast->left + 4) >> 1);
        *surface->dirty_next++ = (dos_uchar)(*(dos_char *)&raycast->bottom - *(dos_char *)&raycast->top + 1);
    }
    gfx_color_select(saved);
}


#ifdef EMPIRES_ROUTE_OBSERVERS
static raycast_sample_observer sample_observer;

void raycast_set_sample_observer(raycast_sample_observer observer)
{
    sample_observer = observer;
}
#endif

/* ---- F_5F3C (original code at 0x5F3C) ---- */
dos_int board_raycast_hit_test(const struct beam_plane *beam, dos_int x, dos_int y)
{
    struct raycast_state *raycast = &game_active_session()->raycast;
    dos_char c;
    if (game_active_session()->surface.display == 5) {
        enum beam_material hit = beam_plane_read(beam, x, y);
#ifdef EMPIRES_ROUTE_OBSERVERS
        uint8_t pixel = (uint8_t)gfx_get_pixel(x, y + 0xb8);
        raycast_verify_sample(beam, x, y, beam_material_from_index(pixel));
        if (sample_observer)
            sample_observer(x, y, pixel, (uint8_t)hit);
#endif
        return (dos_int)hit;
    } else {
        x -= raycast->reflector_x;
        y -= raycast->reflector_y;
        c = raycast->packed_reflector[(y << 4) - y + (x >> 1)];
        if (x & 1) c &= 15;
        else c = (dos_char)((c >> 4) & 15);
        if (game_active_session()->surface.display == 2) {
            switch (c) {
            case 2: return 1;
            case 3: return 2;
            case 4: return 3;
            default: return 0;
            }
        } else {
            switch (c) {
            case 11: return 1;
            case 9: return 2;
            case 8: return 3;
            default: return 0;
            }
        }
    }
}


/* ---- F_6021 (original code at 0x6021) ---- */
/* F_6021 -- frameless (no parameters, no locals). */
void board_unit_script_trigger(struct beam_plane *beam)
{
    /* PORT: the historical call `board_run_unit_script((int)gc0ba, gc0bc);`
       passes TWO arguments through the unprototyped local extern
       `void board_run_unit_script();`, but the real definition
       (src/BOARD.C:653, `void board_run_unit_script(unsigned char far *s)`,
       matching game_funcs.h's single-parameter prototype) only ever reads
       ONE far-pointer parameter off the stack -- gc0bc was a dead second
       argument (harmless under cdecl, caller-cleans-stack).  Per
       tu-porting-rules.md sec "If game_funcs.h's prototype disagrees with
       how your file calls a function, follow the DEFINITION": drop the
       (int) cast and the dead gc0bc argument, pass gc0ba (now a real
       dos_char*) directly. */
    if (game_active_session()->raycast.unit_triggered)
        board_run_unit_script(beam, (dos_uchar *)game_active_session()->raycast.unit_script);
}
