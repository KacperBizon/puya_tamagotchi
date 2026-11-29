"""Pack the PNG's ink into SH1107 columns, with three wing spans at each size."""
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


with Image.open(sys.argv[1]) as source:
    ink = source.convert("RGBA").getchannel("A")

output = ["/* Generated from butterfly.png by pack_butterfly.py. */"]
for name, height, widths in (("large", 43, (57, 43, 25)), ("small", 21, (29, 21, 13))):
    for width in widths:
        image = ink.resize((width, height), Image.Resampling.NEAREST)
        data = pack(image)
        output.append(f"static const uint8_t {name}_{width}[] = {{")
        for i in range(0, len(data), 12):
            output.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 12]) + ",")
        output.append("};")
    output.append(f"static const WingFrame {name}[] = {{")
    for width in widths:
        output.append(f"    {{ {width}, {name}_{width} }},")
    output.append("};")

Path(sys.argv[2]).write_text("\n".join(output) + "\n")
