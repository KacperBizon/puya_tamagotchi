# PY32F002B firmware

This folder contains three bare-metal firmware projects for the PY32F002BF15U6 board.

- [blink/](blink/README.md) alternates the red and white LEDs for a first check that the board runs firmware.
- [peripheral_test/](peripheral_test/README.md) tests the buttons, LEDs, buzzer, light sensor, and OLED.
- [tamagotchi/](tamagotchi/README.md) runs the butterfly virtual pet and three arcade games.

From any project folder, run `make` to build with `arm-none-eabi-gcc`. With an ST-Link probe connected, run `make flash` to program the board using pyOCD.
