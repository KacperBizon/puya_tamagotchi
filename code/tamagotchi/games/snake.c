#include "games.h"
#include "save.h"
#include "art.h"
#include "board.h"
#include "feedback.h"
#include "gfx.h"
#include "random.h"

enum { COLS = 16, ROWS = 14, CELLS = COLS * ROWS };
enum Direction { NORTH, EAST, SOUTH, WEST };   /* ^2 turns a direction around */
static const int8_t delta[] = {-COLS, 1, COLS, -1};
#define snake save.snake
_Static_assert(sizeof snake.steps * 4 == CELLS, "Two bits per cell");
static uint32_t moved;

/* Follow the body: the cell after segment i, which is at `cell`. */
static unsigned next_cell(unsigned cell, unsigned i)
{
    return cell + delta[(snake.steps[i / 4] >> (i % 4 * 2)) & 3];
}

static int contains(unsigned cell, unsigned length)
{
    unsigned at = snake.head;
    for (unsigned i = 0; i < length; ++i) {
        if (at == cell) return 1;
        at = next_cell(at, i);
    }
    return 0;
}

static void place_food(void)
{
    unsigned free_index = random_below(CELLS - snake.length);
    unsigned cell = 0;
    while (contains(cell, snake.length) || free_index--) ++cell;
    snake.food = cell;
}

void snake_start(int resume, uint32_t now)
{
    moved = now;
    if (resume) return;
    snake.active = 1;
    snake.length = 3;
    snake.head = 7 * COLS + 7;
    snake.steps[0] = 0xff;   /* west */
    snake.direction = EAST;
    snake.queued = 0;
    place_food();
}

static void turn(uint8_t dir)
{
    unsigned last = snake.queued ? snake.turns[snake.queued - 1] : snake.direction;
    if (snake.queued < 2 && ((dir ^ last) & 1u))
        snake.turns[snake.queued++] = dir;
}

static GameUpdate finish(enum Cue cue, uint32_t now)
{
    unsigned score = snake.length - 3;
    snake.active = 0;
    if (score > save.best[0]) save.best[0] = score;
    feedback(cue, now);
    return GAME_REDRAW;
}

GameUpdate snake_update(uint8_t pressed, uint32_t now)
{
    if (!snake.active) {
        if (pressed & KEY_LEFT) return GAME_MENU;
        if (!(pressed & KEY_UP)) return GAME_IDLE;
        snake_start(0, now);
        return GAME_REDRAW;
    }
    for (unsigned dir = NORTH; dir <= WEST; ++dir)   /* the same order as the KEY_ bits */
        if (pressed & (1u << dir)) turn(dir);
    unsigned interval = snake.length >= 25 ? 105u : 304u - snake.length * 8u;
    if (now - moved < interval) return GAME_IDLE;
    moved = now;
    if (snake.queued) {
        snake.direction = snake.turns[0];
        snake.turns[0] = snake.turns[1];
        --snake.queued;
    }
    unsigned cell = snake.head + delta[snake.direction];
    unsigned eats = cell == snake.food;
    /* Stepping over the side walls lands in another row, and over the others outside the grid. */
    if (cell >= CELLS || ((snake.direction & 1u) && cell / COLS != snake.head / COLS) ||
        contains(cell, snake.length - !eats))
        return finish(CUE_LOSS, now);
    snake.head = cell;
    unsigned carry = snake.direction ^ 2u;
    for (unsigned i = 0; i < sizeof snake.steps; ++i) {
        carry |= snake.steps[i] << 2;
        snake.steps[i] = carry;
        carry >>= 8;
    }
    if (eats) {
        if (++snake.length == CELLS) return finish(CUE_GROW, now);
        place_food();
        feedback(CUE_GOOD, now);
    }
    return GAME_REDRAW;
}

void snake_draw(void)
{
    unsigned score = snake.length - 3;
    if (!snake.active) {
        art_result(snake.length == CELLS ? "YOU WIN" : "GAME OVER", "FRUIT", score, save.best[0]);
        return;
    }
    gfx_text(7, 4, "SNAKE", 1);
    gfx_text(70, 4, "FRUIT", 1);
    gfx_number(106, 4, score);
    gfx_box(7, 15, COLS * 7 + 2, ROWS * 7 + 2);
    unsigned cell = snake.head;
    for (unsigned i = 0; i < snake.length; ++i) {
        int x = 9 + cell % COLS * 7;
        int y = 17 + cell / COLS * 7;
        if (i == 0) {
            gfx_box(x, y, 5, 5);
            gfx_fill(x + 2, y + 2, 1, 1);
        } else {
            gfx_fill(x, y, 5, 5);
        }
        cell = next_cell(cell, i);
    }
    static const uint8_t fruit[] = {0x08, 0x1c, 0x1e, 0x1d, 0x09};
    gfx_bitmap(9 + snake.food % COLS * 7, 17 + snake.food / COLS * 7, 5, 5, fruit);
    gfx_center(119, "LEFT+RIGHT MENU", 1);
}
