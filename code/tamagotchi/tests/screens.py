"""Drive the firmware through the launcher and inspect the pages sent to the OLED."""
import argparse
from pathlib import Path
import re
import struct
import subprocess

from PIL import Image, ImageChops

UP, RIGHT, DOWN, LEFT, HOME = 1, 2, 4, 8, 16
WIDTH = HEIGHT = 128
NO_FAULT, BUS_FAULT = 16, 17  # Page numbers 0-15 fail writes of that page only.
FULL, DIM = 0x4F, 0x10  # Panel contrast
WAKE_SETTLE_MS = 50
font_source = Path("gfx.c").read_text().split("font5x7[59 * 5] = {")[1].split("};")[0]
font = bytes(int(x, 16) for x in re.findall(r"0x([\da-fA-F]{2})", font_source))
with Image.open("assets/butterfly.png") as source:
    wing_mask = source.getchannel("A").point(lambda a: 255 if a >= 128 else 0, "1")


def expect_text(screen, x, y, text, scale=1):
    label = Image.new("1", (6 * len(text) - 1, 7))
    for index, ch in enumerate(text):
        start = (ord(ch) - 32) * 5
        for col, byte in enumerate(font[start:start + 5]):
            for row in range(7):
                if byte & (1 << row):
                    label.putpixel((6 * index + col, row), 255)
    w, h = label.width * scale, label.height * scale
    if x is None:
        x = (WIDTH - w) // 2
    assert 0 <= x <= WIDTH - w and 0 <= y <= HEIGHT - h, text
    expected = label.resize((w, h), Image.Resampling.NEAREST)
    assert screen.crop((x, y, x + w, y + h)).tobytes() == expected.tobytes(), text


def wing_width(screen, center, top, widths, height):
    # Include the one-pixel vertical bob and the empty margin around folded wings.
    w = widths[0]
    left = center - w // 2
    crop = screen.crop((left, top, left + w, top + height + 1))
    for width in widths:
        expected = Image.new("1", crop.size)
        wing = wing_mask.resize((width, height), Image.Resampling.NEAREST)
        expected.paste(wing, ((w - width) // 2, int(width == widths[1])))
        if expected.tobytes() == crop.tobytes():
            return width
    raise AssertionError("Rendered butterfly differs from the source PNG")


def verify(board):
    now = 0xfffffe00  # Title animation crosses the 32-bit millisecond rollover.
    captures = []
    slept = contrast = None  # Stop mode deadline (None after a WFI sleep) and contrast after the last step

    def step(delay=0, keys=0, held=None, light=3000, fail=NO_FAULT, wake=0):
        # wake=1 ends Stop mode on a switch edge before the press is debounced;
        # wake=-1 makes the next attempt to start Stop mode fail.
        nonlocal now, slept, contrast
        now = (now + delay) & 0xffffffff
        down = keys & 15 if held is None else held
        board.stdin.write(f"{now} {keys} {down} {light} {fail} {wake}\n".encode())
        board.stdin.flush()
        data = board.stdout.read(WIDTH * HEIGHT // 8 + 8)
        assert len(data) == 2056, "Missing OLED frame"
        stop_ms, contrast = struct.unpack("=II", data[2048:])
        slept = None if stop_ms == 0xffffffff else stop_ms
        columns = b"".join(data[x:2048:WIDTH] for x in range(WIDTH))
        return Image.frombytes("1", (HEIGHT, WIDTH), columns, "raw", "1;R").transpose(
            Image.Transpose.TRANSPOSE)

    def press(key, **kw):
        screen = step(24, key, **kw)
        step(24, **kw)
        return screen

    def wake(key, **kw):
        # The switch that ends Stop mode only turns the display on.
        screen = press(key, **kw)
        step(WAKE_SETTLE_MS, **kw)
        return screen

    def animation(screen, center, top, widths, height):
        seen = set()
        for phase in range(4):
            if phase:
                screen = step(180)
            width = wing_width(screen, center, top, widths, height)
            seen.add(width)
            if width == widths[0]:
                open_wings = screen
        assert seen == set(widths)
        return open_wings

    title = step()
    expect_text(title, None, 9, "TAMAGOTCHI", 2)
    captures.append(title)
    animation(title, 64, 37, (57, 43, 25), 43)
    # This title-screen seed places Snake's first fruit one cell east of its head.
    menu = step(1426 - now, RIGHT)
    assert step(24, held=RIGHT).tobytes() == menu.tobytes()
    step(24)
    expect_text(menu, None, 4, "SELECT APP", 2)
    for i, name in enumerate(("TAMAGOTCHI", "SNAKE", "TETRIS")):
        expect_text(menu, 53, 34 + i * 29, name)
    animation(menu, 18, 26, (29, 21, 13), 21)
    # Verify both wrap directions before launching the pet.
    wing_width(press(UP), 18, 84, (29, 21, 13), 21)
    menu = press(DOWN)
    wing_width(menu, 18, 26, (29, 21, 13), 21)
    captures.append(menu)
    egg = press(RIGHT)
    expect_text(egg, 3, 3, "EGG")
    captures.append(egg)
    larva = press(UP)
    expect_text(larva, 3, 3, "CATERPILLAR")
    expect_text(press(UP), None, 61, "MUNCH MUNCH")
    expect_text(press(RIGHT), None, 61, "HAPPY DANCE")
    expect_text(press(DOWN), None, 61, "GOOD NIGHT")
    expect_text(press(DOWN), None, 61, "WIDE AWAKE")
    captures.append(larva)
    press(RIGHT)
    press(LEFT)
    wing_width(press(DOWN), 18, 55, (29, 21, 13), 21)
    snake = press(RIGHT)
    expect_text(snake, 7, 4, "SNAKE")
    expect_text(step(280), 106, 4, "1")
    step(280, UP)
    for _ in range(8):
        result = step(280)
    expect_text(result, None, 15, "GAME OVER", 2)
    expect_text(press(UP), 7, 4, "SNAKE")
    menu = press(LEFT | RIGHT | HOME)
    expect_text(menu, None, 4, "SELECT APP", 2)
    captures.extend((snake, result))
    press(DOWN)
    tetris = press(RIGHT)
    expect_text(tetris, 69, 5, "TETRIS")
    well = (8, 12, 58, 112)
    moved = press(LEFT)
    assert ImageChops.difference(tetris.crop(well), moved.crop(well)).getbbox()
    press(RIGHT)
    press(UP)
    expect_text(press(DOWN), 69, 88, "1")
    for _ in range(6):
        result = step(30000, held=DOWN)
    for _ in range(400):
        result = step(360, held=DOWN)
        if not result.getpixel((6, 10)):  # The well border disappears on top-out.
            break
    expect_text(result, None, 15, "GAME OVER", 2)
    expect_text(press(UP), 69, 5, "TETRIS")
    expect_text(press(LEFT | RIGHT | HOME), None, 4, "SELECT APP", 2)
    captures.extend((tetris, result))
    press(DOWN)
    press(DOWN)
    for _ in range(6):
        step(7200000)
    wake(UP)
    adult = press(RIGHT)
    expect_text(adult, 3, 3, "BUTTERFLY")
    adult = animation(adult, 64, 16, (57, 43, 25), 43)
    expect_text(step(2000, light=400), 95, 3, "NIGHT")
    captures.insert(4, adult)
    for _ in range(15):
        empty = step(7200000, held=DOWN)
    expect_text(empty, None, 18, "EMPTY NEST", 2)
    expect_text(press(UP), 3, 3, "EGG")
    press(LEFT)
    # A failed page write must be retried and redraw the complete screen.
    partial = step(24, LEFT, fail=7)
    expect_text(partial, None, 9, "TAMAGOTCHI", 2)
    expect_text(partial, None, 117, "UP/DOWN  RIGHT OPEN")
    assert step(999).tobytes() == partial.tobytes()
    recovered = step(1)
    expect_text(recovered, None, 9, "TAMAGOTCHI", 2)
    expect_text(recovered, None, 108, "PRESS ANY SWITCH")
    # A Shadow Catch prompt waits for the player, so it must not hold the display on.
    press(RIGHT)
    press(UP)
    expect_text(press(RIGHT), None, 47, "UNCOVER SENSOR")
    assert step(60000).getbbox() is None, "Shadow Catch kept the display on"
    # The switch that wakes the display is ignored, or RIGHT would sample the sensor.
    expect_text(wake(RIGHT), None, 47, "UNCOVER SENSOR")
    assert step(60000).getbbox() is None
    # Stop mode ends on the switch edge, before the press is debounced. That press is ignored too.
    expect_text(step(1000, wake=1), None, 47, "UNCOVER SENSOR")
    expect_text(press(RIGHT), None, 47, "UNCOVER SENSOR")
    # A panel that fails while dimmed comes back dimmed.
    step(15000, fail=3)
    assert contrast == DIM
    expect_text(step(1000), None, 47, "UNCOVER SENSOR")
    assert contrast == DIM, "Panel recovery restored full contrast"
    # If the panel misses the command to switch off, Stop mode only lasts until the next attempt.
    assert step(45000, fail=BUS_FAULT).getbbox() and slept == 1000
    assert step(slept).getbbox() is None and slept > 1000, "The panel stayed lit"
    # When Stop mode cannot start, the loop sleeps with WFI and tries Stop mode again a second later.
    step(1000, wake=-1)
    assert slept is None
    step(999)
    assert slept is None
    step(1)
    assert slept is not None
    # A switch pressed during WFI sleep also only turns the display on.
    step(1000, wake=-1)
    expect_text(wake(RIGHT), None, 47, "UNCOVER SENSOR")
    # In light mode, RELEASE waits until the covered sensor is uncovered.
    press(RIGHT)
    expect_text(press(RIGHT, light=400), None, 47, "RELEASE")
    assert step(60000, light=400).getbbox() is None
    # The room gets bright while the display is off. The round must still wait for the player.
    for _ in range(3):
        assert step(1000).getbbox() is None, "Shadow Catch started a round with the display off"
    expect_text(wake(UP), None, 47, "RELEASE")
    expect_text(step(), None, 47, "WAIT")
    return captures


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("board")
    parser.add_argument("--preview", type=Path)
    args = parser.parse_args()
    with subprocess.Popen([args.board], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as board:
        try:
            screens = verify(board)
        finally:
            board.stdin.close()
        assert board.wait() == 0
    if args.preview:
        sheet = Image.new("L", (3 * 132 + 4, 3 * 132 + 4), 72)
        for i, screen in enumerate(screens):
            sheet.paste(screen, (4 + 132 * (i % 3), 4 + 132 * (i // 3)))
        sheet.resize((sheet.width * 2, sheet.height * 2), Image.Resampling.NEAREST).save(args.preview)
    print("Passed launcher, game controls, pet lifecycle, sleep and wake, OLED recovery and butterfly frame checks.")
