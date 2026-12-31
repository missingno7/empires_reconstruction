#ifndef EMPIRES_GAME_ALLOC_H
#define EMPIRES_GAME_ALLOC_H

#include <stddef.h>

void *game_alloc(size_t bytes);
void game_free(void *memory);
void game_release_allocations(void);

#endif
