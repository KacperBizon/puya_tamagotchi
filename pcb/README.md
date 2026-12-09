# Puya PY32F002BF15U6 PCB

## MCU pinout

| MCU pin | Signal | Hardware |
| --- | --- | --- |
| PA0 | LED output | Red LED D2 |
| PA1 | LED output | White LED D3 |
| PA2 | SWCLK | SWD header J1 |
| PA3 | LDR_DRIVE | Power for the GL5528 photoresistor circuit |
| PA4 | BUTTON_1 | SW1, active low with internal pull-up |
| PA5 | BUTTON_2 | SW2, active low with internal pull-up |
| PA6 | BUTTON_3 | SW3, active low with internal pull-up |
| PA7 | BUTTON_4 | SW4, active low with internal pull-up |
| PB0 | TIM1_CH2 | PWM for passive buzzer BZ1 |
| PB1 | ADC_IN0 | GL5528 analog output (LDR_OUT) |
| PB3 | I2C1 SCL | Clock for the 128×128 SH1107 OLED (`0x3C`) |
| PB4 | I2C1 SDA | Data for the SH1107 OLED |
| PB6 | SWDIO | SWD header J1 |
| PB7 | Spare GPIO | Expansion header J2, pin 3 |
| PC1 | Spare GPIO | Expansion header J2, pin 2 |

## Power and connectors

USB-C supplies board power and the TP4056 single-cell charger (U3). Red LED D1 indicates charging. U4 (DW01A) provides battery protection.

| Connector | Pinout |
| --- | --- |
| J1 · SWD | 1 GND, 2 SWDIO, 3 SWCLK, 4 VCC |
| J2 · Expansion | 1 GND, 2 PC1, 3 PB7, 4 VCC |
| J3 · Battery | 1 +BATT, 2 −BATT |
| J4 · USB-C | Power only (VBUS and GND) |

## Test points

| TP1 | TP2 | TP3 | TP4 | TP5 | TP6 | TP7 |
| --- | --- | --- | --- | --- | --- | --- |
| GND | VCC | VBUS | +BATT | I2C.SCL | I2C.SDA | LDR_OUT |
