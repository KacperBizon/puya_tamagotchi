#include "art.h"
#include "gfx.h"

typedef struct {
    uint8_t width;
    const uint8_t *pixels;
} WingFrame;
#include "assets/butterfly.h"

void art_butterfly(int center_x, int y, unsigned phase, int small_sprite)
{
    static const uint8_t flap[] = {0, 1, 2, 1};
    const WingFrame *f = &(small_sprite ? small : large)[flap[phase & 3u]];
    gfx_bitmap(center_x - f->width / 2, y + (phase & 1u), f->width,
               small_sprite ? 21 : 43, f->pixels);
}

static void flower(int x, int y)
{
    gfx_fill(x, y, 1, 9);
    gfx_fill(x - 3, y + 4, 3, 1);
    gfx_fill(x - 4, y + 3, 2, 1);
    gfx_fill(x - 1, y - 4, 3, 2);
    gfx_fill(x - 4, y - 2, 3, 3);
    gfx_fill(x + 2, y - 2, 3, 3);
    gfx_fill(x - 1, y + 1, 3, 2);
}

void art_meadow(int y)
{
    flower(13, y - 9);
    flower(113, y - 10);
    for (int x = 2; x < 127; x += 17) {
        gfx_fill(x, y - 2, 1, 2);
        gfx_fill(x + 2, y - 3, 1, 3);
    }
    gfx_fill(0, y, 128, 1);
}

void art_egg(int x, int y, unsigned phase)
{
    x += (phase == 2);
    gfx_fill(x - 4, y, 9, 2);
    gfx_fill(x - 7, y + 2, 3, 3);
    gfx_fill(x + 5, y + 2, 3, 3);
    gfx_fill(x - 9, y + 5, 2, 5);
    gfx_fill(x + 8, y + 5, 2, 5);
    gfx_fill(x - 11, y + 10, 2, 12);
    gfx_fill(x + 10, y + 10, 2, 12);
    gfx_fill(x - 9, y + 22, 3, 3);
    gfx_fill(x + 7, y + 22, 3, 3);
    gfx_fill(x - 6, y + 25, 13, 2);
    gfx_fill(x - 5, y + 13, 4, 3);
    gfx_fill(x + 2, y + 8, 3, 3);
}

void art_larva(int x, int y, unsigned phase)
{
    for (int i = 0; i < 4; ++i) {
        int left = x - 21 + 9 * i;
        int top = y + ((phase + i) & 1u) * 2;
        gfx_fill(left + 2, top, 7, 2);
        gfx_fill(left, top + 2, 11, 7);
        gfx_fill(left + 2, top + 9, 7, 2);
        gfx_fill(left + 3, top + 11, 2, 2);
    }
    gfx_box(x + 13, y - 5, 12, 12);
    gfx_fill(x + 20, y - 2, 2, 2);
    gfx_fill(x + 15, y - 9, 2, 4);
    gfx_fill(x + 21, y - 10, 2, 5);
}

void art_title(unsigned phase)
{
    gfx_center(9, "TAMAGOTCHI", 2);
    art_butterfly(64, 37, phase, 0);
    art_meadow(92);
    gfx_box(9, 101, 110, 21);
    gfx_center(108, "PRESS ANY SWITCH", 1);
}

void art_menu(unsigned app, unsigned phase)
{
    static const char *const names[] = {"TAMAGOTCHI", "SNAKE", "TETRIS", "SHADOW CATCH"};
    static const uint8_t leaf[] = {0x30,0x58,0x24,0x14,0x0c,0x04,0x02};
    static const uint8_t snake[] = {0x60,0x40,0x7c,0x04,0x04,0x0e,0x06};
    static const uint8_t blocks[] = {0x0c,0x0c,0x00,0x6c,0x6c,0x00,0x0c,0x0c};
    static const uint8_t *const icons[] = {leaf, snake, blocks, leaf};
    gfx_center(4, "SELECT APP", 2);
    for (unsigned i = 0; i < 3; ++i) {
        int y = 24 + 29 * (int)i;
        unsigned item = i + (app == APP_SHADOW);
        if (item == app) {
            gfx_box(1, y, 126, 27);
            art_butterfly(18, y + 2, phase, 1);
        }
        gfx_bitmap(38, y + 9, item == APP_TETRIS ? 8 : 7, 8, icons[item]);
        gfx_text(53, y + 10, names[item], 1);
    }
    gfx_center(117, "UP/DOWN  RIGHT OPEN", 1);
}

void art_result(const char *title, const char *label, unsigned value)
{
    gfx_center(15, title, 2);
    gfx_text(25, 51, label, 1);
    gfx_number(65, 51, value);
    gfx_box(18, 80, 92, 22);
    gfx_center(87, "UP TO REPLAY", 1);
    gfx_center(112, "LEFT FOR MENU", 1);
}
