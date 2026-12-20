#include "gfx.h"
#include "drivers/oled.h"

/* Screen checks catch clipped layouts before the page renderer trims them. */
#ifdef GFX_CHECK_BOUNDS
#undef NDEBUG   /* the checks are the point of this build */
#include <assert.h>
#include <string.h>
static void check_bounds(int x, int y, int w, int h)
{
    assert(w >= 0 && h >= 0 && x >= 0 && y >= 0);
    assert(x + w <= OLED_WIDTH && y + h <= 8 * OLED_PAGES);
}
#else
#define check_bounds(x, y, w, h) ((void)0)
#endif

/* 5x7 font, ASCII 0x20..0x5A, one byte per column, bit0 = top row. */
static const uint8_t font5x7[59 * 5] = {
    0x00,0x00,0x00,0x00,0x00, 0x00,0x00,0x5F,0x00,0x00, 0x00,0x07,0x00,0x07,0x00, 0x14,0x7F,0x14,0x7F,0x14,
    0x24,0x2A,0x7F,0x2A,0x12, 0x23,0x13,0x08,0x64,0x62, 0x36,0x49,0x56,0x20,0x50, 0x00,0x08,0x07,0x03,0x00,
    0x00,0x1C,0x22,0x41,0x00, 0x00,0x41,0x22,0x1C,0x00, 0x2A,0x1C,0x7F,0x1C,0x2A, 0x08,0x08,0x3E,0x08,0x08,
    0x00,0x80,0x70,0x30,0x00, 0x08,0x08,0x08,0x08,0x08, 0x00,0x00,0x60,0x60,0x00, 0x20,0x10,0x08,0x04,0x02,
    0x3E,0x51,0x49,0x45,0x3E, 0x00,0x42,0x7F,0x40,0x00, 0x42,0x61,0x51,0x49,0x46, 0x21,0x41,0x45,0x4B,0x31,
    0x18,0x14,0x12,0x7F,0x10, 0x27,0x45,0x45,0x45,0x39, 0x3C,0x4A,0x49,0x49,0x30, 0x01,0x71,0x09,0x05,0x03,
    0x36,0x49,0x49,0x49,0x36, 0x06,0x49,0x49,0x29,0x1E, 0x00,0x36,0x36,0x00,0x00, 0x00,0x56,0x36,0x00,0x00,
    0x08,0x14,0x22,0x41,0x00, 0x14,0x14,0x14,0x14,0x14, 0x00,0x41,0x22,0x14,0x08, 0x02,0x01,0x51,0x09,0x06,
    0x32,0x49,0x79,0x41,0x3E,
    /* A-Z */
    0x7E,0x11,0x11,0x11,0x7E, 0x7F,0x49,0x49,0x49,0x36, 0x3E,0x41,0x41,0x41,0x22, 0x7F,0x41,0x41,0x22,0x1C,
    0x7F,0x49,0x49,0x49,0x41, 0x7F,0x09,0x09,0x09,0x01, 0x3E,0x41,0x49,0x49,0x7A, 0x7F,0x08,0x08,0x08,0x7F,
    0x00,0x41,0x7F,0x41,0x00, 0x20,0x40,0x41,0x3F,0x01, 0x7F,0x08,0x14,0x22,0x41, 0x7F,0x40,0x40,0x40,0x40,
    0x7F,0x02,0x0C,0x02,0x7F, 0x7F,0x04,0x08,0x10,0x7F, 0x3E,0x41,0x41,0x41,0x3E, 0x7F,0x09,0x09,0x09,0x06,
    0x3E,0x41,0x51,0x21,0x5E, 0x7F,0x09,0x19,0x29,0x46, 0x46,0x49,0x49,0x49,0x31, 0x01,0x01,0x7F,0x01,0x01,
    0x3F,0x40,0x40,0x40,0x3F, 0x1F,0x20,0x40,0x20,0x1F, 0x3F,0x40,0x38,0x40,0x3F, 0x63,0x14,0x08,0x14,0x63,
    0x07,0x08,0x70,0x08,0x07, 0x61,0x51,0x49,0x45,0x43
};

static const uint8_t *glyph(char ch)
{
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 0x20 || ch > 0x5A) ch = ' ';
    return &font5x7[(unsigned)(ch - 0x20) * 5u];
}


static int page_y;
static uint8_t raster[OLED_WIDTH];

void gfx_begin(unsigned page)
{
    page_y = (int)page * 8;
    for (unsigned x = 0; x < sizeof raster; ++x) raster[x] = 0;
}

const uint8_t *gfx_data(void)
{
    return raster;
}

void gfx_fill(int x, int y, int w, int h)
{
    check_bounds(x, y, w, h);
    int x1 = x + w, bottom = y + h - page_y;
    int top = y - page_y;
    if (x < 0) x = 0;
    if (x1 > OLED_WIDTH) x1 = OLED_WIDTH;
    if (top < 0) top = 0;
    if (bottom > 8) bottom = 8;
    if (bottom <= top || x >= x1) return;
    uint8_t mask = (uint8_t)(((1u << (bottom - top)) - 1u) << top);
    for (; x < x1; ++x) raster[x] |= mask;
}

void gfx_box(int x, int y, int w, int h)
{
    gfx_fill(x, y, w, 1);
    gfx_fill(x, y + h - 1, w, 1);
    gfx_fill(x, y, 1, h);
    gfx_fill(x + w - 1, y, 1, h);
}

/* Page-major bitmap, least significant bit at the top, unused end bits zero. */
void gfx_bitmap(int x, int y, int w, int h, const uint8_t *bits)
{
    check_bounds(x, y, w, h);
    int dy = page_y - y;
    if (dy >= h || dy <= -8) return;
    int first = x < 0 ? -x : 0;
    int end = x + w > OLED_WIDTH ? OLED_WIDTH - x : w;
    if (first >= end) return;
    int row = dy < 0 ? 0 : dy / 8;
    const uint8_t *src = bits + row * w;
    if (dy < 0) {
        for (int i = first; i < end; ++i) raster[x + i] |= src[i] << -dy;
    } else {
        unsigned shift = (unsigned)dy & 7u;
        for (int i = first; i < end; ++i) raster[x + i] |= src[i] >> shift;
        if (shift && (row + 1) * 8 < h)
            for (int i = first; i < end; ++i) raster[x + i] |= src[w + i] << (8u - shift);
    }
}

/* Unpack one full-width page; the format is described in assets/pack_gallery.py. */
static void unpack(uint8_t *out, const uint8_t *src)
{
    for (unsigned x = 0; x < OLED_WIDTH; ) {
        unsigned control = *src++;
        unsigned repeat = control >= 128;
        unsigned n = repeat ? control - 126 : control + 1;
        while (n-- && x < OLED_WIDTH) {
            out[x++] = *src;
            if (!repeat) ++src;
        }
        if (repeat) ++src;
    }
}

void gfx_packed(const uint8_t *src)
{
    unpack(raster, src);
}

/* Draw one packed page at half size, 64x4 pixels. A pixel is lit when at least two of its four are. */
void gfx_packed_half(int x, int y, const uint8_t *src)
{
    static const uint8_t count[] = {0, 1, 1, 2};
    uint8_t full[OLED_WIDTH];
    if (y + 4 <= page_y || y >= page_y + 8) return;
    unpack(full, src);
    for (int i = 0; i < OLED_WIDTH / 2; ++i)
        for (int row = 0; row < 4; ++row)
            if (count[(full[2 * i] >> (2 * row)) & 3] + count[(full[2 * i + 1] >> (2 * row)) & 3] >= 2)
                gfx_fill(x + i, y + row, 1, 1);
}

void gfx_text(int x, int y, const char *s, unsigned scale)
{
    check_bounds(x, y, *s ? (6 * strlen(s) - 1) * scale : 0, 7 * scale);
    if (page_y >= y + (int)(7 * scale) || page_y + 8 <= y) return;
    for (; *s; ++s, x += 6 * scale) {
        const uint8_t *g = glyph(*s);
        for (unsigned col = 0; col < 5; ++col)
            for (unsigned row = 0; row < 7; ++row)
                if (g[col] & (1u << row))
                    gfx_fill(x + col * scale, y + row * scale, scale, scale);
    }
}

void gfx_number(int x, int y, unsigned value)
{
    char buf[11];
    char *p = buf + sizeof buf - 1;
    *p = 0;
    do {
        *--p = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    gfx_text(x, y, p, 1);
}

void gfx_center(int y, const char *s, unsigned scale)
{
    int n = 0;
    while (s[n]) ++n;
    gfx_text((OLED_WIDTH - (6 * n - 1) * (int)scale) / 2, y, s, scale);
}
