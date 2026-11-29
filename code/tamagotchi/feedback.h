#ifndef FEEDBACK_H
#define FEEDBACK_H

#include <stdint.h>

enum Cue { CUE_MOVE, CUE_GOOD, CUE_GROW, CUE_LOSS };
void feedback(enum Cue cue, uint32_t now);
void feedback_update(uint32_t now);
void feedback_stop(void);

#endif
