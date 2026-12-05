#include <assert.h>
#include "games/shadow.c"
static uint16_t reading;
int board_light(uint16_t *value) { *value = reading; return reading <= 4095; }
unsigned random_below(unsigned limit) { (void)limit; return 0; }
int main(void)
{
    shadow_start();
    reading = 3000;
    shadow_update(KEY_RIGHT, 0, 0);
    reading = 400;
    shadow_update(KEY_RIGHT, 0, 10);
    assert(!buttons && phase == RELEASE);
    uint32_t now = 100;
    for (unsigned round = 0; round < 10; ++round) {
        reading = 3000;
        shadow_update(0,0,now);
        shadow_update(0,0,now+20);
        assert(phase == WAIT);
        shadow_update(0,0,now+820);
        assert(phase == PRESENT);
        shadow_presented(now+900);
        reading = 400;
        shadow_update(0,0,now+950);
        shadow_update(0,0,now+970);
        assert(points == 93*(round+1));
        shadow_update(0,0,now+990);
        assert(phase == (round == 9 ? RESULT : RELEASE));
        now += 1100;
    }
    shadow_store();
    assert(save.shadow_best[0] == 930);
    shadow_start();
    reading = 4096;
    shadow_update(KEY_RIGHT,0,now);
    assert(buttons && phase == RELEASE);
}
