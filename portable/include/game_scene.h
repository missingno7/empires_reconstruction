#ifndef EMPIRES_GAME_SCENE_H
#define EMPIRES_GAME_SCENE_H

#include "empires_session.h"

enum {
    SCENE_PLAYER = 1, SCENE_INTRO = 2,
    SCENE_ACTOR = 0x100, SCENE_BEAM = 0x200, SCENE_PLATFORM = 0x300,
    SCENE_ARTIFACT = 0x400, SCENE_SWITCH = 0x500, SCENE_PIECE = 0x600,
    SCENE_HUD = 0x700,
};

struct game_scene;
struct game_session;
struct vga_copy_clip;
struct game_scene *game_scene_create(void);
void game_scene_destroy(struct game_scene *scene);
void game_scene_cut(void);
void game_scene_commit(uint32_t deadline);
const struct empires_scene *game_scene_view(const struct game_session *game);
void game_scene_blit(int x, int y, const uint8_t *bitmap, int flip, const struct vga_copy_clip *clip);
void game_scene_line(int x, int y, int n, uint8_t color);
void game_scene_cue(int cue, unsigned tag);

#endif
