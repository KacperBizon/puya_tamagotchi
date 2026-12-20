/* Run the firmware loop with scripted time and keys, capturing SH1107 I2C writes.
 * Each step on stdin: time, pressed keys, held keys, light, fault, wake.
 *   fault: 0-15 fails data writes to that page, 16 none, 17 fails every I2C transfer.
 *   wake: 1 ends Stop mode on a switch edge that is not debounced yet; -1 fails the next attempt to start it.
 * Each frame on stdout: the panel (dark while it is off), then the Stop mode deadline
 * in ms (UINT32_MAX after a WFI sleep), the panel contrast and the number of songs
 * started so far, as native uint32. */
#undef NDEBUG   /* the bus checks must run in every build */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "board.h"
#include "buzzer.h"
#include "i2c.h"
#include "oled.h"
#include "timebase.h"

enum { NO_FAULT = OLED_PAGES, BUS_FAULT };

static uint32_t now;
static unsigned pressed, held, light, fault;
static int wake;
static uint8_t display[OLED_PAGES][OLED_WIDTH];
static uint8_t packet[1 + OLED_WIDTH];
static unsigned used, page, contrast;
static int display_on;
static uint32_t songs;

static void read_step(void)
{
    unsigned tick;
    int n = scanf("%u%u%u%u%u%d", &tick, &pressed, &held, &light, &fault, &wake);
    if (n == EOF) exit(0);
    assert(n == 6 && fault <= BUS_FAULT && wake >= -1 && wake <= 1);
    now = tick;
}

void board_init(void)
{
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);   /* frames are raw bytes: keep 0x0a as it is */
#endif
    read_step();
}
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
void buzzer_play(const buzzer_step_t *song, unsigned steps) { (void)song; (void)steps; ++songs; }
void buzzer_stop(void) {}

int i2c_start_write(uint8_t address)
{
    assert(address == 0x3c || address == 0x3d);
    used = 0;
    return fault != BUS_FAULT;
}

int i2c_put(uint8_t byte)
{
    assert(used < sizeof packet);
    packet[used++] = byte;
    return 1;
}

/* Apply a command packet the way the SH1107 does. */
static void command(const uint8_t *c, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) {
        switch (c[i]) {
        case 0xae: display_on = 0; break;
        case 0xaf: display_on = 1; break;
        case 0x81: assert(i + 1 < n); contrast = c[++i]; break;
        case 0xd5: case 0xad: case 0xdc: case 0xd3: case 0xa8: case 0xd9: case 0xdb: ++i; break;
        default:
            if ((c[i] & 0xf0) == 0xb0) {
                assert(i == 0 && n == 3 && c[1] == 0 && c[2] == 0x10);
                page = c[i] & 15;
            }
        }
    }
}

int i2c_stop(void)
{
    if (packet[0] == 0x40) {
        assert(used == 1 + OLED_WIDTH && page < OLED_PAGES);
        if (page == fault) return 0;
        memcpy(display[page], packet + 1, OLED_WIDTH);
    } else {
        assert(packet[0] == 0 && used > 1);
        command(packet + 1, used - 1);
    }
    return 1;
}

static void frame(uint32_t stop_ms)
{
    static const uint8_t dark[sizeof display];
    const uint32_t state[3] = {stop_ms, contrast, songs};
    if (fwrite(display_on ? (const void *)display : dark, sizeof display, 1, stdout) != 1 ||
        fwrite(state, sizeof state, 1, stdout) != 1 || fflush(stdout))
        exit(1);
}

void wait_for_interrupt(void)
{
    frame(UINT32_MAX);
    read_step();
}

int timebase_stop(uint32_t duration_ms)
{
    if (wake < 0) {
        wake = 0;   /* one failure, so firmware without a fallback retries at once instead of hanging */
        return -1;
    }
    frame(duration_ms);
    read_step();
    return wake > 0 || pressed || held;   /* any switch ends Stop mode */
}
