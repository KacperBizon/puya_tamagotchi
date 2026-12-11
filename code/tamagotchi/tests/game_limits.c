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

static void snake_last_cell(void)
{
    snake_start(UINT32_MAX - 100);
    snake.length = CELLS - 1;
    /* A continuous zigzag covers every cell except the top left. */
    unsigned i = 0;
    for (unsigned y = 0; y < ROWS; ++y) {
        for (unsigned x = 0; x < COLS; ++x) {
            unsigned cell = y * COLS + (y % 2 ? COLS - 1 - x : x);
            if (cell) snake.body[i++] = cell;
        }
    }
    snake.direction = WEST;
    place_food();
    assert(snake.food == 0);
    snake_store(9);
    uint8_t expected[CELLS];
    copy_bytes(expected, snake.body, snake.length);
    snake_start(0);
    assert(snake_restore(9));
    assert(snake.length == CELLS-1);
    for (unsigned j = 0; j < snake.length; ++j) assert(snake.body[j] == expected[j]);
    render(snake_draw);
    assert(snake_update(0, 10) == GAME_REDRAW);
    assert(snake.finished && snake.length == CELLS && last_cue == CUE_GROW);
    render(snake_draw);
    assert(snake_update(KEY_LEFT, 11) == GAME_MENU);
}

static void four_lines(uint32_t lines, uint32_t score)
{
    tetris_start(0);
    well.lines = lines;
    well.score = score;
    for (int y = HEIGHT - 4; y < HEIGHT; ++y) well.rows[y] = FULL_ROW ^ 1;
    well.piece = 0;  /* Vertical I piece in the leftmost column. */
    well.rotation = 1;
    well.x = -2;
    well.y = HEIGHT - 4;
    tetris_store(10);
    tetris_start(0);
    assert(tetris_restore(10));
    assert(well.x == -2 && well.y == HEIGHT-4 && well.lines == lines && well.score == score);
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
        tetris_start(0);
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

/* Saves from another firmware layout must be refused before they index past the arrays. */
static void corrupt_saves(void)
{
    snake_start(0);
    snake_store(0);
    assert(snake_restore(0) && snake_running());
    save.snake[0] = 255;                 /* longer than the board */
    assert(!snake_restore(0));
    snake_start(0);
    snake_store(0);
    save.snake[1] = 0;                   /* head in the corner, body trailing west off the grid */
    assert(!snake_restore(0));
    snake_start(0);
    snake_store(0);
    save.snake[3] = 4;                   /* unknown direction */
    assert(!snake_restore(0));

    tetris_start(0);
    tetris_store(0);
    assert(tetris_restore(0) && tetris_running());
    save.tetris[58] = TYPES;             /* unknown piece */
    assert(!tetris_restore(0));
    tetris_start(0);
    tetris_store(0);
    save.tetris[57] = HEIGHT;            /* piece below the floor */
    assert(!tetris_restore(0));
    tetris_start(0);
    tetris_store(0);
    save.tetris[1] = 0xf0;               /* row 0 has cells outside the well */
    assert(!tetris_restore(0));
    tetris_start(0);
}

int main(void)
{
    corrupt_saves();
    snake_last_cell();
    tetris_controls();
    four_lines(9, 100);
    assert(well.lines == 13 && well.score == 900);
    four_lines(UINT32_MAX - 1, UINT32_MAX - 10);
    assert(well.lines == UINT32_MAX && well.score == UINT32_MAX);
    tetris_update(KEY_DOWN, KEY_DOWN, 400);
    assert(well.score == UINT32_MAX);
    well.finished = 1;
    render(tetris_draw);
}
