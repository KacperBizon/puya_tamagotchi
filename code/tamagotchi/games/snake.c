#include "games.h"
#include "save.h"
#include "art.h"
#include "board.h"
#include "feedback.h"
#include "gfx.h"
#include "random.h"

enum { COLS = 16, ROWS = 14, CELLS = COLS * ROWS };
enum Direction { NORTH, EAST, SOUTH, WEST };
static const int8_t dx[] = {0, 1, 0, -1}, dy[] = {-1, 0, 1, 0};

static struct {
    uint8_t body[CELLS], length, food, direction, turns[2], queued, finished;
    uint32_t moved;
} snake;

static int contains(unsigned cell, unsigned length)
{
    for (unsigned i = 0; i < length; ++i)
        if (snake.body[i] == cell) return 1;
    return 0;
}

static void place_food(void)
{
    unsigned free_index = random_below(CELLS - snake.length);
    for (unsigned i = 0; i < CELLS; ++i) {
        if (!contains(i, snake.length) && free_index-- == 0) {
            snake.food = i;
            return;
        }
    }
}

void snake_start(uint32_t now)
{
    snake.length = 3;
    for (unsigned i = 0; i < snake.length; ++i)
        snake.body[i] = 7 * COLS + 7 - i;
    snake.direction = EAST;
    snake.queued = snake.finished = 0;
    snake.moved = now;
    place_food();
}

int snake_running(void) { return !snake.finished; }

static void turn(uint8_t dir)
{
    unsigned last = snake.queued ? snake.turns[snake.queued - 1] : snake.direction;
    if (snake.queued < 2 && (dir & 1u) != (last & 1u))
        snake.turns[snake.queued++] = dir;
}

GameUpdate snake_update(uint8_t pressed, uint32_t now)
{
    if (snake.finished) {
        if (pressed & KEY_LEFT) return GAME_MENU;
        if (!(pressed & KEY_UP)) return GAME_IDLE;
        snake_start(now);
        return GAME_REDRAW;
    }
    if (pressed & KEY_UP) turn(NORTH);
    if (pressed & KEY_RIGHT) turn(EAST);
    if (pressed & KEY_DOWN) turn(SOUTH);
    if (pressed & KEY_LEFT) turn(WEST);
    unsigned interval = snake.length >= 25 ? 105u : 280u - (snake.length - 3u) * 8u;
    if (now - snake.moved < interval) return GAME_IDLE;
    snake.moved = now;
    if (snake.queued) {
        snake.direction = snake.turns[0];
        snake.turns[0] = snake.turns[1];
        --snake.queued;
    }
    int x = snake.body[0] % COLS + dx[snake.direction];
    int y = snake.body[0] / COLS + dy[snake.direction];
    int cell = y * COLS + x;
    int eats = cell == snake.food;
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS ||
        contains(cell, snake.length - !eats)) {
        snake.finished = 1;
        feedback(CUE_LOSS, now);
        return GAME_REDRAW;
    }
    if (eats) ++snake.length;
    for (unsigned i = snake.length - 1; i > 0; --i) snake.body[i] = snake.body[i - 1];
    snake.body[0] = cell;
    if (eats) {
        snake.finished = snake.length == CELLS;
        if (!snake.finished) place_food();
        feedback(snake.finished ? CUE_GROW : CUE_GOOD, now);
    }
    return GAME_REDRAW;
}

void snake_draw(void)
{
    if (snake.finished) {
        art_result(snake.length == CELLS ? "YOU WIN" : "GAME OVER", "FRUIT", snake.length - 3);
        gfx_text(25, 65, "BEST", 1);
        gfx_number(65, 65, save.best[0]);
        return;
    }
    gfx_text(7, 4, "SNAKE", 1);
    gfx_text(70, 4, "FRUIT", 1);
    gfx_number(106, 4, snake.length - 3);
    gfx_box(7, 15, COLS * 7 + 2, ROWS * 7 + 2);
    for (unsigned i = 0; i < snake.length; ++i) {
        int x = 9 + snake.body[i] % COLS * 7;
        int y = 17 + snake.body[i] / COLS * 7;
        if (i == 0) {
            gfx_box(x, y, 5, 5);
            gfx_fill(x + 2, y + 2, 1, 1);
        } else {
            gfx_fill(x, y, 5, 5);
        }
    }
    int x = 9 + snake.food % COLS * 7, y = 17 + snake.food / COLS * 7;
    gfx_fill(x + 1, y + 2, 3, 3);
    gfx_fill(x, y + 3, 5, 1);
    gfx_fill(x + 3, y, 2, 1);
    gfx_fill(x + 2, y + 1, 1, 1);
    gfx_center(119, "LEFT+RIGHT MENU", 1);
}



/* Each body cell is adjacent to its predecessor. Encode the step in two bits. */
void snake_store(uint32_t now)
{
    uint8_t *s = save.snake;
    s[0] = snake.length;
    s[1] = snake.body[0];
    s[2] = snake.food;
    s[3] = snake.direction;
    s[4] = snake.queued;
    s[5] = snake.turns[0];
    s[6] = snake.turns[1];
    uint32_t elapsed = now - snake.moved;
    copy_bytes(s+7, &elapsed, 4);
    for (unsigned i = 1; i < snake.length; ++i) {
        int step = snake.body[i] - snake.body[i-1];
        unsigned code = step == -COLS ? NORTH : step == 1 ? EAST : step == COLS ? SOUTH : WEST;
        unsigned index = 11 + (i-1)/4, shift = 2*((i-1)%4);
        s[index] = (s[index] & ~(3u << shift)) | (code << shift);
    }
    save.resumable[APP_SNAKE] = !snake.finished;
    if (snake.finished && snake.length-3u > save.best[0]) save.best[0] = snake.length-3u;
}

int snake_restore(uint32_t now)
{
    const uint8_t *s = save.snake;
    /* A finished snake (CELLS long) is never resumable, so the body always fits. */
    if (s[0] < 3 || s[0] >= CELLS || s[1] >= CELLS || s[2] >= CELLS || s[3] > WEST || s[4] > 2 ||
        (s[4] > 0 && s[5] > WEST) || (s[4] > 1 && s[6] > WEST))
        return 0;
    snake.length = s[0];
    snake.body[0] = s[1];
    snake.food = s[2];
    snake.direction = s[3];
    snake.queued = s[4];
    snake.turns[0] = s[5];
    snake.turns[1] = s[6];
    uint32_t elapsed;
    copy_bytes(&elapsed, s+7, 4);
    snake.moved = now - elapsed;
    snake.finished = 0;
    int x = snake.body[0] % COLS, y = snake.body[0] / COLS;
    for (unsigned i = 1; i < snake.length; ++i) {
        unsigned code = (s[11 + (i-1)/4] >> (2*((i-1)%4))) & 3u;
        x += dx[code];
        y += dy[code];
        if (x < 0 || x >= COLS || y < 0 || y >= ROWS) return 0;   /* body left the grid */
        snake.body[i] = (uint8_t)(y * COLS + x);
    }
    return 1;
}
