#include "feedback.h"
#include "board.h"
#include "buzzer.h"
#include "save.h"

static uint32_t started;
static unsigned pulse_ms;

void feedback(enum Cue cue, uint32_t now)
{
    static const buzzer_step_t move[] = {NOTE(E5, 40)};
    static const buzzer_step_t good[] = {NOTE(C6, 65), NOTE(G6, 90)};
    static const buzzer_step_t grow[] = {NOTE(C6, 80), NOTE(E6, 80), NOTE(G6, 140)};
    static const buzzer_step_t loss[] = {NOTE(E4, 100), NOTE(C4, 190)};
    if (!save.muted) switch (cue) {
    case CUE_MOVE: buzzer_play_song(move); break;
    case CUE_GOOD: buzzer_play_song(good); break;
    case CUE_GROW: buzzer_play_song(grow); break;
    case CUE_LOSS: buzzer_play_song(loss); break;
    }
    started = now;
    pulse_ms = cue == CUE_LOSS ? 260u : 100u;
    board_leds(cue == CUE_LOSS, cue != CUE_LOSS);
}

void feedback_update(uint32_t now)
{
    if (pulse_ms && now - started >= pulse_ms) {
        pulse_ms = 0;
        board_leds(0, 0);
    }
}

void feedback_stop(void)
{
    buzzer_stop();
    pulse_ms = 0;
    board_leds(0, 0);
}
