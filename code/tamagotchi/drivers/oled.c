/* SH1107 128x128 OLED over I2C, page addressing. */
#include "oled.h"
#include "i2c.h"
#include "timebase.h"

/* ---- panel options (override with -D on the compiler command line) ---- */
#ifndef OLED_ADDR
#define OLED_ADDR       0x3C    /* 7-bit I2C address (some modules use 0x3D) */
#endif
#ifndef OLED_DCDC_CMD
#define OLED_DCDC_CMD   0x8A    /* DC-DC setting byte; try 0x8B if the panel stays dark */
#endif
#ifndef OLED_SEG_REMAP
#define OLED_SEG_REMAP  0xA0    /* 0xA1 mirrors the image horizontally */
#endif
#ifndef OLED_COM_SCAN
#define OLED_COM_SCAN   0xC0    /* 0xC8 flips the image vertically */
#endif

static int begin(uint8_t control)               /* 0x00 = commands, 0x40 = data */
{
    return i2c_start_write(OLED_ADDR) && i2c_put(control);
}

static int send_cmds(const uint8_t *c, unsigned n)
{
    if (!begin(0x00)) return 0;
    for (unsigned i = 0; i < n; i++) {
        if (!i2c_put(c[i])) return 0;
    }
    return i2c_stop();
}

static int goto_row(unsigned row)
{
    uint8_t c[3] = { (uint8_t)(0xB0u | row), 0x00, 0x10 };   /* page, column 0 */
    return send_cmds(c, 3);
}

int oled_page(unsigned page, const uint8_t *data)
{
    if (!goto_row(page) || !begin(0x40)) return 0;
    for (unsigned x = 0; x < OLED_WIDTH; ++x)
        if (!i2c_put(data[x])) return 0;
    return i2c_stop();
}

int oled_init(void)
{
    static const uint8_t init[] = {
        0xAE,                   /* display off */
        0xD5, 0x51,             /* clock divide / oscillator */
        0x20,                   /* page addressing mode */
        0x81, 0x4F,             /* contrast */
        0xAD, OLED_DCDC_CMD,    /* DC-DC setting */
        OLED_SEG_REMAP,
        OLED_COM_SCAN,
        0xDC, 0x00,             /* display start line */
        0xD3, 0x00,             /* display offset */
        0xA8, 0x7F,             /* multiplex ratio: 128 rows */
        0xD9, 0x22,             /* pre-charge */
        0xDB, 0x35,             /* VCOM deselect */
        0xA4,                   /* follow RAM content */
        0xA6                    /* normal (not inverted) */
    };
    static const uint8_t on = 0xAF;

    static const uint8_t blank[OLED_WIDTH] = {0};
    if (!send_cmds(init, sizeof init)) return 0;
    for (unsigned page = 0; page < OLED_PAGES; ++page)
        if (!oled_page(page, blank)) return 0;
    delay_ms(100);
    return send_cmds(&on, 1);
}

int oled_power(unsigned level)
{
    uint8_t cmds[] = {0x81, level == 1 ? 0x10 : 0x4f, level ? 0xaf : 0xae};
    return send_cmds(cmds, sizeof cmds);
}
