#ifndef GAMES_H
#define GAMES_H
#include <stdint.h>

typedef enum { GAME_IDLE, GAME_REDRAW, GAME_MENU } GameUpdate;

uint32_t pet_next_update(uint32_t now);
void pet_enter(uint32_t now);
int pet_tick(uint32_t now, int visible);
GameUpdate pet_input(uint8_t pressed, uint32_t now);
void pet_draw(unsigned phase);

/* *_running(): the round advances without input, so the device must stay awake. */
void snake_start(uint32_t now);
int snake_running(void);
GameUpdate snake_update(uint8_t pressed, uint32_t now);
void snake_draw(void);

void tetris_start(uint32_t now);
int tetris_running(void);
GameUpdate tetris_update(uint8_t pressed, uint8_t held, uint32_t now);
void tetris_draw(void);

void shadow_start(void);
int shadow_running(void);
void shadow_draw(void);
void shadow_presented(uint32_t now);
GameUpdate shadow_update(uint8_t keys, uint8_t held, uint32_t now);
#endif
