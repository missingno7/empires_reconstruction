#ifndef EMPIRES_ART_RASTER_H
#define EMPIRES_ART_RASTER_H

#include "empires_session.h"

enum { EMPIRES_ART_WIDTH = 320, EMPIRES_ART_ROWS = 488, EMPIRES_ART_HEIGHT = 200 };
struct art_raster {
    struct empires_pixel_source work[EMPIRES_ART_WIDTH * EMPIRES_ART_ROWS];
    struct empires_pixel_source visible[EMPIRES_ART_WIDTH * EMPIRES_ART_HEIGHT];
    uint8_t ink[EMPIRES_ART_WIDTH * EMPIRES_ART_ROWS];
};
uint32_t art_bitmap_key(const uint8_t *bitmap);
uint32_t art_glyph_key(unsigned font, unsigned glyph);
void art_raster_bitmap(struct art_raster *art, int x, int y, const uint8_t *bitmap,
                       int sx, int sy, int w, int h, bool flip, bool opaque);
void art_raster_glyph(struct art_raster *art, int x, int y, unsigned font, unsigned glyph,
                      int w, int h, const uint8_t *bits, uint8_t ink);
void art_raster_copy(struct art_raster *art, int sx, int sy, int w, int h, int dx, int dy,
                     bool hflip, bool vflip);
void art_raster_transpose(struct art_raster *art, int sx, int sy, int w, int h, int dx, int dy, bool flip);
void art_raster_clear(struct art_raster *art, int x, int y, int w, int h);
void art_raster_present(struct art_raster *art, int x, int y, int w, int h, const uint8_t *visible);

#endif
