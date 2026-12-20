#include "games.h"
#include "save.h"
#include "art.h"
#include "board.h"
#include "feedback.h"
#include "gfx.h"
#include "random.h"

enum { WIDTH = 10, HEIGHT = 20, TYPES = 7, FULL_ROW = (1 << WIDTH) - 1 };

/* Each nibble is a row of the 4x4 piece, starting at the top left in bit 0. */
static const uint16_t shapes[TYPES][4] = {
    {0x00f0, 0x4444, 0x0f00, 0x2222}, /* I */
    {0x0066, 0x0066, 0x0066, 0x0066}, /* O */
    {0x0072, 0x0262, 0x0270, 0x0232}, /* T */
    {0x0036, 0x0462, 0x0360, 0x0231}, /* S */
    {0x0063, 0x0264, 0x0630, 0x0132}, /* Z */
    {0x0071, 0x0226, 0x0470, 0x0322}, /* J */
    {0x0074, 0x0622, 0x0170, 0x0223}, /* L */
};

#define well save.tetris
_Static_assert(sizeof well.rows / sizeof well.rows[0] == HEIGHT && sizeof well.bag == TYPES, "Save layout");
static uint32_t fell_at, sideways_at, landed_at;
static int sideways;               /* direction of the held key: -1, 0 or 1 */
static uint8_t repeating, landed;

static unsigned draw_piece(void)
{
    if (!well.remaining) {
        for (unsigned i = 0; i < TYPES; ++i) well.bag[i] = i;
        well.remaining = TYPES;
    }
    unsigned pick = random_below(well.remaining);
    unsigned piece = well.bag[pick];
    well.bag[pick] = well.bag[--well.remaining];
    return piece;
}

static int fits(int x, int y, unsigned rotation)
{
    uint16_t bits = shapes[well.piece][rotation];
    for (int row = 0; bits; ++row, bits >>= 4) {
        unsigned cells = bits & 15u;
        if (!cells) continue;
        if (y + row < 0 || y + row >= HEIGHT) return 0;
        for (int col = 0; col < 4; ++col) {
            if (!(cells & (1u << col))) continue;
            int px = x + col;
            if (px < 0 || px >= WIDTH || (well.rows[y + row] & (1u << px))) return 0;
        }
    }
    return 1;
}

static void spawn(uint32_t now)
{
    well.piece = well.next;
    well.next = draw_piece();
    well.x = 3;
    well.y = 0;
    well.rotation = landed = 0;
    fell_at = now;
    if (!fits(well.x, well.y, 0)) {
        well.active = 0;
        if (well.score > save.best[1]) save.best[1] = well.score;
        feedback(CUE_LOSS, now);
    }
}

void tetris_start(int resume, uint32_t now)
{
    fell_at = landed_at = now;
    sideways = landed = 0;
    if (resume) return;
    for (unsigned row = 0; row < HEIGHT; ++row) well.rows[row] = 0;
    well.score = well.lines = well.remaining = 0;
    well.active = 1;
    well.next = draw_piece();
    spawn(now);
}

static unsigned clear_rows(void)
{
    int dst = HEIGHT;
    for (int src = HEIGHT - 1; src >= 0; --src)
        if (well.rows[src] != FULL_ROW) well.rows[--dst] = well.rows[src];
    unsigned removed = dst;
    while (dst > 0) well.rows[--dst] = 0;
    return removed;
}

static void lock_piece(uint32_t now)
{
    unsigned bits = shapes[well.piece][well.rotation];
    for (int row = 0; bits; ++row, bits >>= 4)
        for (int col = 0; col < 4; ++col)
            if (bits & (1u << col)) well.rows[well.y + row] |= 1u << (well.x + col);
    unsigned cleared = clear_rows();
    if (cleared) {
        static const uint16_t points[] = {0, 100, 300, 500, 800};
        well.score += points[cleared] * (well.lines / 10u + 1);
        well.lines += cleared;
        feedback(cleared == 4 ? CUE_GROW : CUE_GOOD, now);
    }
    spawn(now);
}

static int rotate(void)
{
    static const int8_t kick[] = {0, -1, 1, -2, 2};
    unsigned r = (well.rotation + 1u) & 3u;
    for (unsigned i = 0; i < sizeof kick; ++i) {
        if (fits(well.x + kick[i], well.y, r)) {
            well.x += kick[i];
            well.rotation = r;
            return 1;
        }
    }
    return 0;
}

static int move_sideways(uint8_t pressed, uint8_t held, uint32_t now)
{
    uint8_t sides = (held | pressed) & (KEY_LEFT | KEY_RIGHT);
    int dx = (sides == KEY_RIGHT) - (sides == KEY_LEFT);
    if (!dx) {
        sideways = 0;
        return 0;
    }
    if (dx != sideways || (pressed & sides)) {
        repeating = 0;
    } else {
        unsigned delay = repeating ? 85u : 220u;
        if (now - sideways_at < delay) return 0;
        repeating = 1;
    }
    sideways_at = now;
    sideways = dx;
    if (!fits(well.x + dx, well.y, well.rotation)) return 0;
    well.x += dx;
    return 1;
}

GameUpdate tetris_update(uint8_t pressed, uint8_t held, uint32_t now)
{
    if (!well.active) {
        if (pressed & KEY_LEFT) return GAME_MENU;
        if (!(pressed & KEY_UP)) return GAME_IDLE;
        tetris_start(0, now);
        return GAME_REDRAW;
    }
    int changed = move_sideways(pressed, held, now);
    if (pressed & KEY_UP) changed |= rotate();
    unsigned level = well.lines / 10u;
    unsigned interval = level < 10 ? 710u - level * 60u : 110u;
    int soft = (held | pressed) & KEY_DOWN;
    if (soft) interval = 60u;
    int air = fits(well.x, well.y + 1, well.rotation);
    if (air && ((pressed & KEY_DOWN) || now - fell_at >= interval)) {
        ++well.y;
        if (soft) ++well.score;
        fell_at = now;
        landed = 0;
        changed = 1;
        air = fits(well.x, well.y + 1, well.rotation);
    }
    if (air) {
        landed = 0;
    } else if (!landed) {
        landed = 1;
        landed_at = now;
    } else if (now - landed_at >= 350u) {
        lock_piece(now);
        changed = 1;
    }
    return changed ? GAME_REDRAW : GAME_IDLE;
}

static void draw_shape(int x, int y, unsigned piece, unsigned rotation)
{
    unsigned bits = shapes[piece][rotation];
    for (int row = 0; bits; ++row, bits >>= 4)
        for (int col = 0; col < 4; ++col)
            if (bits & (1u << col)) gfx_fill(x + col * 5, y + row * 5, 4, 4);
}

void tetris_draw(void)
{
    if (!well.active) {
        art_result("GAME OVER", "SCORE", well.score, save.best[1]);
        return;
    }
    const int x = 8, y = 12;
    gfx_box(x - 2, y - 2, WIDTH * 5 + 3, HEIGHT * 5 + 3);
    for (int row = 0; row < HEIGHT; ++row) {
        unsigned cells = well.rows[row];
        for (int col = 0; cells; ++col, cells >>= 1)
            if (cells & 1u) gfx_box(x + col * 5, y + row * 5, 4, 4);
    }
    draw_shape(x + well.x * 5, y + well.y * 5, well.piece, well.rotation);
    gfx_text(69, 5, "TETRIS", 1);
    gfx_text(69, 21, "NEXT", 1);
    draw_shape(72, 32, well.next, 0);
    gfx_text(69, 53, "LINES", 1);
    gfx_number(69, 63, well.lines);
    gfx_text(69, 78, "SCORE", 1);
    gfx_number(69, 88, well.score);
    gfx_text(69, 101, "UP ROTATE", 1);
    gfx_text(69, 111, "DOWN DROP", 1);
    gfx_center(119, "LEFT+RIGHT MENU", 1);
}
