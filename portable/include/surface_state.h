#ifndef EMPIRES_SURFACE_STATE_H
#define EMPIRES_SURFACE_STATE_H

#include "gfx.h"

struct surface_state {
    uint8_t *work_pixels;
    uint8_t *rows[GFX_ROWS];
    dos_int row_bytes;
    uint8_t visible[GFX_VRAM_W * GFX_VRAM_H];
    uint8_t palette[256 * 3];
    uint32_t generation;
    dos_char display;
    dos_int clip_top, clip_bottom;
    dos_int clip_left_pair, clip_right_pair;
    dos_int queue_dirty;
    uint8_t dirty_storage[4u * 1024u];
    uint8_t *dirty_next;
    dos_int color_index;
    dos_int ink;
    dos_int vga_colors[16];
    dos_int cga_colors[16];
    int object_tag;
};

#endif
