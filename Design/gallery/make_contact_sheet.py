#!/usr/bin/env python3
"""Lay the design gallery's screenshots out on one labelled contact sheet.

    py make_contact_sheet.py SHOTS_DIR OUT.png [--cols 6] [--title TEXT] [--append IMG ...]
    py make_contact_sheet.py SHOTS_DIR --zoom NAME [NAME ...] --zoom-out DIR

Screenshots are the "NN-name.png" files the gallery script takes. Each is
shown at its real size (240 x 240) inside the watch's round outline, with its
number and name below. --zoom writes 3x enlargements (nearest neighbour, so
every panel pixel stays sharp) of the named pages instead. --append adds
other images (the icon options) below the screens, each with its file name.
"""
import argparse
import glob
import os

from PIL import Image, ImageDraw, ImageFont

CELL = 240
PAD = 16
LABEL_H = 34
BG = (40, 40, 40)
FG = (235, 235, 235)


def font(size):
    for name in ("segoeui.ttf", "arial.ttf", "DejaVuSans.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def round_mask():
    m = Image.new("L", (CELL, CELL), 0)
    ImageDraw.Draw(m).ellipse((0, 0, CELL - 1, CELL - 1), fill=255)
    return m


def shots(directory):
    return sorted(glob.glob(os.path.join(directory, "[0-9][0-9]-*.png")))


def sheet(files, out, cols, title, extras=()):
    rows = (len(files) + cols - 1) // cols
    title_h = 56 if title else 0
    w = cols * (CELL + PAD) + PAD
    grid_h = title_h + rows * (CELL + LABEL_H + PAD) + PAD
    appended = [Image.open(p).convert("RGBA") for p in extras]
    h = grid_h + sum(a.height + LABEL_H + PAD for a in appended)
    img = Image.new("RGB", (w, h), BG)
    d = ImageDraw.Draw(img)
    if title:
        d.text((PAD, 14), title, fill=FG, font=font(26))
    mask = round_mask()
    f = font(16)
    for i, path in enumerate(files):
        x = PAD + (i % cols) * (CELL + PAD)
        y = title_h + PAD + (i // cols) * (CELL + LABEL_H + PAD)
        shot = Image.open(path).convert("RGB").resize((CELL, CELL), Image.NEAREST)
        disc = Image.new("RGB", (CELL, CELL), (0, 0, 0))
        disc.paste(shot, (0, 0), mask)
        d.ellipse((x - 3, y - 3, x + CELL + 2, y + CELL + 2), fill=(90, 90, 90))
        img.paste(disc, (x, y), mask)
        name = os.path.splitext(os.path.basename(path))[0]
        d.text((x + 4, y + CELL + 8), name, fill=FG, font=f)
    y = grid_h
    for path, a in zip(extras, appended):
        img.paste(a, (PAD, y), a)
        d.text((PAD + 4, y + a.height + 8), os.path.basename(path), fill=FG, font=f)
        y += a.height + LABEL_H + PAD
    img.save(out)
    print(f"{len(files)} screens -> {out}")


def zoom(files, names, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    for name in names:
        match = [p for p in files if os.path.basename(p)[3:-4] == name]
        if not match:
            raise SystemExit(f"no screenshot named {name}")
        img = Image.open(match[0]).convert("RGB")
        big = img.resize((img.width * 3, img.height * 3), Image.NEAREST)
        out = os.path.join(out_dir, f"zoom-{name}.png")
        big.save(out)
        print(f"zoom -> {out}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("shots")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--cols", type=int, default=6)
    ap.add_argument("--title", default="")
    ap.add_argument("--zoom", nargs="*")
    ap.add_argument("--zoom-out")
    ap.add_argument("--append", nargs="*", default=[])
    args = ap.parse_args()
    files = shots(args.shots)
    if not files:
        raise SystemExit(f"no NN-name.png screenshots in {args.shots}")
    if args.zoom:
        zoom(files, args.zoom, args.zoom_out or args.shots)
    if args.out:
        sheet(files, args.out, args.cols, args.title, args.append)


if __name__ == "__main__":
    main()
