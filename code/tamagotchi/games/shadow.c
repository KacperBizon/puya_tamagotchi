#include "games.h"
#include "board.h"
#include "gfx.h"
#include "random.h"

enum Phase { UNCOVER, COVER, RELEASE, WAIT, PRESENT, CATCH, RESULT };
static enum Phase phase;
static unsigned bright, low, high, streak, buttons, round_no, points, best[2];
static uint32_t sampled, started, delay;

void shadow_start(void)
{
    phase = UNCOVER;
    buttons = streak = round_no = points = 0;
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
        shadow_start();
        return GAME_REDRAW;
    }
    if (phase == UNCOVER || phase == COVER) {
        if (!(keys & KEY_RIGHT)) return GAME_IDLE;
        if (!board_light(&light)) buttons = 1;
        if (phase == UNCOVER && !buttons) {
            bright = light;
            phase = COVER;
        } else {
            if (bright <= light + 80u) buttons = 1;
            if (buttons && round_no) round_no = points = 0;
            if (!buttons) {
                low = light + (bright-light)/3;
                high = bright - (bright-light)/3;
            }
            phase = RELEASE;
        }
        return GAME_REDRAW;
    }
    if (now - sampled < 20 && !buttons) return GAME_IDLE;
    sampled = now;
    if (!buttons && !board_light(&light)) {
        shadow_start();
        buttons = 1;
        phase = RELEASE;
        return GAME_REDRAW;
    }
    int covered = buttons ? !!(held & KEY_UP) : light <= low;
    int released = buttons ? !(held & KEY_UP) : light >= high;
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
        if (phase == CATCH && elapsed < 1000) points += 100 - elapsed/10;
        phase = ++round_no == 10 ? RESULT : RELEASE;
        if (phase == RESULT && points > best[buttons]) best[buttons] = points;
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
        gfx_number(65,70,best[buttons]);
        gfx_center(114,"UP TO REPLAY",1);
    } else gfx_center(70,buttons ? "UP TO CATCH" : "COVER TO CATCH",1);
    gfx_text(20,91,"POINTS",1);
    gfx_number(70,91,points);
}

#include "save.h"
#include "art.h"
void shadow_store(void)
{
    save.shadow_round = round_no;
    save.shadow_points = points;
    save.shadow_mode = buttons;
    save.shadow_best[0] = best[0];
    save.shadow_best[1] = best[1];
    /* Before the first round ends there is nothing to resume. */
    save.resumable[APP_SHADOW] = phase != RESULT && round_no > 0;
}
int shadow_restore(void)
{
    shadow_start();
    best[0] = save.shadow_best[0];
    best[1] = save.shadow_best[1];
    if (save.shadow_round >= 10 || save.shadow_mode > 1 ||
        save.shadow_points > 100u * save.shadow_round) {
        save.resumable[APP_SHADOW] = 0;
        return 0;
    }
    round_no = save.shadow_round;
    points = save.shadow_points;
    buttons = save.shadow_mode;
    if (buttons) phase = RELEASE;
    if (!round_no) save.resumable[APP_SHADOW] = 0;
    return 1;
}
