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

/* Every save erases one of four flash slots, so saves are batched to limit wear. */
enum {
    CHECKPOINT_MS = 3600000,        /* idle save of the pet clock; a power cut rewinds at most this */
    ROUND_CHECKPOINT_MS = 120000,   /* save of a running arcade round */
    PET_SAVE_DELAY_MS = 5000,       /* one save for a burst of pet care */
    SAVE_GAP_MS = 100,              /* between save attempts */
    SAVE_RETRY_MS = 10000,          /* after a failed save; Stop mode is allowed meanwhile */
    STOP_RETRY_MS = 1000,           /* after Stop mode failed to start */
    WAKE_SETTLE_MS = 50             /* covers the 20 ms debounce plus switch bounce */
};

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

/* An arcade round that advances without input keeps the screen on. */
static int running(void)
{
    switch (selected) {
    case APP_SNAKE: return snake_running();
    case APP_TETRIS: return tetris_running();
    case APP_SHADOW: return shadow_running();
    }
    return 0;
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
            int restored = selected == APP_SNAKE ? snake_restore(now) :
                           selected == APP_TETRIS ? tetris_restore(now) :
                           selected == APP_SHADOW ? shadow_restore() : 0;
            if (restored) screen = PLAY;
            else launch(now);   /* unusable save: start a new round */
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
    uint32_t saved_at = millis(), attempted = saved_at, save_gap = SAVE_GAP_MS;
    uint32_t pet_changed_at = saved_at;
    int pending_save = 0, pet_unsaved = 0;
    int online = oled_init();
    uint32_t retried = millis(), animated = retried;
    uint32_t active_at = retried, woke_at = retried - WAKE_SETTLE_MS;
    uint32_t stop_failed_at = retried - STOP_RETRY_MS;
    unsigned power = 2, phase = 0;
    int dirty = 1, wait_release = 0;
    for (;;) {
        uint32_t now = millis();
        uint8_t held;
        uint8_t keys = board_buttons(&held);
        if (keys || held || (screen == PLAY && running())) active_at = now;
        unsigned level = now - active_at >= 60000 ? 0 : now - active_at >= 15000 ? 1 : 2;
        if (level != power) {
            if (!power && level) wait_release = 1;
            power = level;
            if (online) online = oled_power(power);
            dirty = 1;
        }
        if (wait_release) {
            keys = 0;
            /* After a Stop wake the press may not be debounced yet: give it time to show up as held. */
            if (!held && now - woke_at >= WAKE_SETTLE_MS) wait_release = 0;
            held = 0;
        }
        if (pet_tick(now, power && screen == PLAY && selected == APP_PET) && screen == PLAY && selected == APP_PET) dirty = 1;
        enum Screen before = screen;
        /* With the display off nothing advances. A round that runs on its own keeps the display on,
         * so only a prompt could move here, and it would start a round with nobody watching. */
        GameUpdate action = power ? update(keys, held, now) : GAME_IDLE;
        if (action == GAME_MENU) {
            screen = MENU;
            feedback_stop();
        }
        int arcade = selected != APP_PET && (before == PLAY || screen == PLAY);
        if (arcade && (action != GAME_IDLE || now-saved_at >= ROUND_CHECKPOINT_MS)) {
            unsigned resumable = save.resumable[selected];
            if (selected == APP_SNAKE) snake_store(now);
            if (selected == APP_TETRIS) tetris_store(now);
            if (selected == APP_SHADOW) shadow_store();
            save.seed[selected] = random_state();
            pending_save |= resumable != save.resumable[selected] || before != screen ||
                            (save.resumable[selected] && now-saved_at >= ROUND_CHECKPOINT_MS);
        }
        if (selected == APP_PET && before == PLAY && keys && action == GAME_REDRAW) {
            pet_unsaved = 1;
            pet_changed_at = now;
        }
        pending_save |= now-saved_at >= CHECKPOINT_MS ||
                        (pet_unsaved && now-pet_changed_at >= PET_SAVE_DELAY_MS) ||
                        save.pet[0] != pet_stage();
        if (pending_save && now-attempted >= save_gap) {
            attempted = now;
            pet_store(now);
            if (save_commit()) {
                pending_save = pet_unsaved = 0;
                saved_at = now;
                save_gap = SAVE_GAP_MS;
            } else {
                save_gap = SAVE_RETRY_MS;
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
        /* Retry a failed panel with the display off too, or it could stay lit through Stop mode.
         * oled_init() leaves it on at full contrast, so restore the current power level. */
        if (!online && now - retried >= 1000u) {
            online = oled_init() && (power == 2 || oled_power(power));
            retried = millis();
            dirty = 1;
        }
        if (power && online && dirty) {
            online = draw(phase);
            if (!online) retried = millis();
            else if (screen == PLAY && selected == APP_SHADOW) shadow_presented(millis());
            dirty = 0;
        }
        /* A save due now holds off Stop mode. A failing save only sets the wake-up time for its retry. */
        int save_due = pending_save && save_gap == SAVE_GAP_MS;
        if (!power && !save_due && now - stop_failed_at >= STOP_RETRY_MS) {
            uint32_t deadline;
            if (pending_save) {
                deadline = save_gap - (now-attempted);
            } else {
                uint32_t elapsed = now-saved_at;
                deadline = elapsed < CHECKPOINT_MS ? CHECKPOINT_MS-elapsed : 0;
            }
            uint32_t pet_due = pet_next_update(now);
            if (pet_due < deadline) deadline = pet_due;
            if (!online && deadline > 1000u) deadline = 1000u;   /* the panel may still be lit: wake to retry it */
            int woke = timebase_stop(deadline);
            if (woke > 0) {
                active_at = woke_at = millis();
                wait_release = 1;
            } else if (woke < 0) {
                stop_failed_at = now;   /* fall back to WFI sleep for a while */
            }
        } else wait_for_interrupt();
    }
}
