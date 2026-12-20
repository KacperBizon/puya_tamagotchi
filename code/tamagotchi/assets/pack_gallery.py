"""Convert pictures and GIFs to the compressed 128x128 frames shown by the Gallery app.

Every frame is split into the 16 display pages. Identical pages are stored once and
each page is run-length packed: a control byte n < 128 is followed by n + 1 literal
bytes, and n >= 128 repeats the next byte n - 126 times.
"""
import argparse
from pathlib import Path

from PIL import Image, ImageOps, ImageSequence

SIZE, PAGES = 128, 16
MIN_FRAME_MS = 50   # sending one frame over 400 kHz I2C takes about this long
SUFFIXES = {".png", ".jpg", ".jpeg", ".bmp", ".gif"}
# An ordered pattern stays still between frames, unlike error diffusion, so it packs better.
BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def to_mono(image, size=SIZE, threshold=None, invert=False):
    image = ImageOps.exif_transpose(image).convert("RGBA")
    canvas = Image.new("RGBA", image.size, "black")
    gray = Image.alpha_composite(canvas, image).convert("L")
    if invert:
        gray = ImageOps.invert(gray)
    scale = size / max(gray.size)
    fitted = tuple(max(1, round(side * scale)) for side in gray.size)
    gray = gray.resize(fitted, Image.Resampling.NEAREST if scale >= 1 else Image.Resampling.LANCZOS)
    screen = Image.new("L", (SIZE, SIZE))
    screen.paste(gray, ((SIZE - fitted[0]) // 2, (SIZE - fitted[1]) // 2))
    source, mono = screen.load(), Image.new("1", (SIZE, SIZE))
    target = mono.load()
    for y in range(SIZE):
        for x in range(SIZE):
            limit = threshold if threshold is not None else BAYER[y & 3][x & 3] * 16 + 8
            target[x, y] = 255 if source[x, y] >= limit else 0
    return mono


def load_frames(path, max_frames=8, **options):
    """Return [(1-bit image, milliseconds)], keeping the total time when frames are dropped."""
    with Image.open(path) as source:
        raw = [(frame.copy(), int(frame.info.get("duration", 0)) or 100)
               for frame in ImageSequence.Iterator(source)]
    count = min(len(raw), max_frames)
    starts = [i * len(raw) // count for i in range(count)] + [len(raw)]
    frames = []
    for start, end in zip(starts, starts[1:]):
        image = to_mono(raw[start][0], **options)
        duration = sum(ms for _, ms in raw[start:end])
        if frames and frames[-1][0].tobytes() == image.tobytes():
            duration += frames.pop()[1]
        frames.append((image, duration))
    return [(image, min(65535, max(MIN_FRAME_MS, ms))) for image, ms in frames]


def page_bytes(image, page):
    pixels = image.load()
    return bytes(sum(bool(pixels[x, page * 8 + bit]) << bit for bit in range(8)) for x in range(SIZE))


def pack(data):
    out, literal, i = bytearray(), bytearray(), 0

    def flush():
        if literal:
            out.append(len(literal) - 1)
            out.extend(literal)
            literal.clear()

    while i < len(data):
        run = 1
        while i + run < len(data) and data[i + run] == data[i]:
            run += 1
        if run >= 3:
            flush()
            out.extend((run + 126, data[i]))
            i += run
        else:
            literal.append(data[i])
            i += 1
    flush()
    return bytes(out)


def rows(values, per_line=12):
    return ["    " + " ".join(f"{v}," for v in values[i:i + per_line])
            for i in range(0, len(values), per_line)]


def positive(text):
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError("must be at least 1")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--max-frames", type=positive, default=8, help="most frames kept per GIF (default 8)")
    parser.add_argument("--size", type=positive, default=SIZE, help="longest side in pixels (default 128)")
    parser.add_argument("--threshold", type=int, help="plain black/white cut at 1-255 instead of dithering")
    parser.add_argument("--invert", action="store_true", help="swap black and white")
    parser.add_argument("--preview", type=Path, help="also write a PNG with every frame")
    args = parser.parse_args()
    if args.size > SIZE:
        parser.error("--size cannot exceed 128")
    if args.threshold is not None and not 1 <= args.threshold <= 255:
        parser.error("--threshold must be 1-255")
    paths = sorted(p for p in args.folder.iterdir() if p.suffix.lower() in SUFFIXES)
    if not paths:
        parser.error(f"no PNG, JPG, BMP or GIF files in {args.folder}")

    packed, known, offsets, page_lists, records, images, sheet = bytearray(), {}, [], {}, [], [], []
    for path in paths:
        before = len(packed) + 2 * len(offsets) + 4 * len(records)
        try:
            frames = load_frames(path, args.max_frames, size=args.size,
                                 threshold=args.threshold, invert=args.invert)
        except OSError as error:
            parser.error(f"cannot read {path.name}: {error}")
        images.append((len(records), len(frames)))
        for image, duration in frames:
            sheet.append(image)
            pages = []
            for page in range(PAGES):
                data = page_bytes(image, page)
                if data not in known:
                    known[data] = len(packed)
                    packed += pack(data)
                pages.append(known[data])
            if tuple(pages) not in page_lists:
                page_lists[tuple(pages)] = len(offsets)
                offsets += pages
            records.append((duration, page_lists[tuple(pages)]))
        size = len(packed) + 2 * len(offsets) + 4 * len(records) - before + 2
        print(f"{path.name}: {len(frames)} frame(s), {size} bytes")
    if max(offsets) > 65535 or len(records) > 255:
        parser.error("the pictures are far too large for the flash; use fewer or smaller ones")
    print(f"Total: {len(packed) + 2 * len(offsets) + 4 * len(records) + 2 * len(images)} bytes of flash")

    output = ["/* Generated from assets/gallery/ by pack_gallery.py. */",
              "static const uint8_t gallery_data[] = {", *rows([f"0x{b:02x}" for b in packed]), "};",
              "/* Offset of each page in gallery_data, 16 per different frame. */",
              "static const uint16_t gallery_pages[] = {", *rows(offsets, 16), "};",
              "static const GalleryFrame gallery_frames[] = {",
              *rows([f"{{{ms}, {pages}}}" for ms, pages in records], 6), "};",
              "static const GalleryImage gallery_images[] = {",
              *(f"    {{ {first}, {count} }},  /* {i} */" for i, (first, count) in enumerate(images)), "};"]
    args.output.write_text("\n".join(output) + "\n", newline="\n")
    if args.preview:
        preview = Image.new("L", (132 * len(sheet) + 4, 136), 72)
        for i, image in enumerate(sheet):
            preview.paste(image, (4 + 132 * i, 4))
        preview.save(args.preview)


if __name__ == "__main__":
    main()
