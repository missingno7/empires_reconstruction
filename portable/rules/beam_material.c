#include "beam_material.h"

#include <string.h>

void beam_plane_reset(struct beam_plane *plane, bool ready)
{
    memset(plane->cells, BEAM_PASS, sizeof plane->cells);
    plane->ready = ready;
}

enum beam_material beam_material_from_index(uint8_t index)
{
    switch (index) {
    case 0x83: return BEAM_REFLECT;
    case 0x86: return BEAM_REFLECT_LEFT;
    case 0x8a: return BEAM_REFLECT_RIGHT;
    default: return BEAM_PASS;
    }
}

enum beam_material beam_plane_read(const struct beam_plane *plane, int x, int y)
{
    x -= BEAM_BOARD_LEFT;
    y -= BEAM_BOARD_TOP;
    if ((unsigned)x >= BEAM_BOARD_WIDTH || (unsigned)y >= BEAM_BOARD_HEIGHT)
        return BEAM_PASS;
    return (enum beam_material)plane->cells[y][x];
}

static void project(struct beam_plane *plane, int x, int y, const uint8_t *bitmap,
                    int left, int top, int right, int bottom, bool opaque)
{
    if (!plane->ready)
        return;
    const uint8_t *palette = bitmap + 0x10;
    const int stride = bitmap[0x20];
    const int rows = bitmap[0x21];
    const uint8_t *packed = bitmap + 0x22;
    for (int row = 0; row < rows; ++row) {
        int py = y + row;
        if (py < top || py >= bottom || (unsigned)(py - BEAM_BOARD_TOP) >= BEAM_BOARD_HEIGHT)
            continue;
        for (int col = 0; col < 2 * stride; ++col) {
            int px = x + col;
            if (px < left || px >= right || (unsigned)(px - BEAM_BOARD_LEFT) >= BEAM_BOARD_WIDTH)
                continue;
            uint8_t pair = packed[row * stride + col / 2];
            uint8_t nibble = col % 2 ? pair & 15 : pair >> 4;
            if (opaque || nibble) {
                plane->cells[py - BEAM_BOARD_TOP][px - BEAM_BOARD_LEFT] =
                    (uint8_t)beam_material_from_index(palette[nibble]);
            }
        }
    }
}

void beam_plane_paint_bitmap(struct beam_plane *plane, int x, int y, const uint8_t *bitmap)
{
    project(plane, x, y, bitmap, BEAM_BOARD_LEFT, BEAM_BOARD_TOP,
            BEAM_BOARD_LEFT + BEAM_BOARD_WIDTH, BEAM_BOARD_TOP + BEAM_BOARD_HEIGHT, true);
}

void beam_plane_place_sprite(struct beam_plane *plane, int x, int y, const uint8_t *sprite,
                             int left, int top, int right, int bottom)
{
    project(plane, x, y, sprite, left, top, right, bottom, false);
}

void beam_plane_stamp(struct beam_plane *plane, int x, int y, const uint8_t *frame, bool restore)
{
    if (!plane->ready)
        return;

    const uint8_t *palette = frame + 0x10;
    const int stride = frame[0x20];
    const int rows = frame[0x21];
    const uint8_t *packed = frame + 0x22;
    const int width = restore ? BEAM_TILE_EXTENT : 2 * stride;
    const int height = restore ? BEAM_TILE_EXTENT : rows;
    x -= BEAM_BOARD_LEFT;
    y -= BEAM_BOARD_TOP;
    for (int row = 0; row < height; ++row) {
        if ((unsigned)(y + row) >= BEAM_BOARD_HEIGHT)
            continue;
        for (int col = 0; col < width; ++col) {
            if ((unsigned)(x + col) >= BEAM_BOARD_WIDTH)
                continue;
            uint8_t nibble = 0;
            if (row < rows && col < 2 * stride) {
                const uint8_t pair = packed[row * stride + col / 2];
                nibble = col % 2 ? pair & 15 : pair >> 4;
            }
            if (nibble)
                plane->cells[y + row][x + col] = (uint8_t)beam_material_from_index(palette[nibble]);
            else if (restore)
                plane->cells[y + row][x + col] = BEAM_PASS;
        }
    }
}
