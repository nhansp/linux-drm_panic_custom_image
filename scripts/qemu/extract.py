#!/usr/bin/env python3
"""Turn the screens /init exported to the emulation disk into PNG files.

usage: extract.py <emul.img> <out-dir>

The disk holds records of a 64-byte name, a little-endian u64 size and a PPM
image, ended by an empty name. Writes one PNG per record and contact-sheet.png.
"""
import io
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

disk, outdir = sys.argv[1], sys.argv[2]
os.makedirs(outdir, exist_ok=True)

names = []
with open(disk, "rb") as f:
    while True:
        name = f.read(64).rstrip(b"\0").decode()
        if not name:
            break
        size, = struct.unpack("<Q", f.read(8))
        png = os.path.join(outdir, name.removesuffix(".ppm") + ".png")
        Image.open(io.BytesIO(f.read(size))).save(png)
        names.append(png)

if not names:
    sys.exit("no screens on the disk: was the kernel built with CONFIG_DRM_PANIC_IMAGE_KUNIT_TEST?")

names.sort()
cols, tw, th = 4, 480, 270
rows = (len(names) + cols - 1) // cols
sheet = Image.new("RGB", (cols * (tw + 10), rows * (th + 30)), (40, 40, 40))
draw = ImageDraw.Draw(sheet)
try:
    font = ImageFont.truetype("DejaVuSansMono-Bold.ttf", 14)
except OSError:
    font = ImageFont.load_default()
for i, png in enumerate(names):
    x, y = (i % cols) * (tw + 10) + 5, (i // cols) * (th + 30) + 5
    img = Image.open(png)
    img.thumbnail((tw, th))
    sheet.paste(img, (x, y + 20))
    draw.text((x, y), os.path.basename(png).removesuffix(".png"), font=font, fill=(255, 255, 255))
sheet.save(os.path.join(outdir, "contact-sheet.png"))
print(f"{len(names)} screens and contact-sheet.png in {outdir}")
