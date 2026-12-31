#include "game_session.h"
#include "game_alloc.h"

#include <stdlib.h>

struct run_allocation {
    void *memory;
    struct run_allocation *next;
};

void *game_alloc(size_t bytes)
{
    struct game_session *game = game_active_session();
    void *memory = malloc(bytes);
    if (!memory || !game->hosted)
        return memory;
    struct run_allocation *allocation = malloc(sizeof *allocation);
    if (!allocation) {
        free(memory);
        return NULL;
    }
    *allocation = (struct run_allocation){memory, game->allocations};
    game->allocations = allocation;
    return memory;
}

void game_free(void *memory)
{
    if (!memory)
        return;
    struct run_allocation **link = &game_active_session()->allocations;
    while (*link && (*link)->memory != memory)
        link = &(*link)->next;
    if (*link) {
        struct run_allocation *allocation = *link;
        *link = allocation->next;
        free(allocation);
    }
    free(memory);
}

void game_release_allocations(void)
{
    struct game_session *game = game_active_session();
    while (game->allocations)
        game_free(game->allocations->memory);
}
