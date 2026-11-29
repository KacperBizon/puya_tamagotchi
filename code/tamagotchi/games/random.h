#ifndef RANDOM_H
#define RANDOM_H
#include <stdint.h>

void random_seed(uint32_t seed);
unsigned random_below(unsigned limit);

#endif
