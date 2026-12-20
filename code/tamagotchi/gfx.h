#ifndef GFX_H
#define GFX_H

#include <stdint.h>

void gfx_begin(unsigned page);
const uint8_t *gfx_data(void);
void gfx_fill(int x, int y, int w, int h);
void gfx_box(int x, int y, int w, int h);
void gfx_bitmap(int x, int y, int w, int h, const uint8_t *bits);
void gfx_packed(const uint8_t *src);
void gfx_packed_half(int x, int y, const uint8_t *src);
void gfx_text(int x, int y, const char *s, unsigned scale);
void gfx_number(int x, int y, unsigned value);
void gfx_center(int y, const char *s, unsigned scale);

#endif
