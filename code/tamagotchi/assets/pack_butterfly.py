"""Make the launcher's butterfly sprite and the gallery's butterfly GIF from the PNG's ink."""
import sys
from pathlib import Path

from PIL import Image


def pack(image):
    pixels = image.load()
    return [
        sum((pixels[x, y + bit] >= 128) << bit
            for bit in range(min(8, image.height - y)))
        for y in range(0, image.height, 8)
        for x in range(image.width)
    ]


def big_frame(ink, width, bob):
    """Twice the size it has on the title screen, which shows gallery pictures at half size."""
    wing = ink.resize((width, 43), Image.Resampling.NEAREST).point(lambda a: 255 if a >= 128 else 0)
    frame = Image.new("L", (64, 64))
    frame.paste(wing, (32 - width // 2, 13 + bob))
    return frame.resize((128, 128), Image.Resampling.NEAREST)


source_png, header, gif = sys.argv[1:]
with Image.open(source_png) as source:
    ink = source.convert("RGBA").getchannel("A")

HEIGHT, WIDTHS = 21, (29, 21, 13)
pixels, starts = [], []
for width in WIDTHS:
    starts.append(len(pixels))
    pixels += pack(ink.resize((width, HEIGHT), Image.Resampling.NEAREST))
output = ["/* Generated from butterfly.png by pack_butterfly.py. */",
          f"enum {{ WING_HEIGHT = {HEIGHT} }};",
          f"static const uint8_t wing_width[] = {{{', '.join(map(str, WIDTHS))}}};",
          f"static const uint8_t wing_start[] = {{{', '.join(map(str, starts))}}};",
          "static const uint8_t wing_pixels[] = {"]
for i in range(0, len(pixels), 12):
    output.append("    " + ", ".join(f"0x{b:02x}" for b in pixels[i:i + 12]) + ",")
output.append("};")
Path(header).write_text("\n".join(output) + "\n", newline="\n")

frames = [big_frame(ink, width, bob) for width, bob in ((57, 0), (43, 1), (25, 0), (43, 1))]
frames[0].save(gif, save_all=True, append_images=frames[1:], duration=180, loop=0)
