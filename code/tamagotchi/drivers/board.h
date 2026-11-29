#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

enum {
    KEY_UP = 1, KEY_RIGHT = 2, KEY_DOWN = 4, KEY_LEFT = 8,
    KEY_HOME = 16  /* left and right together */
};

void board_init(void);
uint8_t board_buttons(uint8_t *held);
int board_light(uint16_t *sample);
void board_leds(int red, int white);

#endif
