#ifndef SAVE_H
#define SAVE_H
#include <stdint.h>
typedef struct {
    uint8_t pet[8];
    uint32_t pet_elapsed;
    uint8_t snake[67], tetris[70];
    uint16_t shadow_round, shadow_points, shadow_mode, shadow_best[2];
    uint8_t resumable[4];
    uint32_t best[2], seed[4];
} Save;
extern Save save;
int save_load(void);
int save_commit(void);
unsigned pet_stage(void);
void pet_store(uint32_t now);
void pet_restore(uint32_t now);
void snake_store(uint32_t now);
void snake_restore(uint32_t now);
void tetris_store(uint32_t now);
void tetris_restore(uint32_t now);
void shadow_store(void);
void shadow_restore(void);
uint32_t random_state(void);
static inline void copy_bytes(void *to, const void *from, unsigned n)
{
    uint8_t *d = to;
    const uint8_t *s = from;
    while (n--) *d++ = *s++;
}
#endif
