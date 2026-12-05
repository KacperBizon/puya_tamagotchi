#include "art.h"
#include "save.h"
#include "board.h"
#include "feedback.h"
#include "games/games.h"
#include "games/random.h"
#include "gfx.h"
#include "drivers/oled.h"
#include "timebase.h"

enum Screen { TITLE, MENU, CONTINUE, PLAY };
static enum Screen screen;
static unsigned selected;

static void launch(uint32_t now)
{
    screen = PLAY;
    switch (selected) {
    case APP_PET: pet_enter(now); break;
    case APP_SHADOW: shadow_start(); break;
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
        else if (keys & KEY_RIGHT) {
            if (save.resumable[selected]) screen = CONTINUE;
            else launch(now);
        }
        else if (keys & KEY_LEFT) screen = TITLE;
        else return GAME_IDLE;
    } else if (screen == CONTINUE) {
        if (keys & KEY_LEFT) screen = MENU;
        else if (keys & KEY_DOWN) launch(now);
        else if (keys & KEY_RIGHT) {
            random_seed(save.seed[selected]);
            if (selected == APP_SNAKE) snake_restore(now);
            if (selected == APP_TETRIS) tetris_restore(now);
            if (selected == APP_SHADOW) shadow_restore();
            screen = PLAY;
        } else return GAME_IDLE;
    } else {
        if (keys & KEY_HOME) return GAME_MENU;
        switch (selected) {
        case APP_PET: return pet_input(keys, now);
        case APP_SHADOW: return shadow_update(keys, held, now);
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
        else if (screen == CONTINUE) {
            gfx_center(40,"RIGHT RESUME",1);
            gfx_center(65,"DOWN NEW GAME",1);
        }
        else if (selected == APP_PET) pet_draw(phase);
        else if (selected == APP_SNAKE) snake_draw();
        else if (selected == APP_SHADOW) shadow_draw();
        else tetris_draw();
        if (!oled_page(page, gfx_data())) return 0;
    }
    return 1;
}

int main(void)
{
    board_init();
    pet_enter(millis());
    if (save_load()) { pet_restore(millis()); shadow_restore(); }
    uint32_t saved_at = millis(), attempted = saved_at;
    int pending_save = 0;
    int online = oled_init();
    uint32_t retried = millis(), animated = retried;
    uint32_t active_at = retried;
    unsigned power = 2, phase = 0;
    int dirty = 1, wait_release = 0;
    for (;;) {
        uint32_t now = millis();
        uint8_t held;
        uint8_t keys = board_buttons(&held);
        if (keys || held || (screen == PLAY && selected != APP_PET && save.resumable[selected])) active_at = now;
        unsigned level = now - active_at >= 60000 ? 0 : now - active_at >= 15000 ? 1 : 2;
        if (level != power) {
            if (!power && level) wait_release = 1;
            power = level;
            if (online) online = oled_power(power);
            dirty = 1;
        }
        if (wait_release) {
            keys = 0;
            if (!held) wait_release = 0;
            held = 0;
        }
        if (pet_tick(now, power && screen == PLAY && selected == APP_PET) && screen == PLAY && selected == APP_PET) dirty = 1;
        enum Screen before = screen;
        GameUpdate action = update(keys, held, now);
        if (action == GAME_MENU) {
            screen = MENU;
            feedback_stop();
        }
        int arcade = selected != APP_PET && (before == PLAY || screen == PLAY);
        if (arcade && (action != GAME_IDLE || now-saved_at >= 30000)) {
            unsigned resumable = save.resumable[selected], round = save.shadow_round;
            if (selected == APP_SNAKE) snake_store(now);
            if (selected == APP_TETRIS) tetris_store(now);
            if (selected == APP_SHADOW) shadow_store();
            save.seed[selected] = random_state();
            pending_save |= resumable != save.resumable[selected] || round != save.shadow_round ||
                            before != screen || (save.resumable[selected] && now-saved_at >= 30000);
        }
        pending_save |= now-saved_at >= 900000 ||
                        (selected == APP_PET && before == PLAY && keys && action == GAME_REDRAW) ||
                        save.pet[0] != pet_stage();
        if (pending_save && now-attempted >= 100) {
            attempted = now;
            pet_store(now);
            if (save_commit()) {
                pending_save = 0;
                saved_at = now;
            }
        }
        if (before != screen) wait_release = 1;
        if (action != GAME_IDLE) dirty = 1;
        feedback_update(now);
        if (now - animated >= 180u) {
            animated = now;
            phase = (phase + 1) & 3u;
            if (screen != PLAY || selected == APP_PET) dirty = 1;
        }
        if (power && !online && now - retried >= 1000u) {
            online = oled_init();
            retried = millis();
            dirty = 1;
        }
        if (power && online && dirty) {
            online = draw(phase);
            if (!online) retried = millis();
            else if (screen == PLAY && selected == APP_SHADOW) shadow_presented(millis());
            dirty = 0;
        }
        if (!power && !pending_save) {
            uint32_t elapsed = now-saved_at;
            uint32_t deadline = elapsed < 900000 ? 900000-elapsed : 0;
            uint32_t pet_due = pet_next_update(now);
            if (pet_due < deadline) deadline = pet_due;
            if (timebase_stop(deadline)) {
                active_at = millis();
                wait_release = 1;
                delay_ms(22);
            }
        } else wait_for_interrupt();
    }
}
