/* framebuffer.c -- gfx state, framebuffer allocation, palette plumbing.
 *
 * Historical source for this file: src/VIDEO.C (F_01BC..F_0355) for the
 * palette/mode helpers and video_alloc_framebuffer, plus the DGROUP objects
 * portable/gfx owns per tools/portable/state_ownership.json.  See
 * docs/portable/architecture.md "Video model" and portable/include/gfx.h
 * for the contract; this file only defines state and non-primitive helpers.
 * The drawing primitives (asm/RUNTIME_BLOCK.ASM) live in primitives.c.
 */
#include "gfx.h"
#include "game_data.h"
#include "game_session.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

dos_int gfx_row_bytes(void)
{
    return game_active_session()->surface.row_bytes;
}

/* ---- framebuffer allocation (src/VIDEO.C F_0281 video_alloc_framebuffer:
 * w = 0x140 for display_mode 5, 0x50 for display_mode 2, 0xA0 otherwise;
 * 488 rows always).  The historical far-pointer normalize/farmalloc dance
 * is DOS segment plumbing with no portable meaning; we keep only its
 * observable effect (488 row pointers, each gfx_row_bytes() apart, into one
 * zeroed block) and skip video_load_palette here per the task contract
 * ("do not load palette here"). */
void gfx_framebuffer_init(void)
{
    struct surface_state *surface = &game_active_session()->surface;
    if (surface->work_pixels != NULL) {
        gfx_framebuffer_shutdown();
    }

    if (surface->display == 5)      surface->row_bytes = GFX_ROW_BYTES_VGA;
    else if (surface->display == 2) surface->row_bytes = 0x50;
    else                             surface->row_bytes = GFX_ROW_BYTES;

    surface->work_pixels = calloc((size_t)surface->row_bytes * GFX_ROWS, 1);
    for (int i = 0; i < GFX_ROWS; i++) {
        surface->rows[i] = surface->work_pixels + (size_t)i * surface->row_bytes;
    }

    surface->dirty_next = surface->dirty_storage;
    memset(surface->dirty_storage, 0, sizeof surface->dirty_storage);

    memset(surface->visible, 0, sizeof surface->visible);
    memset(surface->palette, 0, sizeof surface->palette);
    surface->generation = 0;
}

void gfx_framebuffer_shutdown(void)
{
    struct surface_state *surface = &game_active_session()->surface;
    free(surface->work_pixels);
    surface->work_pixels = NULL;
    for (int i = 0; i < GFX_ROWS; i++) {
        surface->rows[i] = NULL;
    }
    surface->dirty_next = NULL;
}

uint8_t *gfx_framebuffer(void)
{
    return game_active_session()->surface.rows[0];
}

/* ---- src/VIDEO.C F_01CE: gfx_color_select. */
void gfx_color_select(dos_int i)
{
    struct surface_state *surface = &game_active_session()->surface;
    surface->color_index = i;
    if (surface->display == 5)      surface->ink = surface->vga_colors[i];
    else if (surface->display == 2) surface->ink = surface->cga_colors[i];
    else                             surface->ink = gfe[i];
}

/* ---- src/VIDEO.C F_020F: cur_color_index_get. */
dos_int cur_color_index_get(void)
{
    return game_active_session()->surface.color_index;
}

/* ---- src/VIDEO.C F_0215: color_table_entry_set. */
void color_table_entry_set(dos_int index, dos_int value1, dos_int value2)
{
    struct surface_state *surface = &game_active_session()->surface;
    surface->vga_colors[index] = value1;
    surface->cga_colors[index] = value2;
}

/* ---- src/VIDEO.C F_0232: color_lookup_tables_init (movmem g9c/gde, 0x20
 * bytes each, into g3904/gbe).  Split into a testable `_from` helper per
 * the task contract; color_lookup_tables_init() itself wires the two
 * historical DS:9C/DS:DE source tables (see gfx_data_stub.c). */
void color_lookup_tables_init_from(const uint8_t *g9c_src, const uint8_t *gde_src)
{
    struct surface_state *surface = &game_active_session()->surface;
    memcpy(surface->vga_colors, g9c_src, sizeof surface->vga_colors);
    memcpy(surface->cga_colors, gde_src, sizeof surface->cga_colors);
}

void color_lookup_tables_init(void)
{
    color_lookup_tables_init_from((const uint8_t *)g9c, (const uint8_t *)gde);
}

/* ---- src/VIDEO.C F_01BC: video_load_palette.  The historical routine
 * pushed a far pointer through INT 10h AX=1012h to load 256 6-bit-DAC RGB
 * triples (768 bytes); the port has no BIOS, so this is the copy the BIOS
 * call would have performed. */
void video_load_palette(const uint8_t *dac6_rgb256)
{
    struct surface_state *surface = &game_active_session()->surface;
    memcpy(surface->palette, dac6_rgb256, sizeof surface->palette);
}

/* ---- src/VIDEO.C F_0355: rect_border_draw (4 edges via gfx_bar/gfx_vline,
 * literal). */
void rect_border_draw(dos_int x, dos_int y, dos_int w, dos_int h)
{
    gfx_bar(x, y, w);
    gfx_vline(x, y, h);
    gfx_bar(x, y + h - 1, w);
    gfx_vline(x + w - 1, y, h);
}
