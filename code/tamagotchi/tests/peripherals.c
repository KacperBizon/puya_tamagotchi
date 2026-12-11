#undef NDEBUG   /* the checks call the code under test inside assert() */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

/* Retain separate storage for each peripheral register touched by the test. */
static uint32_t *reg(uintptr_t address)
{
    static struct { uintptr_t address; uint32_t value; } regs[64];
    for (unsigned i = 0; i < 64; ++i) {
        if (!regs[i].address) regs[i].address = address;
        if (regs[i].address == address) return &regs[i].value;
    }
    abort();
}
#define REG32(a) (*reg(a))
#include "drivers/board.c"
#include "drivers/buzzer.c"
#include "drivers/i2c.c"

static int release_bus;
uint32_t millis(void)
{
    static uint32_t tick;
    if (release_bus) I2C_CR1 &= ~CR1_STOP;
    return tick++;
}

void delay_ms(uint32_t ms) { (void)ms; }
void timebase_init(void) {}
void timebase_set_tick_hook(void (*hook)(void)) { (void)hook; }

static void switches(unsigned keys, unsigned ticks)
{
    GPIO_IDR(GPIOA_BASE) = (~keys & 15u) << 4;
    while (ticks--) board_tick();
}

int main(void)
{
    uint8_t held;
    for (unsigned key = KEY_UP; key <= KEY_LEFT; key <<= 1) {
        switches(key, 5);
        switches(0, 5);
        assert(board_buttons(&held) == 0 && held == 0);
        switches(key, 21);
        assert(board_buttons(&held) == key && held == key);
        switches(key, 30);
        assert(board_buttons(&held) == 0 && held == key);
        switches(0, 21);
        assert(board_buttons(&held) == 0 && held == 0);
    }
    switches(KEY_RIGHT, 21);
    board_buttons(&held);
    switches(KEY_LEFT | KEY_RIGHT, 21);
    assert(board_buttons(&held) == (KEY_LEFT | KEY_HOME));
    assert(held == (KEY_RIGHT | KEY_LEFT));

    static const buzzer_step_t song[] = {NOTE(C4, 80), NOTE(REST, 20)};
    buzzer_init();
    buzzer_play_song(song);
    assert(TIM1_CCR2 && buzzer_playing());
    for (unsigned t = 0; t < 80; ++t) buzzer_tick();
    assert(!TIM1_CCR2 && buzzer_playing());
    for (unsigned t = 0; t < 20; ++t) buzzer_tick();
    assert(!buzzer_playing());

    i2c_init();
    I2C_SR1 = SR1_BTF;
    assert(!i2c_stop());  /* STOP stays set through the deadline. */
    assert(I2C_CR1 == CR1_PE);
    release_bus = 1;
    assert(i2c_stop());
    I2C_SR1 = SR1_TXE | SR1_AF;
    assert(!i2c_put(0x55));
    assert(!I2C_DR);
}
