#include "game_session.h"
#include "asm_sprites.h"
#include "../presentation/gfx_drivers.h"
#include "sound.h"

#include <stdlib.h>
#include <string.h>

enum { width = 320, height = 200, max_objects = 256, max_pixels = width * height * 3 };

struct drawing {
    struct empires_object objects[max_objects];
    uint8_t ink[max_pixels], under[max_pixels], coverage[max_pixels];
    size_t count, used;
    bool overflow;
};

struct game_scene {
    struct drawing pending, current;
    struct empires_object published[max_objects];
    struct empires_scene view;
    uint8_t scratch[width * height];
    /* Each tag belongs to an authored slot. A gap in its publication starts
       a new lifetime in that slot, independent of the sprite's current art. */
    uint32_t last_seen[SCENE_ARTIFACT], born[SCENE_ARTIFACT];
};

struct game_scene *game_scene_create(void)
{
    struct game_scene *scene = calloc(1, sizeof(*scene));
    if (scene) scene->view.epoch = 1;
    return scene;
}

void game_scene_destroy(struct game_scene *scene) { free(scene); }

void game_scene_cut(void)
{
    struct game_scene *scene = game_active_session()->scene;
    if (!scene) return;
    ++scene->view.epoch;
    ++scene->view.revision;
    scene->view.drawable = false;
    scene->pending.count = scene->pending.used = scene->current.count = 0;
    scene->pending.overflow = false;
    memset(scene->last_seen, 0, sizeof(scene->last_seen));
}

static enum empires_object_kind kind_of(const struct game_session *game, unsigned tag)
{
    if (tag == SCENE_PLAYER) return EMPIRES_EXPLORER;
    if (tag == SCENE_INTRO) return EMPIRES_INTRO_SPRITE;
    if (tag < SCENE_BEAM) {
        unsigned index = tag - SCENE_ACTOR;
        if (index < game->board.actors.table.count) {
            struct actor_record actor;
            memcpy(&actor, &game->board.actors.table.entries[index], sizeof(actor));
            /* The unconditional collision restart is the projectile's
               impact program. Case one is the tool-sensitive actor. */
            if (actor.special_case > 1) return EMPIRES_PROJECTILE;
        }
        return EMPIRES_ACTOR;
    }
    if (tag < SCENE_PLATFORM) return EMPIRES_BEAM;
    if (tag < SCENE_ARTIFACT) return EMPIRES_PLATFORM;
    if (tag < SCENE_SWITCH) return EMPIRES_ARTIFACT;
    if (tag < SCENE_PIECE) return EMPIRES_SWITCH;
    if (tag < SCENE_HUD) return EMPIRES_PUZZLE_PIECE;
    return EMPIRES_HUD_PART;
}

static struct empires_object *record(struct game_session *game, int x, int y, int w, int h,
                                     int left, int top, int right, int bottom, uint32_t asset, bool flip)
{
    struct drawing *draw = &game->scene->pending;
    const unsigned tag = (unsigned)game->surface.object_tag;
    const size_t size = (size_t)(right - left) * (size_t)(bottom - top);
    if (draw->count == max_objects || size > max_pixels - draw->used) {
        draw->overflow = true;
        return NULL;
    }
    unsigned part = 0;
    for (size_t i = 0; i < draw->count; ++i)
        if (draw->objects[i].slot / 16 == tag) ++part;
    if (part == 16 || tag >= sizeof(game->scene->born) / sizeof(game->scene->born[0])) {
        draw->overflow = true;
        return NULL;
    }
    enum empires_object_kind kind = kind_of(game, tag);
    uint16_t phase = 0;
    if (kind == EMPIRES_EXPLORER) phase = (uint16_t)game->player.animation_frame;
    else if (kind == EMPIRES_ACTOR || kind == EMPIRES_PROJECTILE) {
        unsigned index = tag - SCENE_ACTOR;
        if (index < game->board.actors.table.count) {
            struct actor_record actor;
            memcpy(&actor, &game->board.actors.table.entries[index], sizeof(actor));
            phase = actor.sprite_frame;
        }
    } else if (kind == EMPIRES_BEAM) phase = (uint16_t)(tag - SCENE_BEAM);
    else phase = (uint16_t)game->clock.ticks;
    struct empires_object *obj = &draw->objects[draw->count++];
    *obj = (struct empires_object){.kind = kind, .slot = tag * 16 + part, .asset = asset,
        .x = (int16_t)x, .y = (int16_t)y, .width = (int16_t)w, .height = (int16_t)h,
        .animation = (uint16_t)kind + 1, .phase = phase, .mirrored = flip,
        .left = (int16_t)left, .top = (int16_t)top, .right = (int16_t)right,
        .bottom = (int16_t)bottom, .pixels = (uint32_t)draw->used, .drawable = true};
    draw->used += size;
    return obj;
}

void game_scene_blit(int x, int y, const uint8_t *bitmap, int flip, const struct vga_copy_clip *clip)
{
    struct game_session *game = game_active_session();
    struct game_scene *scene = game->scene;
    const int left = 2 * clip->col, top = clip->yv, w = 2 * clip->cx;
    if (top >= height || left + w > width || w == 0) return;
    struct vga_copy_clip c = *clip;
    if (c.dxr > height - top) c.dxr = (uint16_t)(height - top);
    const size_t bitmap_size = 0x22u + (size_t)bitmap[0x20] * bitmap[0x21];
    uint32_t asset = 2166136261u;
    for (size_t i = 0x10; i < bitmap_size; ++i) asset = (asset ^ bitmap[i]) * 16777619u;
    struct empires_object *obj = record(game, x & ~1, y, 2 * bitmap[0x20], bitmap[0x21],
        left, top, left + w, top + c.dxr, asset, flip != 0);
    if (!obj) return;
    uint8_t *rows[height];
    rows[top] = scene->scratch + top * width;
    for (int row = top; row < top + c.dxr; ++row)
        memset(scene->scratch + row * width + left, 0, (size_t)w);
    static const uint8_t opaque[16] = {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
    vga_copy_rect_draw(rows, &c, opaque, (dos_int)flip);
    struct drawing *draw = &scene->pending;
    size_t offset = obj->pixels;
    for (int row = top; row < top + c.dxr; ++row, offset += (size_t)w) {
        memcpy(draw->coverage + offset, scene->scratch + row * width + left, (size_t)w);
        memcpy(draw->under + offset, game->surface.rows[top] + (row - top) * width + left, (size_t)w);
    }
    vga_copy_rect_draw(rows, &c, bitmap + 0x10, (dos_int)flip);
    offset = obj->pixels;
    for (int row = top; row < top + c.dxr; ++row, offset += (size_t)w)
        memcpy(draw->ink + offset, scene->scratch + row * width + left, (size_t)w);
}

void game_scene_line(int x, int y, int n, uint8_t color)
{
    if (x < 0 || x >= width || y < 0 || y >= height || n <= 0) return;
    struct game_session *game = game_active_session();
    const int rows = n < height - y ? n : height - y;
    const struct empires_object *obj = record(game, x, y, 1, n, x, y, x + 1, y + rows, color, false);
    if (!obj) return;
    struct drawing *draw = &game->scene->pending;
    for (int i = 0; i < rows; ++i) {
        size_t offset = obj->pixels + (size_t)i;
        draw->coverage[offset] = 1;
        draw->ink[offset] = color;
        draw->under[offset] = game->surface.rows[y][i * width + x];
    }
}

void game_scene_commit(uint32_t deadline)
{
    struct game_session *game = game_active_session();
    struct game_scene *scene = game->scene;
    if (!scene) return;
    struct drawing *pending = &scene->pending, *current = &scene->current;
    struct empires_scene *view = &scene->view;
    if (!pending->count && !pending->overflow && view->picture_generation == game->surface.generation)
        return;
    ++view->revision;
    view->tick = game->clock.ticks;
    view->deadline = deadline;
    view->picture_generation = game->surface.generation;
    current->count = pending->count;
    for (size_t i = 0; i < pending->count; ++i) {
        struct empires_object object = pending->objects[i];
        unsigned tag = object.slot / 16;
        if (scene->last_seen[tag] != view->revision && scene->last_seen[tag] != view->revision - 1)
            scene->born[tag] = view->revision;
        scene->last_seen[tag] = view->revision;
        object.generation = object.kind == EMPIRES_PLATFORM ? 0 : scene->born[tag];
        current->objects[i] = object;
    }
    memcpy(current->ink, pending->ink, pending->used);
    memcpy(current->under, pending->under, pending->used);
    memcpy(current->coverage, pending->coverage, pending->used);
    view->ink = current->ink;
    view->under = current->under;
    view->coverage = current->coverage;
    view->drawable = pending->count != 0 && !pending->overflow;
    pending->count = pending->used = 0;
    pending->overflow = false;
}

static void publish(struct game_scene *scene, unsigned tag, enum empires_object_kind kind, unsigned art,
                    int x, int y, int w, int h, unsigned phase)
{
    if (scene->view.count == max_objects) return;
    scene->published[scene->view.count++] = (struct empires_object){.kind = kind, .slot = tag * 16,
        .asset = art, .x = (int16_t)x, .y = (int16_t)y, .width = (int16_t)w, .height = (int16_t)h,
        .animation = (uint16_t)kind + 1, .phase = (uint16_t)phase};
}

void puzzle_piece_origin(int row, int column, int16_t *x, int16_t *y);

static void publish_platforms(struct game_scene *scene, const struct board_state *board)
{
    if (!board->room) return;
    /* The ten records shared by board_update_moving_records and
       board_mark_record_cells also describe platforms held at rest. */
    const uint8_t *platform = (const uint8_t *)board->room + 684;
    for (unsigned i = 0; i < 10; ++i, platform += 3) {
        if (!platform[0]) continue;
        const unsigned tag = SCENE_PLATFORM + i;
        bool drawn = false;
        for (size_t j = 0; j < scene->current.count; ++j)
            if (scene->current.objects[j].slot == tag * 16) drawn = true;
        if (drawn) continue;
        const uint8_t *art = (const uint8_t *)(platform[0] & 128
            ? board->platform_vertical : board->platform_horizontal);
        publish(scene, tag, EMPIRES_PLATFORM, platform[0] >> 7, platform[1] * 2 - 4,
                platform[2] - 4, art[0x20] * 2, art[0x21], platform[0] & 15);
    }
}

const struct empires_scene *game_scene_view(const struct game_session *game)
{
    struct game_scene *scene = game->scene;
    if (!scene) return NULL;
    scene->view.objects = scene->published;
    const bool chamber = game->ui.screen == EMPIRES_CHAMBER ||
                         (game->ui.screen == EMPIRES_DIALOG && game->hud.panel_visible);
    scene->view.count = chamber || game->ui.screen == EMPIRES_TITLE || game->ui.screen == EMPIRES_OPEN_MENU
        ? scene->current.count : 0;
    memcpy(scene->published, scene->current.objects, scene->view.count * sizeof(scene->published[0]));
    if (chamber) {
        publish_platforms(scene, &game->board);
        const uint8_t *table = game->board.hit_rectangles;
        for (unsigned i = 0; i < table[0] && 5*i + 5 < sizeof(game->board.hit_rectangles); ++i) {
            const uint8_t *rect = table + 1 + 5*i;
            unsigned id = rect[0];
            if (id && id <= 7) publish(scene, SCENE_ARTIFACT + id, EMPIRES_ARTIFACT,
                                       id, rect[1]*2, rect[2], rect[3]*2, rect[4], 0);
            else if (id >= 8 && id < 0x20) publish(scene, SCENE_SWITCH + id, EMPIRES_SWITCH,
                                                  id, rect[1]*2, rect[2], rect[3]*2, rect[4], 0);
        }
        if (game->hud.panel_visible) {
            publish(scene, SCENE_HUD, EMPIRES_HUD_PART, 1, 16, 176, 106, 4, (unsigned)game->puzzle.pieces);
            publish(scene, SCENE_HUD + 1, EMPIRES_HUD_PART, 2, 152, 166, 44, 28, (unsigned)game->hud.tab);
            publish(scene, SCENE_HUD + 2, EMPIRES_HUD_PART, 3, 244, 186, 64, 10, (unsigned)game->campaign.node);
            publish(scene, SCENE_HUD + 3, EMPIRES_HUD_PART, 4, 244, 164, 64, 10, (unsigned)game->hud.energy);
        }
    } else if (game->ui.screen == EMPIRES_PUZZLE) {
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 6; ++col) {
                const struct puzzle_tile *piece = &game->puzzle.grid[row][col];
                if (piece->kind < 0) continue;
                int16_t x, y;
                puzzle_piece_origin(row, col, &x, &y);
                publish(scene, SCENE_PIECE + (unsigned)piece->kind, EMPIRES_PUZZLE_PIECE,
                        (unsigned)piece->kind, x, y, 32, 24, (unsigned)piece->rotation);
            }
        const struct puzzle_tile *held = &game->puzzle.held;
        if (held->kind >= 0) {
            int16_t x, y;
            puzzle_piece_origin(game->puzzle.row, game->puzzle.column, &x, &y);
            publish(scene, SCENE_PIECE + (unsigned)held->kind, EMPIRES_PUZZLE_PIECE,
                    (unsigned)held->kind, x, y, 32, 24, (unsigned)held->rotation);
        }
    }
    return &scene->view;
}

void game_scene_cue(int cue, unsigned tag)
{
    struct game_session *game = game_active_session();
    uint32_t previous = game->scene_source;
    game->scene_source = tag * 16;
    sound_cue_request((dos_int)cue);
    game->scene_source = previous;
}
