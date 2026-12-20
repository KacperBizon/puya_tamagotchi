/* Seed late-game positions that would take many hours to reach from the launcher. */
#undef NDEBUG   /* the checks call the code under test inside assert() */
#include <assert.h>
#include "oled.h"
#include "games/snake.c"
#include "games/tetris.c"

static enum Cue last_cue;
void feedback(enum Cue cue, uint32_t now) { last_cue = cue; (void)now; }

static void render(void (*draw)(void))
{
    for (unsigned page = 0; page < OLED_PAGES; ++page) {
        gfx_begin(page);
        draw();
    }
}

static void set_step(unsigned i, unsigned dir)
{
    snake.steps[i / 4] &= ~(3u << (i % 4 * 2));
    snake.steps[i / 4] |= dir << (i % 4 * 2);
}

static void snake_last_cell(void)
{
    snake_start(0, UINT32_MAX - 100);
    snake.length = CELLS - 1;
    /* A continuous zigzag covers every cell except the top left. */
    snake.head = 1;
    unsigned at = 1;
    for (unsigned i = 0; i < CELLS - 2u; ++i) {
        unsigned x = at % COLS, y = at / COLS, dir;
        if (y % 2 == 0) dir = x == COLS - 1 ? SOUTH : EAST;
        else dir = x == 0 ? SOUTH : WEST;
        set_step(i, dir);
        at = next_cell(at, i);
    }
    assert(at == (ROWS - 1) * COLS);
    for (unsigned cell = 0; cell < CELLS; ++cell) assert(contains(cell, snake.length) == (cell != 0));
    snake.direction = WEST;
    place_food();
    assert(snake.food == 0);
    render(snake_draw);
    snake_start(1, 9);   /* resuming keeps the round */
    assert(snake.active && snake.length == CELLS - 1 && snake_update(0, 10) == GAME_IDLE);
    assert(snake_update(0, 9 + 105) == GAME_REDRAW);
    assert(!snake.active && snake.length == CELLS && last_cue == CUE_GROW);
    assert(save.best[0] == CELLS - 3);
    render(snake_draw);
    assert(snake_update(KEY_LEFT, 200) == GAME_MENU);
}

/* Compare the packed body with a plain list of cells over many random moves. */
static void snake_walk(void)
{
    uint8_t body[CELLS + 1];
    unsigned eaten = 0, walls = 0, bites = 0;
    uint32_t now = 0;
    for (unsigned game = 0; game < 3000; ++game) {
        snake_start(0, now);
        for (unsigned i = 0; i < 3; ++i) body[i] = 7 * COLS + 7 - i;
        while (snake.active) {
            unsigned length = snake.length, food = snake.food;
            int fx = (int)(food % COLS) - body[0] % COLS, fy = (int)(food / COLS) - body[0] / COLS;
            uint8_t key = random_below(8) == 0 ? 1u << random_below(4) :
                          fx ? (fx > 0 ? KEY_RIGHT : KEY_LEFT) : (fy > 0 ? KEY_DOWN : KEY_UP);
            now += 300;
            snake_update(key, now);
            int x = body[0] % COLS + (snake.direction == EAST) - (snake.direction == WEST);
            int y = body[0] / COLS + (snake.direction == SOUTH) - (snake.direction == NORTH);
            int wall = x < 0 || x >= COLS || y < 0 || y >= ROWS, bite = 0;
            unsigned cell = y * COLS + x, eats = !wall && cell == food;
            for (unsigned i = 0; !wall && i < length - !eats; ++i) bite |= body[i] == cell;
            assert(snake.active == !(wall || bite));
            walls += wall;
            bites += bite;
            if (!snake.active) break;
            for (unsigned i = length; i > 0; --i) body[i] = body[i - 1];
            body[0] = cell;
            eaten += eats;
            assert(snake.length == length + eats && snake.head == cell);
            unsigned at = snake.head;
            for (unsigned i = 0; i < snake.length; ++i) {
                assert(at == body[i] && at != snake.food);
                at = next_cell(at, i);
            }
        }
    }
    assert(eaten > 1000 && walls > 100 && bites > 100);
}

static void four_lines(uint32_t lines, uint32_t score)
{
    tetris_start(0, 0);
    well.lines = lines;
    well.score = score;
    for (int y = HEIGHT - 4; y < HEIGHT; ++y) well.rows[y] = FULL_ROW ^ 1;
    well.piece = 0;  /* Vertical I piece in the leftmost column. */
    well.rotation = 1;
    well.x = -2;
    well.y = HEIGHT - 4;
    tetris_start(1, 0);   /* resuming keeps the round */
    assert(well.active && well.x == -2 && well.y == HEIGHT-4 && well.lines == lines && well.score == score);
    assert(fits(well.x, well.y, well.rotation));
    render(tetris_draw);
    tetris_update(0, 0, 1);
    assert(tetris_update(0, 0, 351) == GAME_REDRAW);
    for (int y = 0; y < HEIGHT; ++y) assert(!well.rows[y]);
    assert(last_cue == CUE_GROW);
    render(tetris_draw);
}

static void tetris_controls(void)
{
    for (unsigned piece = 0; piece < TYPES; ++piece) {
        tetris_start(0, 0);
        well.piece = piece;
        for (unsigned r = 1; r <= 4; ++r) {
            assert(tetris_update(KEY_UP, KEY_UP, r) == GAME_REDRAW);
            assert(well.rotation == r % 4);
            render(tetris_draw);
        }
        tetris_update(KEY_LEFT, KEY_LEFT, 5);
        assert(well.x == 2);
        tetris_update(0, KEY_LEFT, 224);
        assert(well.x == 2);
        tetris_update(0, KEY_LEFT, 225);
        assert(well.x == 1);
        tetris_update(0, KEY_LEFT, 310);
        assert(well.x == 0);
        tetris_update(KEY_RIGHT, KEY_RIGHT, 311);
        assert(well.x == 1);
        tetris_update(0, 0, 710);
        assert(well.y == 1);
    }
}

int main(void)
{
    snake_last_cell();
    snake_walk();
    tetris_controls();
    four_lines(9, 100);
    assert(well.lines == 13 && well.score == 900);
    well.score = UINT32_MAX;   /* the widest number must still fit on the screen */
    render(tetris_draw);
    well.active = 0;
    save.best[1] = UINT32_MAX;
    render(tetris_draw);
}
