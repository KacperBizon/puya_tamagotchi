#include "games.h"
#include "board.h"
#include "gfx.h"
#include "random.h"
#include "save.h"

enum Phase { UNCOVER, COVER, RELEASE, WAIT, PRESENT, CATCH, RESULT };
static enum Phase phase;
#define game save.shadow   /* points, best[], round and buttons (1: play with UP instead of the sensor) */
static unsigned bright, low, high, streak;
static uint32_t sampled, started, delay;

void shadow_start(int resume)
{
    if (!resume) game.buttons = game.round = game.points = 0;
    phase = game.buttons ? RELEASE : UNCOVER;
    streak = 0;
}

/* Only the timed phases run on their own; the prompts wait for the player and may sleep. */
int shadow_running(void)
{
    return phase == WAIT || phase == PRESENT || phase == CATCH;
}

void shadow_presented(uint32_t now)
{
    if (phase == PRESENT) {
        started = now;
        phase = CATCH;
    }
}

GameUpdate shadow_update(uint8_t keys, uint8_t held, uint32_t now)
{
    uint16_t light = 0;
    if (phase == RESULT) {
        if (keys & KEY_LEFT) return GAME_MENU;
        if (!(keys & KEY_UP)) return GAME_IDLE;
        shadow_start(0);
        return GAME_REDRAW;
    }
    if (phase == UNCOVER || phase == COVER) {
        if (!(keys & KEY_RIGHT)) return GAME_IDLE;
        if (!board_light(&light)) game.buttons = 1;
        if (phase == UNCOVER && !game.buttons) {
            bright = light;
            phase = COVER;
        } else {
            if (bright <= light + 80u) game.buttons = 1;
            if (game.buttons && game.round) game.round = game.points = 0;
            if (!game.buttons) {
                low = light + (bright-light)/3;
                high = bright - (bright-light)/3;
            }
            phase = RELEASE;
        }
        return GAME_REDRAW;
    }
    if (now - sampled < 20 && !game.buttons) return GAME_IDLE;
    sampled = now;
    if (!game.buttons && !board_light(&light)) {
        shadow_start(0);
        game.buttons = 1;
        phase = RELEASE;
        return GAME_REDRAW;
    }
    int covered = game.buttons ? !!(held & KEY_UP) : light <= low;
    int released = game.buttons ? !(held & KEY_UP) : light >= high;
    if (phase == RELEASE) {
        streak = released ? streak + 1 : 0;
        if (streak < 2) return GAME_IDLE;
        streak = 0;
        started = now;
        delay = 800 + random_below(2200);
        phase = WAIT;
        return GAME_REDRAW;
    }
    streak = covered ? streak + 1 : 0;
    uint32_t elapsed = now - started;
    if (streak >= 2 || (phase == CATCH && elapsed >= 1000)) {
        if (phase == CATCH && elapsed < 1000) game.points += 100 - elapsed/10;
        phase = ++game.round == SHADOW_ROUNDS ? RESULT : RELEASE;
        if (phase == RESULT && game.points > game.best[game.buttons]) game.best[game.buttons] = game.points;
        streak = 0;
        return GAME_REDRAW;
    }
    if (phase == WAIT && elapsed >= delay) {
        phase = PRESENT;
        return GAME_REDRAW;
    }
    return GAME_IDLE;
}

void shadow_draw(void)
{
    static const char *const prompts[] = {"UNCOVER SENSOR","COVER SENSOR","RELEASE","WAIT","CATCH","CATCH","FINISHED"};
    gfx_center(8,"SHADOW CATCH",1);
    gfx_center(47,prompts[phase],1);
    if (phase <= COVER) gfx_center(70,"RIGHT TO SAMPLE",1);
    else if (phase == RESULT) {
        gfx_text(20,70,"BEST",1);
        gfx_number(65,70,game.best[game.buttons]);
        gfx_center(114,"UP TO REPLAY",1);
    } else gfx_center(70,game.buttons ? "UP TO CATCH" : "COVER TO CATCH",1);
    gfx_text(20,91,"POINTS",1);
    gfx_number(70,91,game.points);
}
