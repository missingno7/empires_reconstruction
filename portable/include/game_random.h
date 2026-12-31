#ifndef EMPIRES_GAME_RANDOM_H
#define EMPIRES_GAME_RANDOM_H

#include <stdint.h>

struct game_random {
    uint32_t state;
};

void game_random_seed(struct game_random *random, uint16_t seed);
uint16_t game_random_next(struct game_random *random);

#endif
