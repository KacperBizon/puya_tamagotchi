#ifndef SAVE_H
#define SAVE_H
#include <stdint.h>

/* The games keep their state here while they run, so a save is a plain copy of this struct.
 * Times are not part of it: they restart from now when a round is resumed. */
typedef struct {
    struct {
        uint16_t rows[20];
        uint32_t score, lines;
        int8_t x, y;
        uint8_t piece, next, rotation, bag[7], remaining;
        uint8_t active;
    } tetris;
    uint32_t best[2];         /* Snake, Tetris */
    struct {
        uint8_t active, length, head, food, direction, turns[2], queued;
        uint8_t steps[56];    /* two bits per segment: the direction from it towards the tail */
    } snake;
    struct {
        uint16_t points, best[2];
        uint8_t round, buttons;
    } shadow;
    uint8_t cover;            /* gallery picture on the title screen */
    uint8_t muted;            /* was zero padding, so older saves load with the sound on */
} Save;
extern Save save;
/* Saves written with another layout must never load: bump the low byte when Save changes. */
#define SAVE_MAGIC 0x50455402u
_Static_assert(sizeof(Save) == 148, "Save layout changed: bump the version byte in SAVE_MAGIC");
int save_load(void);
int save_commit(void);
#endif
