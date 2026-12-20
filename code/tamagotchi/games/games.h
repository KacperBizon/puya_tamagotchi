#ifndef GAMES_H
#define GAMES_H
#include <stdint.h>

/* GAME_SLEEP turns the display off until the next press, which only turns it back on.
 * GAME_SAVE redraws and writes a save now. */
typedef enum { GAME_IDLE, GAME_REDRAW, GAME_SAVE, GAME_MENU, GAME_SLEEP } GameUpdate;

/* *_start(): begin a round, or continue the one in `save` when resume is set. */
void snake_start(int resume, uint32_t now);
GameUpdate snake_update(uint8_t pressed, uint32_t now);
void snake_draw(void);

void tetris_start(int resume, uint32_t now);
GameUpdate tetris_update(uint8_t pressed, uint8_t held, uint32_t now);
void tetris_draw(void);

enum { SHADOW_ROUNDS = 10 };
void shadow_start(int resume);
int shadow_running(void);   /* the round advances without input, so the device must stay awake */
void shadow_draw(void);
void shadow_presented(uint32_t now);
GameUpdate shadow_update(uint8_t keys, uint8_t held, uint32_t now);

/* The title screen, gallery and settings all show the picture selected here. */
void gallery_show(unsigned index, uint32_t now);
int gallery_tick(uint32_t now);      /* play the animation; returns 1 when the picture changed */
void gallery_draw(unsigned page);
void gallery_draw_half(void);
GameUpdate gallery_update(uint8_t pressed, uint32_t now);
void settings_start(void);
GameUpdate settings_update(uint8_t pressed, uint32_t now);
void settings_draw(void);
#endif
