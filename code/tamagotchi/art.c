#include "art.h"
#include "gfx.h"

#include "assets/butterfly.h"

/* The butterfly that marks the selected item flaps its wings: open, half, closed, half. */
static void butterfly(int center_x, int y, unsigned phase)
{
    unsigned wing = phase == 3 ? 1 : phase;
    unsigned width = wing_width[wing];
    gfx_bitmap(center_x - width / 2, y + (phase & 1u), width, WING_HEIGHT, wing_pixels + wing_start[wing]);
}

static void meadow(int y)
{
    static const uint8_t flower[] = {0x9c, 0x9c, 0x1c, 0x63, 0xf3, 0x63, 0x1c, 0x1c, 0x1c, 0x00, 0x01, 0x01, 0x01, 0x1f, 0x00, 0x00, 0x00, 0x00};
    gfx_bitmap(9, y - 13, 9, 13, flower);
    gfx_bitmap(109, y - 14, 9, 13, flower);
    for (int x = 2; x < 127; x += 17) {
        gfx_fill(x, y - 2, 1, 2);
        gfx_fill(x + 2, y - 3, 1, 3);
    }
    gfx_fill(0, y, 128, 1);
}

/* The caller draws the picture between the name and the meadow. */
void art_title(void)
{
    gfx_center(9, "TAMAGOTCHI", 2);
    meadow(92);
    gfx_box(9, 101, 110, 21);
    gfx_center(108, "PRESS ANY SWITCH", 1);
}

void art_menu(unsigned app, unsigned phase)
{
    static const char *const names[] = {"SNAKE", "TETRIS", "SHADOW CATCH", "GALLERY", "SETTINGS"};
    static const uint8_t leaf[] = {0x30,0x58,0x24,0x14,0x0c,0x04,0x02};
    static const uint8_t snake[] = {0x60,0x40,0x7c,0x04,0x04,0x0e,0x06};
    static const uint8_t blocks[] = {0x0c,0x0c,0x00,0x6c,0x6c,0x00,0x0c,0x0c};
    static const uint8_t picture[] = {0x7f,0x61,0x71,0x79,0x71,0x65,0x7f};
    static const uint8_t gear[] = {0x08,0x2a,0x1c,0x77,0x1c,0x2a,0x08};
    static const uint8_t *const icons[] = {snake, blocks, leaf, picture, gear};
    gfx_center(4, "SELECT APP", 2);
    for (unsigned i = 0; i < 3; ++i) {
        int y = 24 + 29 * (int)i;
        unsigned item = i + (app > 2 ? app - 2 : 0);
        if (item == app) {
            gfx_box(1, y, 126, 27);
            butterfly(18, y + 2, phase);
        }
        gfx_bitmap(38, y + 9, item == APP_TETRIS ? 8 : 7, 8, icons[item]);
        gfx_text(53, y + 10, names[item], 1);
    }
    gfx_center(117, "UP/DOWN  RIGHT OPEN", 1);
}

void art_result(const char *title, const char *label, unsigned value, unsigned best)
{
    gfx_center(15, title, 2);
    gfx_text(25, 51, label, 1);
    gfx_number(65, 51, value);
    gfx_text(25, 65, "BEST", 1);
    gfx_number(65, 65, best);
    gfx_box(18, 80, 92, 22);
    gfx_center(87, "UP TO REPLAY", 1);
    gfx_center(112, "LEFT FOR MENU", 1);
}
