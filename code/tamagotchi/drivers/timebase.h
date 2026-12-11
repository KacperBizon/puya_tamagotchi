/* 1 ms time base on SysTick. */
#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

void     timebase_init(void);                          /* start SysTick, 1 ms tick */
uint32_t millis(void);                                 /* ms since timebase_init(), wraps after ~49 days */
void     wait_for_interrupt(void);
void     delay_ms(uint32_t ms);                        /* busy wait */
void     timebase_set_tick_hook(void (*hook)(void));   /* called from the SysTick interrupt every 1 ms; keep it short */

/* Stop mode for up to duration_ms (capped at 250 s). Advances millis() by the time slept.
 * Returns 1 after a button wake, 0 after the timer wake, -1 if the wake timer could not start. */
int timebase_stop(uint32_t duration_ms);
#endif
