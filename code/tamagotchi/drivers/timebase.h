/* 1 ms time base on SysTick. */
#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

void     timebase_init(void);                          /* start SysTick, 1 ms tick */
uint32_t millis(void);                                 /* ms since timebase_init(), wraps after ~49 days */
void     wait_for_interrupt(void);
void     delay_ms(uint32_t ms);                        /* busy wait */
void     timebase_set_tick_hook(void (*hook)(void));   /* called from the SysTick interrupt every 1 ms; keep it short */

int timebase_stop(uint32_t duration_ms);
#endif
