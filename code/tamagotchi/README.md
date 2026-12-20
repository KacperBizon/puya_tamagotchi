# PY32F002B Butterfly Tamagotchi

Bare-metal firmware for the custom PY32F002BF15U6 board with a 128×128 SH1107 OLED: three arcade games and a picture gallery. Press any switch at the title screen. The animated butterfly marks the selected item.

**SW1 = Up · SW2 = Right · SW3 = Down · SW4 = Left.** Press Left and Right together to return to the launcher from anywhere.

| Screen | Controls |
| --- | --- |
| Launcher | Up/Down select an item. Right opens it. Left returns to the title. |
| Snake | Steer with all four switches. Eat fruit to grow. Hitting a wall or your body ends the round. |
| Tetris | Left/Right move, Up rotates, Down soft-drops. Hold a direction to repeat movement. Clear rows to score and speed up. |
| Shadow Catch | Press Right to sample uncovered and covered light levels. After the cue, cover the sensor to score. In low contrast, use Up. |
| Gallery | The picture stays on and GIFs loop until you press a switch. Up turns the screen off, and any switch then brings the same picture back. Left/Right change the picture. Down returns to the launcher, as do Left and Right when there is only one picture. |
| Settings | Up/Down select an item, Right opens or switches it, Left goes back. Title Picture browses the gallery with Up/Down, and Right puts the picture on the title screen. Sound turns the buzzer on or off everywhere. |

The buzzer and white LED give action feedback, and the red LED signals a loss. The LEDs stay active when the sound is off.

**Device sleep.** After 15 seconds without input, the screen dims. After 60 seconds, it turns off and the firmware requests Stop mode. Snake and Tetris rounds, the Shadow Catch countdown and an open Gallery picture keep the device awake. Shadow Catch prompts that wait for you do not. The first button press wakes the screen without triggering an action.

**Saves.** After power loss, the settings, best scores and unfinished rounds return to the last successful save. Select a game with a saved round and press Right to resume or Down to start over.

Each save erases a flash slot, so saves are batched. The firmware saves when you start, finish, or leave a round, every two minutes during a round, and when you change a setting. If a slot fails to write, the next attempt uses another slot and retries after 10 seconds.

**Build and flash** with GNU Make, `arm-none-eabi-gcc`, pyOCD, and an ST-Link probe.

    make
    make flash

The linker reserves the final 1 KiB of flash for four rotating save slots. Use sector erase when updating firmware. A chip erase clears all saves. The games keep their state directly in the `Save` struct. If you change it, bump the version byte in `SAVE_MAGIC` in `save.h` so older saves are ignored: nothing else checks a loaded round. The build fails if the size changed and you did not update it there. The renderer streams one 128-byte page at a time. Board drivers live in `drivers/` and game logic in `games/`.

`SIZEFLAGS` in the Makefile turns on link-time optimization and switches off a few compiler passes that make this firmware larger. Clear it with `make SIZEFLAGS=` when debugging.

## Your own pictures and GIFs

Put PNG, JPG, BMP or GIF files in `assets/gallery/`, then run:

    make gallery
    make
    make flash

They are shown in file name order, and the first one is the default title picture. `make gallery` needs Python 3 and Pillow. It scales each picture to 128×128, converts it to black and white, and prints how much flash it takes. The title screen shows pictures at half size, where fine detail is lost. `make check` expects the three pictures that come with the firmware.

Pictures share the 23 KiB of flash with the firmware. A detailed full-screen frame can take about 2 KiB, while simple drawings take far less. If the linker reports that `FLASH` overflowed, use fewer pictures or pass options:

    make gallery GALLERY_FLAGS="--max-frames 4 --size 64"

- `--max-frames N` keeps at most N evenly spaced frames of each GIF (default 8). Playback time stays the same.
- `--size N` limits the longest side to N pixels.
- `--threshold N` (1–255) gives clean black and white instead of dithering. It suits drawings and logos, and packs smaller.
- `--invert` swaps black and white.
- `--preview out.png` writes the converted frames to an image, so you can check them before flashing.

The display refreshes at up to about 20 frames per second. It stays at full brightness while a picture is open, which drains the battery faster and can burn a still picture into the OLED over time.

## Verify and preview

Run `make check` to build the firmware and exercise the launcher, gallery, settings, all three games, saves, display bounds and peripheral error handling. The host checks need a native C compiler, Python 3 and Pillow. They capture the pages the firmware sends to the SH1107 over a simulated I²C bus. If Pillow belongs to another Python, name it with `make check PYTHON=python`.

Run `make preview` to create `preview.png` from the captured 128×128 screens. After editing the alpha mask in `assets/butterfly.png`, run `make sprites gallery` to repack the launcher sprite and the gallery GIF, then run `make check`. The checks compare the wings against the PNG.
