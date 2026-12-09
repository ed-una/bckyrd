#!/usr/bin/env python3
"""The README's picture: eight screens from the design gallery, 4 x 2.

    py make_screens_image.py SHOTS_DIR [OUT.png]

SHOTS_DIR is a folder of the gallery's "NN-name.png" screenshots (run
gallery.txt in the simulator's gallery build, or on the watch). OUT defaults
to Design/screens.png. Each screen is shown at its real size (240 x 240)
inside the watch's round outline, with a short caption below.
"""
import glob
import os
import sys

from PIL import Image, ImageDraw, ImageFont

# (gallery page name without its number, caption), in race order.
SCREENS = [
    ("home", "Home"),
    ("run", "RUN"),
    ("rest", "REST"),
    ("lap-done", "LAP DONE"),
    ("warning-5-min-run", "5 MIN"),
    ("go", "GO"),
    ("out-keep-going", "OUT"),
    ("summary-finished", "Summary"),
]
COLS = 4
CELL = 240
PAD = 24
LABEL_H = 40
BG = (24, 24, 24)
RIM = (90, 90, 90)
FG = (235, 235, 235)


def font(size):
    for name in ("segoeui.ttf", "arial.ttf", "DejaVuSans.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def find(shots_dir, name):
    match = [p for p in glob.glob(os.path.join(shots_dir, "[0-9][0-9]-*.png"))
             if os.path.basename(p)[3:-4] == name]
    if not match:
        raise SystemExit(f"no screenshot named NN-{name}.png in {shots_dir}")
    return match[0]


def main():
    shots_dir = sys.argv[1]
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, "..", "screens.png")
    rows = (len(SCREENS) + COLS - 1) // COLS
    w = COLS * (CELL + PAD) + PAD
    h = rows * (CELL + LABEL_H + PAD) + PAD
    img = Image.new("RGB", (w, h), BG)
    d = ImageDraw.Draw(img)
    mask = Image.new("L", (CELL, CELL), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, CELL - 1, CELL - 1), fill=255)
    f = font(20)
    for i, (name, caption) in enumerate(SCREENS):
        x = PAD + (i % COLS) * (CELL + PAD)
        y = PAD + (i // COLS) * (CELL + LABEL_H + PAD)
        shot = Image.open(find(shots_dir, name)).convert("RGB").resize((CELL, CELL), Image.NEAREST)
        d.ellipse((x - 3, y - 3, x + CELL + 2, y + CELL + 2), fill=RIM)
        img.paste(shot, (x, y), mask)
        tw = d.textlength(caption, font=f)
        d.text((x + (CELL - tw) / 2, y + CELL + 10), caption, fill=FG, font=f)
    img.save(out)
    print(f"{len(SCREENS)} screens -> {os.path.normpath(out)}")


if __name__ == "__main__":
    main()
