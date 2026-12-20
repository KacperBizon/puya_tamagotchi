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
    ROUND_CHECKPOINT_MS = 120000,   /* save of a running round */
    SAVE_GAP_MS = 100,              /* between save attempts */
    SAVE_RETRY_MS = 10000,          /* after a failed save; Stop mode is allowed meanwhile */
    STOP_MAX_MS = 250000,           /* longest sleep the wake timer allows */
    STOP_RETRY_MS = 1000,           /* after Stop mode failed to start */
    WAKE_SETTLE_MS = 50             /* covers the 20 ms debounce plus switch bounce */
};

/* The selected game has an unfinished round in `save`. */
static int resumable(void)
{
    if (selected == APP_SNAKE) return save.snake.active;
    if (selected == APP_TETRIS) return save.tetris.active;
    return selected == APP_SHADOW && save.shadow.round && save.shadow.round < SHADOW_ROUNDS;
}

/* A round that advances without input keeps the screen on, and so does an open picture. */
static int running(void)
{
    if (selected == APP_SHADOW) return shadow_running();
    return selected == APP_GALLERY || resumable();
}

static void launch(int resume, uint32_t now)
{
    screen = PLAY;
    if (selected == APP_SNAKE) snake_start(resume, now);
    else if (selected == APP_TETRIS) tetris_start(resume, now);
    else if (selected == APP_SHADOW) shadow_start(resume);
    else if (selected == APP_GALLERY) gallery_show(0, now);
    else settings_start();
}

static GameUpdate update(uint8_t keys, uint8_t held, uint32_t now)
{
    if (screen == PLAY) {
        if (keys & KEY_HOME) return GAME_MENU;
        if (selected == APP_SNAKE) return snake_update(keys, now);
        if (selected == APP_TETRIS) return tetris_update(keys, held, now);
        if (selected == APP_SHADOW) return shadow_update(keys, held, now);
        if (selected == APP_GALLERY) return gallery_update(keys, now);
        return settings_update(keys, now);
    }
    if (!keys) return screen == TITLE && gallery_tick(now) ? GAME_REDRAW : GAME_IDLE;
    if (screen == TITLE) {
        random_seed(now);
        screen = MENU;
    } else if (screen == MENU) {
        if (keys & KEY_UP) selected = (selected ? selected : APP_COUNT) - 1;
        else if (keys & KEY_DOWN) selected = selected == APP_COUNT - 1 ? 0 : selected + 1;
        else if (keys & KEY_RIGHT) {
            if (resumable()) screen = CONTINUE;
            else launch(0, now);
        } else {
            screen = TITLE;
            gallery_show(save.cover, now);
        }
    } else {
        if (keys & KEY_LEFT) screen = MENU;
        else if (keys & (KEY_DOWN | KEY_RIGHT)) launch(!(keys & KEY_DOWN), now);
        else return GAME_IDLE;
    }
    feedback(CUE_MOVE, now);
    return GAME_REDRAW;
}

static int draw(unsigned phase)
{
    for (unsigned page = 0; page < OLED_PAGES; ++page) {
        gfx_begin(page);
        if (screen == TITLE) {
            art_title();
            gallery_draw_half();
        } else if (screen == MENU) {
            art_menu(selected, phase);
        } else if (screen == CONTINUE) {
            gfx_center(40, "RIGHT RESUME", 1);
            gfx_center(65, "DOWN NEW GAME", 1);
        }
        else if (selected == APP_SNAKE) snake_draw();
        else if (selected == APP_TETRIS) tetris_draw();
        else if (selected == APP_SHADOW) shadow_draw();
        else if (selected == APP_GALLERY) gallery_draw(page);
        else settings_draw();
        if (!oled_page(page, gfx_data())) return 0;
    }
    return 1;
}

int main(void)
{
    board_init();
    save_load();
    uint32_t saved_at = millis(), attempted = saved_at, save_gap = SAVE_GAP_MS;
    gallery_show(save.cover, saved_at);
    int pending_save = 0;
    int online = oled_init();
    uint32_t retried = millis(), animated = retried;
    uint32_t active_at = retried, woke_at = retried - WAKE_SETTLE_MS;
    uint32_t stop_failed_at = retried - STOP_RETRY_MS;
    unsigned power = 2, phase = 0;
    int dirty = 1, wait_release = 0, blank = 0;
    for (;;) {
        uint32_t now = millis();
        uint8_t held;
        uint8_t keys = board_buttons(&held);
        if (keys || held || (screen == PLAY && running())) active_at = now;
        if (keys) blank = 0;
        unsigned level = blank || now - active_at >= 60000 ? 0 : now - active_at >= 15000 ? 1 : 2;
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
        enum Screen before = screen;
        int was_resumable = resumable();
        /* With the display off nothing advances. A round that runs on its own keeps the display on,
         * so only a prompt could move here, and it would start a round with nobody watching. */
        GameUpdate action = power ? update(keys, held, now) : GAME_IDLE;
        if (action >= GAME_MENU) {
            if (action == GAME_MENU) screen = MENU;
            else blank = 1;
            feedback_stop();
        }
        /* Save when a round starts, ends or is left, and now and then while it runs. */
        if (selected < APP_GALLERY && (before == PLAY || screen == PLAY))
            pending_save |= was_resumable != resumable() || before != screen ||
                            (was_resumable && now-saved_at >= ROUND_CHECKPOINT_MS);
        pending_save |= action == GAME_SAVE;
        if (pending_save && now-attempted >= save_gap) {
            attempted = now;
            if (save_commit()) {
                pending_save = 0;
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
            if (screen == MENU) dirty = 1;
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
        /* A switch still held after GAME_SLEEP would end Stop mode at once and light the display. */
        if (!power && !held && !save_due && now - stop_failed_at >= STOP_RETRY_MS) {
            uint32_t deadline = pending_save ? save_gap - (now-attempted) : STOP_MAX_MS;
            if (!online && deadline > 1000u) deadline = 1000u;   /* the panel may still be lit: wake to retry it */
            int woke = timebase_stop(deadline);
            if (woke > 0) {
                active_at = woke_at = millis();
                blank = 0;
                wait_release = 1;
            } else if (woke < 0) {
                stop_failed_at = now;   /* fall back to WFI sleep for a while */
            }
        } else wait_for_interrupt();
    }
}
