#undef NDEBUG   /* the checks call the code under test inside assert() */
#include <assert.h>
#include "games/shadow.c"
static uint16_t reading;
int board_light(uint16_t *value) { *value = reading; return reading <= 4095; }
unsigned random_below(unsigned limit) { (void)limit; return 0; }
int main(void)
{
    shadow_start(0);
    assert(!shadow_running());
    assert(!game.round);   /* nothing to resume before a round ends */
    reading = 3000;
    shadow_update(KEY_RIGHT, 0, 0);
    reading = 400;
    shadow_update(KEY_RIGHT, 0, 10);
    assert(!game.buttons && phase == RELEASE && !shadow_running());
    uint32_t now = 100;
    for (unsigned round = 0; round < 10; ++round) {
        reading = 3000;
        shadow_update(0,0,now);
        shadow_update(0,0,now+20);
        assert(phase == WAIT && shadow_running());
        shadow_update(0,0,now+820);
        assert(phase == PRESENT);
        shadow_presented(now+900);
        reading = 400;
        shadow_update(0,0,now+950);
        shadow_update(0,0,now+970);
        assert(game.points == 93*(round+1));
        shadow_update(0,0,now+990);
        assert(phase == (round == 9 ? RESULT : RELEASE));
        assert(game.round == round + 1);
        now += 1100;
    }
    assert(game.best[0] == 930 && !shadow_running());
    shadow_start(0);
    reading = 4096;
    shadow_update(KEY_RIGHT,0,now);
    assert(game.buttons && phase == RELEASE);

    /* A round played with UP resumes ready to go; one with the sensor has to be calibrated again. */
    shadow_start(0);
    game.round = 3;
    game.points = 250;
    game.buttons = 1;
    shadow_start(1);
    assert(phase == RELEASE && game.round == 3 && game.points == 250);
    game.buttons = 0;
    shadow_start(1);
    assert(phase == UNCOVER && game.round == 3 && game.points == 250);
    shadow_start(0);
    assert(!game.round && !game.points && game.best[0] == 930);
}
