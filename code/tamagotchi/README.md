# Butterfly Tamagotchi

Handheld firmware for the PY32F002BF15U6 and 128×128 SH1107 OLED. Press any switch at the title screen. The animated butterfly marks the selected game.

**SW1 = Up · SW2 = Right · SW3 = Down · SW4 = Left.** Press Left and Right together to return to the launcher from any game.

| Screen | Controls |
| --- | --- |
| Launcher | Up/Down select a game. Right opens it. Left returns to the title. |
| Tamagotchi | Up hatches the egg or feeds the pet. Right plays. Down puts it to sleep or wakes it. Left returns to the launcher. |
| Snake | Steer with all four switches. Eat fruit to grow. Hitting a wall or your body ends the round. |
| Tetris | Left/Right move, Up rotates, Down soft-drops. Hold a direction to repeat movement. Clear rows to score and speed up. |

The pet’s needs change every 30 seconds, including during arcade games. Feed and play with the caterpillar to raise a butterfly. Cover the photoresistor for faster recovery during sleep. Pet progress lasts until reset or power-off. The buzzer and white LED give action feedback, and the red LED signals an arcade loss.

## Build and flash

Run these commands in this folder with GNU Make, the Arm GNU toolchain, and pyOCD with an ST-Link probe.

```sh
make
make flash
```

The build uses 10,156 of 24,576 bytes of flash and 536 of 3,072 bytes of RAM for static data. The renderer streams 128-byte pages. Board drivers live in `drivers/` and game logic in `games/`. After editing `assets/butterfly.png`, regenerate the animation frames with `make sprites` (Python and Pillow), then rebuild.
