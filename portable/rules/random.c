#include "game_random.h"

void game_random_seed(struct game_random *random, uint16_t seed)
{
    random->state = seed;
}

/* The original Turbo C stream advances a 32-bit LCG and returns bits 16–30. */
uint16_t game_random_next(struct game_random *random)
{
    random->state = random->state * UINT32_C(0x015A4E35) + 1;
    return (uint16_t)((random->state >> 16) & 0x7fff);
}
