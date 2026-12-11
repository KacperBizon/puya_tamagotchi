#include "timebase.h"
#include "py32.h"

#define SYST_CSR  REG32(0xE000E010UL)
#define SYST_RVR  REG32(0xE000E014UL)
#define SYST_CVR  REG32(0xE000E018UL)

static volatile uint32_t g_ms;
static void (* volatile g_hook)(void);

/* Overrides the weak handler in startup.c */
void SysTick_Handler(void)
{
    void (*hook)(void) = g_hook;
    g_ms++;
    if (hook) hook();
}

void timebase_set_tick_hook(void (*hook)(void)) { g_hook = hook; }

void timebase_init(void)
{
    SYST_RVR = (SYSCLK_HZ / 1000u) - 1u;   /* 1 ms */
    SYST_CVR = 0;
    SYST_CSR = 7u;                         /* enable | interrupt | core clock */
}

uint32_t millis(void) { return g_ms; }

void wait_for_interrupt(void) { __asm volatile ("wfi"); }

void delay_ms(uint32_t ms)
{
    uint32_t t = g_ms;
    while ((g_ms - t) < ms) { }
}

#define LPTIM(offset) REG32(0x40007c00u + (offset))
#define EXTI(offset) REG32(0x40021800u + (offset))
#define BUTTON_LINES 0xf0u
#define TIMER_LINE (1u << 29)
static volatile unsigned button_wake;

void EXTI4_15_Handler(void)
{
    EXTI(0x0c) = BUTTON_LINES;
    button_wake = 1;
}

void LPTIM1_Handler(void)
{
    LPTIM(4) = 2;
    EXTI(0x0c) = TIMER_LINE;
}

int timebase_stop(uint32_t duration_ms)
{
    static unsigned fractional;
    RCC_APBENR1 |= (1u << 28) | (1u << 31);
    REG32(0x40007000) = (REG32(0x40007000) & ~(3u << 14)) | (1u << 14);
    REG32(RCC_BASE + 0x60) |= 1;
    uint32_t start = millis();
    while (!(REG32(RCC_BASE + 0x60) & 2))
        if (millis()-start > 20) return -1;
    REG32(RCC_BASE + 0x54) = (REG32(RCC_BASE + 0x54) & ~(3u<<18)) | (1u<<18);
    LPTIM(0x10) = 0;
    LPTIM(0x0c) = 7u << 9;  /* LSI divided by 128, nominal 256 Hz */
    LPTIM(4) = 0x12;
    LPTIM(8) = 2;
    LPTIM(0x10) = 1;
    if (duration_ms > 250000) duration_ms = 250000;
    unsigned period = (duration_ms * 256u + 999u) / 1000u;
    if (period < 2) period = 2;
    LPTIM(0x18) = period - 1;
    start = millis();
    while (!(LPTIM(0) & 16))
        if (millis()-start > 20) { LPTIM(0x10) = 0; return -1; }

    uint32_t irq = irq_save();
    EXTI(4) |= BUTTON_LINES;
    EXTI(0x0c) = BUTTON_LINES | TIMER_LINE;
    EXTI(0x80) |= BUTTON_LINES | TIMER_LINE;
    REG32(0xe000e100) = (1u<<7) | (1u<<17);
    button_wake = (REG32(0x50000010) & BUTTON_LINES) != BUTTON_LINES;
    SYST_CSR = 0;
    REG32(0xe000ed04) = 1u<<25; /* clear pending SysTick */
    LPTIM(0x10) |= 2; /* single shot */
    REG32(0xe000ed10) |= 4;
    if (!button_wake) __asm volatile("dsb\n wfi\n isb" ::: "memory");
    REG32(0xe000ed10) &= ~4u;
    unsigned ticks, previous;
    do {
        previous = LPTIM(0x1c);
        ticks = LPTIM(0x1c);
    } while (ticks != previous);
    if (LPTIM(0) & 2) ticks = period;
    button_wake |= !!(EXTI(0x0c) & BUTTON_LINES);
    LPTIM(0x10) = 0;
    EXTI(0x80) &= ~(BUTTON_LINES | TIMER_LINE);
    REG32(0xe000e180) = (1u<<7) | (1u<<17);
    REG32(0xe000e280) = (1u<<7) | (1u<<17);
    fractional += ticks * 1000;
    g_ms += fractional / 256;
    fractional %= 256;
    SYST_CVR = 0;
    SYST_CSR = 7;
    irq_restore(irq);
    return button_wake;
}
