#ifndef OLED_H
#define OLED_H

#include <stdint.h>

#define OLED_WIDTH 128
#define OLED_PAGES 16

int oled_init(void);
int oled_page(unsigned page, const uint8_t *data);   /* a null pointer clears the page */

int oled_power(unsigned level);
#endif
