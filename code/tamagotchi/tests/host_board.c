/* Run the firmware loop with scripted time and keys, capturing SH1107 I2C writes. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "buzzer.h"
#include "i2c.h"
#include "oled.h"
#include "timebase.h"

static uint32_t now;
static unsigned pressed, held, light, fail_page;
static uint8_t display[OLED_PAGES][OLED_WIDTH];
static uint8_t packet[1 + OLED_WIDTH];
static unsigned used, page;

static void read_step(void)
{
    unsigned tick;
    int n = scanf("%u%u%u%u%u", &tick, &pressed, &held, &light, &fail_page);
    if (n == EOF) exit(0);
    assert(n == 5);
    now = tick;
}

void board_init(void) { read_step(); }
uint32_t millis(void) { return now; }
void delay_ms(uint32_t ms) { (void)ms; }

uint8_t board_buttons(uint8_t *down)
{
    *down = held;
    return pressed;
}

int board_light(uint16_t *value)
{
    *value = light;
    return light <= 4095;
}

void board_leds(int red, int white) { (void)red; (void)white; }
void buzzer_play(const buzzer_step_t *song, unsigned steps) { (void)song; (void)steps; }
void buzzer_stop(void) {}

int i2c_start_write(uint8_t address)
{
    assert(address == 0x3c || address == 0x3d);
    used = 0;
    return 1;
}

int i2c_put(uint8_t byte)
{
    assert(used < sizeof packet);
    packet[used++] = byte;
    return 1;
}

int i2c_stop(void)
{
    if (packet[0] == 0x40) {
        assert(used == 1 + OLED_WIDTH && page < OLED_PAGES);
        if (page == fail_page) return 0;
        memcpy(display[page], packet + 1, OLED_WIDTH);
    } else {
        assert(packet[0] == 0);
        if ((packet[1] & 0xf0) == 0xb0) {
            assert(used == 4 && packet[2] == 0 && packet[3] == 0x10);
            page = packet[1] & 15;
        }
    }
    return 1;
}

void wait_for_interrupt(void)
{
    if (fwrite(display, sizeof display, 1, stdout) != 1 || fflush(stdout)) exit(1);
    read_step();
}

int timebase_stop(uint32_t duration_ms) { (void)duration_ms; wait_for_interrupt(); return 0; }
