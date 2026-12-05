#include "random.h"

static uint32_t state = 1;

void random_seed(uint32_t seed)
{
    state = seed ? seed : 1;
}

unsigned random_below(unsigned limit)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state % limit;
}

uint32_t random_state(void) { return state; }
