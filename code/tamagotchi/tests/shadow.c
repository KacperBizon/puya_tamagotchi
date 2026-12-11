#undef NDEBUG   /* the checks call the code under test inside assert() */
#include <assert.h>
#include "games/shadow.c"
static uint16_t reading;
int board_light(uint16_t *value) { *value = reading; return reading <= 4095; }
unsigned random_below(unsigned limit) { (void)limit; return 0; }
int main(void)
{
    shadow_start();
    assert(!shadow_running());
    shadow_store();
    assert(!save.resumable[APP_SHADOW]);   /* nothing to resume before a round ends */
    reading = 3000;
    shadow_update(KEY_RIGHT, 0, 0);
    reading = 400;
    shadow_update(KEY_RIGHT, 0, 10);
    assert(!buttons && phase == RELEASE && !shadow_running());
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
        assert(points == 93*(round+1));
        shadow_update(0,0,now+990);
        assert(phase == (round == 9 ? RESULT : RELEASE));
        shadow_store();
        assert(save.resumable[APP_SHADOW] == (round < 9));
        now += 1100;
    }
    assert(save.shadow_best[0] == 930 && !shadow_running());
    shadow_start();
    reading = 4096;
    shadow_update(KEY_RIGHT,0,now);
    assert(buttons && phase == RELEASE);

    /* Out-of-range saves restart the game but keep the best scores. */
    save.shadow_best[0] = 640;
    save.shadow_best[1] = 720;
    best[0] = best[1] = 0;
    save.shadow_round = 3;
    save.shadow_points = 250;
    save.shadow_mode = 2;
    assert(!shadow_restore() && !buttons && !round_no && phase == UNCOVER);
    assert(best[0] == 640 && best[1] == 720);
    save.shadow_mode = 1;
    assert(shadow_restore() && buttons && round_no == 3 && points == 250 && phase == RELEASE);
    save.shadow_points = 301;
    assert(!shadow_restore());
    save.shadow_points = 0;
    save.shadow_round = 10;
    assert(!shadow_restore());
}
