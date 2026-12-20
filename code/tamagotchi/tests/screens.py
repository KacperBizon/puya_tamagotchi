"""Drive the firmware through the launcher and inspect the pages sent to the OLED."""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import sys

from PIL import Image, ImageChops

sys.path.insert(0, "assets")
from pack_gallery import load_frames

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


def halved(image):
    """The 64x64 picture shown on the title screen: lit where at least two of four pixels are."""
    result = Image.new("1", (64, 64))
    for y in range(64):
        for x in range(64):
            lit = sum(bool(image.getpixel((2 * x + i, 2 * y + j))) for i in (0, 1) for j in (0, 1))
            result.putpixel((x, y), 255 if lit >= 2 else 0)
    return result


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
    captures = {}
    butterfly, heart, troll = (load_frames(f"assets/gallery/{name}")
                               for name in ("butterfly.gif", "heart.gif", "trollface.png"))
    title_area = (32, 24, 96, 88)
    # Stop mode deadline (None after a WFI sleep), contrast and songs started, after the last step.
    slept = contrast = songs = None

    def step(delay=0, keys=0, held=None, light=3000, fail=NO_FAULT, wake=0):
        # wake=1 ends Stop mode on a switch edge before the press is debounced;
        # wake=-1 makes the next attempt to start Stop mode fail.
        nonlocal now, slept, contrast, songs
        now = (now + delay) & 0xffffffff
        down = keys & 15 if held is None else held
        board.stdin.write(f"{now} {keys} {down} {light} {fail} {wake}\n".encode())
        board.stdin.flush()
        data = board.stdout.read(WIDTH * HEIGHT // 8 + 12)
        assert len(data) == 2060, "Missing OLED frame"
        stop_ms, contrast, songs = struct.unpack("=III", data[2048:])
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

    def play(screen, frames, show, elapsed):
        """Check that `screen` starts `frames` and that each one lasts as long as it should."""
        for i, (image, ms) in enumerate(frames):
            assert show(screen) == image.tobytes(), f"Frame {i}"
            if len(frames) == 1:
                return screen
            assert show(step(ms - elapsed - 1)) == image.tobytes(), "The frame changed early"
            screen = step(1)
            elapsed = 0
        assert show(screen) == frames[0][0].tobytes(), "The animation did not loop"
        return screen

    def small(frames):
        return [(halved(image), ms) for image, ms in frames]

    full = Image.Image.tobytes
    cropped = lambda screen: screen.crop(title_area).tobytes()

    title = step()
    expect_text(title, None, 9, "TAMAGOTCHI", 2)
    expect_text(title, None, 108, "PRESS ANY SWITCH")
    # At half size the gallery's butterfly is the original sprite, pixel for pixel.
    assert wing_width(title, 64, 37, (57, 43, 25), 43) == 57
    captures["title"] = play(title, small(butterfly), cropped, 0)
    # This title-screen seed places Snake's first fruit one cell east of its head.
    menu = step(1426 - now, RIGHT)
    assert step(24, held=RIGHT).tobytes() == menu.tobytes()
    step(24)
    expect_text(menu, None, 4, "SELECT APP", 2)
    for i, name in enumerate(("SNAKE", "TETRIS", "SHADOW CATCH")):
        expect_text(menu, 53, 34 + i * 29, name)
    seen = {wing_width(step(180), 18, 26, (29, 21, 13), 21) for _ in range(4)}
    assert seen == {29, 21, 13}
    # The launcher wraps in both directions. The gallery and settings sit at the end.
    expect_text(press(UP), 53, 92, "SETTINGS")
    captures["menu end"] = press(UP)
    expect_text(captures["menu end"], 53, 92, "GALLERY")
    wing_width(captures["menu end"], 18, 84, (29, 21, 13), 21)

    # Gallery: every picture in file name order, playing on time. press() ends with a 24 ms step.
    captures["butterfly"] = play(press(RIGHT), butterfly, full, 24)
    captures["heart"] = play(press(RIGHT), heart, full, 24)
    captures["troll"] = play(press(RIGHT), troll, full, 24)
    assert full(press(RIGHT)) == full(butterfly[0][0])
    assert full(press(LEFT)) == full(troll[0][0])
    # An open picture stays on at full brightness until a switch is pressed.
    for _ in range(10):
        assert full(step(60000)) == full(troll[0][0]) and contrast == FULL and slept is None
    # UP turns the display off, also while it is still held. Any switch brings the picture back.
    for key in (UP, RIGHT, DOWN, LEFT):
        step(24, UP)
        assert step(24, held=UP).getbbox() is None and slept is None, "UP left the display on"
        assert step(3000, held=UP).getbbox() is None and slept is None
        assert step(24).getbbox() is None and slept is not None, "Stop mode did not start"
        assert step(600000).getbbox() is None, "The timer lit the display"
        assert full(wake(key)) == full(troll[0][0]) and contrast == FULL
        assert full(step(24)) == full(troll[0][0]), "The waking press left the picture"
    step(24, UP)
    step(24)
    assert full(step(1000, wake=1)) == full(troll[0][0])   # woken before the press is debounced
    assert full(press(UP)) == full(troll[0][0])
    step(WAKE_SETTLE_MS)
    expect_text(press(DOWN), 53, 92, "GALLERY")

    # Settings: leaving the picker keeps the title picture, RIGHT replaces it.
    expect_text(press(DOWN), 53, 92, "SETTINGS")
    expect_text(press(RIGHT), None, 4, "SETTINGS", 2)
    picker = press(RIGHT)
    expect_text(picker, None, 6, "TITLE PICTURE")
    expect_text(picker, 89, 94, "IN USE")
    play(picker, small(butterfly), cropped, 24)
    assert cropped(press(UP)) == full(small(troll)[0][0])
    expect_text(press(LEFT), None, 4, "SETTINGS", 2)
    expect_text(press(LEFT), 53, 92, "SETTINGS")
    assert cropped(press(LEFT)) == full(small(butterfly)[0][0])
    press(LEFT)
    press(RIGHT)
    press(RIGHT)
    press(DOWN)
    picker = press(DOWN)
    assert cropped(picker) == full(small(troll)[0][0])
    expect_text(picker, 34, 94, "3")
    captures["picker"] = press(RIGHT)
    expect_text(captures["picker"], 89, 94, "IN USE")
    # Sound off: no switch makes a sound any more, in settings or elsewhere, until it is on again.
    expect_text(press(LEFT), 92, 70, "ON")
    before = songs
    press(DOWN)
    assert songs == before + 1
    captures["settings"] = press(RIGHT)
    expect_text(captures["settings"], 92, 70, "OFF")
    for key in (UP, LEFT, UP, RIGHT, RIGHT, DOWN, DOWN, RIGHT, DOWN):   # through the gallery and back
        press(key)
    assert songs == before + 1, "A muted device made a sound"
    expect_text(press(RIGHT), 92, 70, "ON")
    assert songs == before + 2
    press(LEFT)
    captures["title troll"] = press(LEFT)
    assert cropped(captures["title troll"]) == full(small(troll)[0][0])
    expect_text(captures["title troll"], None, 108, "PRESS ANY SWITCH")
    # The same seed as before, for the fruit.
    step((1426 - now) & 0xffffffff, RIGHT)
    step(24)
    captures["menu"] = press(DOWN)
    wing_width(captures["menu"], 18, 26, (29, 21, 13), 21)

    snake = press(RIGHT)
    expect_text(snake, 7, 4, "SNAKE")
    expect_text(step(280), 106, 4, "1")
    # Leave the round and resume it, then start over instead.
    expect_text(press(LEFT | RIGHT | HOME), None, 4, "SELECT APP", 2)
    captures["resume"] = press(RIGHT)
    expect_text(captures["resume"], None, 40, "RIGHT RESUME")
    expect_text(press(RIGHT), 106, 4, "1")
    press(LEFT | RIGHT | HOME)
    press(RIGHT)
    expect_text(press(DOWN), 106, 4, "0")
    step(280, UP)
    for _ in range(8):
        result = step(280)
    expect_text(result, None, 15, "GAME OVER", 2)
    expect_text(result, 25, 65, "BEST")
    expect_text(press(UP), 7, 4, "SNAKE")
    captures.update({"snake": snake, "snake over": result})
    press(LEFT | RIGHT | HOME)
    press(DOWN)
    tetris = press(RIGHT)
    expect_text(tetris, 69, 5, "TETRIS")
    well = (8, 12, 58, 112)
    moved = press(LEFT)
    assert ImageChops.difference(tetris.crop(well), moved.crop(well)).getbbox()
    press(LEFT | RIGHT | HOME)
    press(RIGHT)
    assert press(RIGHT).crop(well).tobytes() == moved.crop(well).tobytes(), "Tetris resumed another board"
    press(RIGHT)
    press(UP)
    expect_text(press(DOWN), 69, 88, "1")
    for i in range(400):
        result = step(360, held=DOWN)
        if i == 60:
            captures["tetris"] = result
        if not result.getpixel((6, 10)):  # The well border disappears on top-out.
            break
    expect_text(result, None, 15, "GAME OVER", 2)
    expect_text(press(UP), 69, 5, "TETRIS")
    expect_text(press(LEFT | RIGHT | HOME), None, 4, "SELECT APP", 2)
    captures["tetris over"] = result
    press(LEFT)

    # A failed page write must be retried and redraw the complete screen.
    press(RIGHT)
    partial = step(24, LEFT, fail=7)
    expect_text(partial, None, 9, "TAMAGOTCHI", 2)
    expect_text(partial, None, 117, "UP/DOWN  RIGHT OPEN")
    assert step(999).tobytes() == partial.tobytes()
    recovered = step(1)
    expect_text(recovered, None, 9, "TAMAGOTCHI", 2)
    expect_text(recovered, None, 108, "PRESS ANY SWITCH")
    # A Shadow Catch prompt waits for the player, so it must not hold the display on.
    press(RIGHT)
    press(DOWN)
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
    captures["shadow"] = step()
    expect_text(captures["shadow"], None, 47, "WAIT")
    press(LEFT | RIGHT | HOME)
    assert step(60000).getbbox() is None, "The launcher kept the display on"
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
        sheet = Image.new("L", (4 * 132 + 4, (len(screens) + 3) // 4 * 132 + 4), 72)
        for i, screen in enumerate(screens.values()):
            sheet.paste(screen, (4 + 132 * (i % 4), 4 + 132 * (i // 4)))
        sheet.resize((sheet.width * 2, sheet.height * 2), Image.Resampling.NEAREST).save(args.preview)
    print("Passed launcher, gallery, settings, game controls, resume, sleep and wake and OLED recovery checks.")
