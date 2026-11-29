#include "art.h"
#include "board.h"
#include "feedback.h"
#include "games/games.h"
#include "games/random.h"
#include "gfx.h"
#include "drivers/oled.h"
#include "timebase.h"

enum Screen { TITLE, MENU, PLAY };
static enum Screen screen;
static unsigned selected;

static void launch(uint32_t now)
{
    screen = PLAY;
    switch (selected) {
    case APP_PET: pet_enter(now); break;
    case APP_SNAKE: snake_start(now); break;
    case APP_TETRIS: tetris_start(now); break;
    }
}

static GameUpdate update(uint8_t keys, uint8_t held, uint32_t now)
{
    if (screen == TITLE) {
        if (!keys) return GAME_IDLE;
        random_seed(now);
        screen = MENU;
    } else if (screen == MENU) {
        if (keys & KEY_UP) selected = (selected + APP_COUNT - 1) % APP_COUNT;
        else if (keys & KEY_DOWN) selected = (selected + 1) % APP_COUNT;
        else if (keys & KEY_RIGHT) launch(now);
        else if (keys & KEY_LEFT) screen = TITLE;
        else return GAME_IDLE;
    } else {
        if (keys & KEY_HOME) return GAME_MENU;
        switch (selected) {
        case APP_PET: return pet_input(keys, now);
        case APP_SNAKE: return snake_update(keys, now);
        case APP_TETRIS: return tetris_update(keys, held, now);
        }
    }
    feedback(CUE_MOVE, now);
    return GAME_REDRAW;
}

static int draw(unsigned phase)
{
    for (unsigned page = 0; page < OLED_PAGES; ++page) {
        gfx_begin(page);
        if (screen == TITLE) art_title(phase);
        else if (screen == MENU) art_menu(selected, phase);
        else if (selected == APP_PET) pet_draw(phase);
        else if (selected == APP_SNAKE) snake_draw();
        else tetris_draw();
        if (!oled_page(page, gfx_data())) return 0;
    }
    return 1;
}

int main(void)
{
    board_init();
    int online = oled_init();
    uint32_t retried = millis(), animated = retried;
    unsigned phase = 0;
    int dirty = 1, wait_release = 0;
    for (;;) {
        uint32_t now = millis();
        uint8_t held;
        uint8_t keys = board_buttons(&held);
        if (wait_release) {
            keys = 0;
            if (!held) wait_release = 0;
            held = 0;
        }
        if (pet_tick(now) && screen == PLAY && selected == APP_PET) dirty = 1;
        enum Screen before = screen;
        GameUpdate action = update(keys, held, now);
        if (action == GAME_MENU) {
            screen = MENU;
            feedback_stop();
        }
        if (before != screen) wait_release = 1;
        if (action != GAME_IDLE) dirty = 1;
        feedback_update(now);
        if (now - animated >= 180u) {
            animated = now;
            phase = (phase + 1) & 3u;
            if (screen != PLAY || selected == APP_PET) dirty = 1;
        }
        if (!online && now - retried >= 1000u) {
            online = oled_init();
            retried = millis();
            dirty = 1;
        }
        if (online && dirty) {
            online = draw(phase);
            if (!online) retried = millis();
            dirty = 0;
        }
        __asm volatile ("wfi");
    }
}
