# PY32F002B Butterfly Tamagotchi

Bare-metal firmware for the custom PY32F002BF15U6 board with a 128×128 SH1107 OLED. Press any switch at the title screen. The animated butterfly marks the selected game.

**SW1 = Up · SW2 = Right · SW3 = Down · SW4 = Left.** Press Left and Right together to return to the launcher from any game.

| Screen | Controls |
| --- | --- |
| Launcher | Up/Down select a game. Right opens it. Left returns to the title. |
| Tamagotchi | Up hatches the egg or feeds the pet. Right plays. Down puts it to sleep or wakes it. Left returns to the launcher. |
| Shadow Catch | Press Right to sample uncovered and covered light levels. After the cue, cover the sensor to score. In low contrast, use Up. |
| Snake | Steer with all four switches. Eat fruit to grow. Hitting a wall or your body ends the round. |
| Tetris | Left/Right move, Up rotates, Down soft-drops. Hold a direction to repeat movement. Clear rows to score and speed up. |

The egg hatches after 30 seconds. The pet’s needs then change every two powered hours, including during arcade games and while the screen is off. Feed and play with the caterpillar to raise a butterfly. Cover the photoresistor while the pet sleeps for faster recovery. The buzzer and white LED give action feedback, and the red LED signals an arcade loss.

**Device sleep.** After 15 seconds without input, the screen dims. After 60 seconds, it turns off and the firmware requests Stop mode. Snake and Tetris rounds and the Shadow Catch countdown keep the device awake. Shadow Catch prompts that wait for you do not. The first button press wakes the screen without triggering an action.

**Saves.** After power loss, the pet, its elapsed time, best scores, and arcade rounds return to the last successful checkpoint. Pet time pauses while power is off. Select an arcade game with a saved round and press Right to resume or Down to start over.

Each save erases a flash slot, so saves are batched. The firmware saves when you start, finish, or leave an arcade round, every two minutes during a round, five seconds after you care for the pet, when the pet changes stage, and otherwise hourly. A power cut can therefore rewind the pet clock by up to an hour. If a slot fails to write, the next attempt uses another slot and retries after 10 seconds.

**Build and flash** with GNU Make, `arm-none-eabi-gcc`, pyOCD, and an ST-Link probe.

    make
    make flash

The linker reserves the final 2 KiB of flash for four rotating save slots. Use sector erase when updating firmware. A chip erase clears all saves. If you change the `Save` struct, bump the version byte in `SAVE_MAGIC` in `save.h` so older saves are ignored. The build fails until you do. The renderer streams one 128-byte page at a time. Board drivers live in `drivers/` and game logic in `games/`.

## Verify and preview

Run `make check` to build the firmware and exercise the launcher, all three games, display bounds and peripheral error handling. The host checks need a native C compiler, Python 3 and Pillow. They capture the pages the firmware sends to the SH1107 over a simulated I²C bus.

Run `make preview` to create `preview.png` from nine captured 128×128 screens. After editing the alpha mask in `assets/butterfly.png`, run `make sprites` to repack the wing animation, then run `make check`. The checks compare both sprite sizes and all three wing spans against the PNG.
