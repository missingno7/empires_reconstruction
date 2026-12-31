#include "art_raster.h"

#include <string.h>

enum { width = EMPIRES_ART_WIDTH, rows = EMPIRES_ART_ROWS };

uint32_t art_bitmap_key(const uint8_t *bitmap)
{
    const size_t size = 0x22u + (size_t)bitmap[0x20] * bitmap[0x21];
    uint32_t hash = 2166136261u;
    for (size_t i = 0x10; i < size; ++i) hash = (hash ^ bitmap[i]) * 16777619u;
    return (hash & 0x3fffffffu) | 0x40000000u;
}

uint32_t art_glyph_key(unsigned font, unsigned glyph)
{
    return 1u + 256u * font + glyph;
}

static bool fits(int x, int y, int w, int h, int height)
{
    return x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= width && y + h <= height;
}

void art_raster_bitmap(struct art_raster *art, int x, int y, const uint8_t *bitmap,
                       int sx, int sy, int w, int h, bool flip, bool opaque)
{
    if (!fits(x, y, w, h, rows) || sx < 0 || sy < 0 ||
        sx + w > 2 * bitmap[0x20] || sy + h > bitmap[0x21]) return;
    const int stride = bitmap[0x20];
    const uint32_t key = art_bitmap_key(bitmap);
    for (int dy = 0; dy < h; ++dy)
        for (int dx = 0; dx < w; ++dx) {
            int u = flip ? sx + w - 1 - dx : sx + dx;
            int v = sy + dy;
            uint8_t packed = bitmap[0x22 + v * stride + u / 2];
            unsigned nibble = (u & 1) ? packed & 15u : packed >> 4;
            if (nibble || opaque) {
                int offset = (y + dy) * width + x + dx;
                art->work[offset] = (struct empires_pixel_source){key, (uint16_t)u, (uint16_t)v};
                art->ink[offset] = bitmap[0x10 + nibble];
            }
        }
}

void art_raster_glyph(struct art_raster *art, int x, int y, unsigned font, unsigned glyph,
                      int w, int h, const uint8_t *bits, uint8_t ink)
{
    if (!fits(x, y, w, h, rows)) return;
    const unsigned key = art_glyph_key(font, glyph);
    for (int v = 0; v < h; ++v)
        for (int u = 0; u < w; ++u)
            if (bits[v * ((w + 7) / 8) + u / 8] & (0x80 >> (u % 8))) {
                int offset = (y + v) * width + x + u;
                art->work[offset] = (struct empires_pixel_source){key, (uint16_t)u, (uint16_t)v};
                art->ink[offset] = ink;
            }
}

void art_raster_copy(struct art_raster *art, int sx, int sy, int w, int h, int dx, int dy,
                     bool hflip, bool vflip)
{
    if (!fits(sx, sy, w, h, rows) || !fits(dx, dy, w, h, rows)) return;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int from = (sy + (vflip ? h - 1 - y : y)) * width + sx + (hflip ? w - 1 - x : x);
            const int to = (dy + y) * width + dx + x;
            art->work[to] = art->work[from];
            art->ink[to] = art->ink[from];
        }
}

void art_raster_clear(struct art_raster *art, int x, int y, int w, int h)
{
    if (!fits(x, y, w, h, rows)) return;
    for (int row = y; row < y + h; ++row)
        memset(art->work + row * width + x, 0, (size_t)w * sizeof(art->work[0]));
}

void art_raster_transpose(struct art_raster *art, int sx, int sy, int w, int h, int dx, int dy, bool flip)
{
    if (!fits(sx, sy, w, h, rows) || !fits(dx, dy, h, w, rows)) return;
    for (int col = 0; col < h; ++col)
        for (int row = 0; row < w; ++row) {
            const int from = (sy + col) * width + sx + row;
            const int to = (dy + (flip ? w - 1 - row : row)) * width + dx + h - 1 - col;
            art->work[to] = art->work[from];
            art->ink[to] = art->ink[from];
        }
}

void art_raster_present(struct art_raster *art, int x, int y, int w, int h, const uint8_t *visible)
{
    if (!fits(x, y, w, h, EMPIRES_ART_HEIGHT)) return;
    for (int row = y; row < y + h; ++row)
        for (int off = row * width + x; off < row * width + x + w; ++off) {
            art->visible[off] = art->work[off];
            if (art->ink[off] != visible[off]) art->visible[off].asset = 0;
        }
}
