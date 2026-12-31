#ifndef EMPIRES_BEAM_MATERIAL_H
#define EMPIRES_BEAM_MATERIAL_H

#include <stdbool.h>
#include <stdint.h>

enum {
    BEAM_BOARD_LEFT = 8,
    BEAM_BOARD_TOP = 16,
    BEAM_BOARD_WIDTH = 304,
    BEAM_BOARD_HEIGHT = 144,
    BEAM_TILE_EXTENT = 30
};

enum beam_material {
    BEAM_PASS,
    BEAM_REFLECT,
    BEAM_REFLECT_LEFT,
    BEAM_REFLECT_RIGHT
};

struct beam_plane {
    uint8_t cells[BEAM_BOARD_HEIGHT][BEAM_BOARD_WIDTH];
    bool ready;
};

void beam_plane_reset(struct beam_plane *plane, bool ready);
void beam_plane_stamp(struct beam_plane *plane, int x, int y, const uint8_t *frame, bool restore);
void beam_plane_paint_bitmap(struct beam_plane *plane, int x, int y, const uint8_t *bitmap);
void beam_plane_place_sprite(struct beam_plane *plane, int x, int y, const uint8_t *sprite,
                             int left, int top, int right, int bottom);
enum beam_material beam_material_from_index(uint8_t index);
enum beam_material beam_plane_read(const struct beam_plane *plane, int x, int y);

#endif
