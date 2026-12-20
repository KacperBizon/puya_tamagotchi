#include "board.h"
#include "buzzer.h"
#include "i2c.h"
#include "py32.h"
#include "timebase.h"

#define DEBOUNCE_MS      20u

#define GPIOA_BASE       0x50000000UL
#define GPIOB_BASE       0x50000400UL
#define GPIO_MODER(b)    REG32((b) + 0x00)
#define GPIO_OTYPER(b)   REG32((b) + 0x04)
#define GPIO_PUPDR(b)    REG32((b) + 0x0C)
#define GPIO_IDR(b)      REG32((b) + 0x10)
#define GPIO_BSRR(b)     REG32((b) + 0x18)
#define GPIO_AFRL(b)     REG32((b) + 0x20)

#define ADC_BASE         0x40012400UL
#define ADC_ISR          REG32(ADC_BASE + 0x00)
#define ADC_CR           REG32(ADC_BASE + 0x08)
#define ADC_CFGR2        REG32(ADC_BASE + 0x10)
#define ADC_SMPR         REG32(ADC_BASE + 0x14)
#define ADC_CHSELR       REG32(ADC_BASE + 0x28)
#define ADC_DR           REG32(ADC_BASE + 0x40)

#define HSI_TRIM_WORD    (*(volatile uint32_t *)0x1FFF0100UL)  /* factory HSI 24 MHz trim */

static void clock_init(void)
{
    /* Load the factory HSI trim exactly like Puya's SystemInit() does. */
    RCC_ICSCR = (RCC_ICSCR & 0xFFFF0000u) | HSI_TRIM_WORD;
}

static void set_bits(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    *reg = (*reg & ~mask) | value;
}

static void pin_write(uintptr_t b, unsigned pin, int high)
{
    GPIO_BSRR(b) = high ? (1u << pin) : (1u << (pin + 16u));
}

#define PIN_RED     0u
#define PIN_WHITE   1u
#define PIN_LDR_DRV 3u

static void led_red(int on)   { pin_write(GPIOA_BASE, PIN_RED, on); }     /* high = on */
static void led_white(int on) { pin_write(GPIOA_BASE, PIN_WHITE, on); }
static void ldr_power(int on) { pin_write(GPIOA_BASE, PIN_LDR_DRV, on); }

static void gpio_init(void)
{
    RCC_IOPENR |= (1u << 0) | (1u << 1);          /* GPIOA, GPIOB clocks */
    (void)RCC_IOPENR;

    /* Preload output levels before the pins become outputs: LEDs off, LDR off. */
    led_red(0);
    led_white(0);
    ldr_power(0);
    /* PA0, PA1 and PA3 outputs; PA4..PA7 buttons: inputs with pull-ups. */
    set_bits(&GPIO_PUPDR(GPIOA_BASE), 0xff00, 0x5500);
    set_bits(&GPIO_MODER(GPIOA_BASE), 0xffcf, 0x0045);

    /* PB0: TIM1_CH2 (AF2). PB1: ADC_IN0, analog.
     * PB3 SCL, PB4 SDA: I2C1 (AF6), open drain with internal pull-ups as a fallback. */
    set_bits(&GPIO_AFRL(GPIOB_BASE), 0x000ff00f, 0x00066002);
    GPIO_OTYPER(GPIOB_BASE) |= 0x18;
    set_bits(&GPIO_PUPDR(GPIOB_BASE), 0x03c0, 0x0140);
    set_bits(&GPIO_MODER(GPIOB_BASE), 0x03cf, 0x028e);
}

static int adc_init(void)
{
    uint32_t t;

    RCC_APBENR2 |= (1u << 20);              /* ADCEN */
    ADC_CFGR2 = (2u << 28);                 /* CKMODE = PCLK/4 -> 6 MHz (max 8 MHz at 1.7 V) */

    ADC_CR = (1u << 31);                    /* ADCAL */
    t = millis();
    while (ADC_CR & (1u << 31)) {
        if ((millis() - t) > 20u) return 0;
    }
    delay_ms(1);

    ADC_CHSELR = 1u;                        /* channel 0 = PB1 */

    ADC_SMPR = 7u;                          /* 239.5 cycles: LDR divider is high impedance */
    RCC_APBENR2 &= ~(1u << 20);
    return 1;
}

static int adc_read_once(uint16_t *out)
{
    uint32_t t;

    ADC_ISR = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);   /* clear EOSMP/EOC/EOSEQ/OVR */
    ADC_CR = (1u << 2) | 1u;                                  /* ADSTART (ADEN stays set) */
    t = millis();
    while (!(ADC_ISR & (1u << 2))) {                          /* EOC */
        if ((millis() - t) > 5u) return 0;
    }
    *out = (uint16_t)(ADC_DR & 0xFFFu);
    return 1;
}

static int adc_read_avg(uint16_t *out)       /* average of 8 samples */
{
    uint32_t sum = 0;
    uint16_t v;
    for (int i = 0; i < 8; i++) {
        if (!adc_read_once(&v)) return 0;
        sum += v;
    }
    *out = (uint16_t)(sum >> 3);
    return 1;
}

static volatile uint8_t held_keys, pressed_keys;
static int adc_ready;

static void board_tick(void)
{
    static uint8_t candidate, count;
    uint8_t keys = (uint8_t)(~(GPIO_IDR(GPIOA_BASE) >> 4) & 15u);
    if (keys != candidate) {
        candidate = keys;
        count = 0;
    } else if (count < DEBOUNCE_MS && ++count == DEBOUNCE_MS) {
        uint8_t edges = keys & ~held_keys;
        if (edges && (keys & (KEY_LEFT | KEY_RIGHT)) == (KEY_LEFT | KEY_RIGHT))
            edges |= KEY_HOME;
        pressed_keys |= edges;
        held_keys = keys;
    }
    buzzer_tick();
}

void board_init(void)
{
    clock_init();
    timebase_init();
    gpio_init();
    buzzer_init();
    timebase_set_tick_hook(board_tick);
    adc_ready = adc_init();
    i2c_init();
    delay_ms(100);
}

uint8_t board_buttons(uint8_t *held)
{
    uint32_t irq = irq_save();
    uint8_t pressed = pressed_keys;
    *held = held_keys;
    pressed_keys = 0;
    irq_restore(irq);
    return pressed;
}

int board_light(uint16_t *sample)
{
    if (!adc_ready) return 0;
    RCC_APBENR2 |= 1u << 20;
    ADC_CR = 1;
    ldr_power(1);
    delay_ms(2);
    int ok = adc_read_avg(sample);
    ldr_power(0);
    ADC_CR |= 2u;
    uint32_t start = millis();
    while (ADC_CR & 1u) {
        if (millis()-start > 5) { adc_ready = 0; break; }
    }
    RCC_APBENR2 &= ~(1u << 20);
    return ok && adc_ready;
}

void board_leds(int red, int white)
{
    led_red(red);
    led_white(white);
}
