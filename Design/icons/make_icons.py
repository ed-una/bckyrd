#!/usr/bin/env python3
"""Draw BCKYRD's launcher icon (option A, "lap clock") at 30 and 60 px.

    py make_icons.py

One colour (lime, the RUN colour, AAFF00, which the panel shows exactly) on
a transparent background, like the SDK examples' icons: a ring with the hour
filled in from 12 o'clock, as the race screen's lap ring fills. Drawn 16
times larger and scaled down, so the edges are soft but the shapes stay
crisp. The 30 px version uses a thicker stroke than a plain scale-down
would, so it still reads on the watch.

Writes the launcher icons the SDK packs, ..\\..\\Resources\\icon_30x30.png and
icon_60x60.png, and icons-preview.png (on black, real size and 4x) next to
this file. The store's 45, 40 and 25 px icons come in step 5.
"""
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
RESOURCES = os.path.normpath(os.path.join(HERE, "..", "..", "Resources"))
LIME = (0xAA, 0xFF, 0x00)
SS = 16   # supersampling


def finish(mask, size):
    """A white-on-black mask drawn at size*SS -> an RGBA icon in lime."""
    a = mask.resize((size, size), Image.LANCZOS)
    icon = Image.new("RGBA", (size, size), LIME + (0,))
    icon.putalpha(a)
    return icon


def lap_clock(size, stroke):
    """An outer ring, and inside it a sector from 12 o'clock round to about
    8 o'clock, with a gap between the two."""
    n = size * SS
    m = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(m)
    s = stroke * SS
    pad = SS // 2
    d.ellipse((pad, pad, n - 1 - pad, n - 1 - pad), outline=255, width=s)
    gap = s + max(SS, s * 3 // 4)
    inner = (pad + gap, pad + gap, n - 1 - pad - gap, n - 1 - pad - gap)
    # PIL angles: 0 is 3 o'clock, clockwise. From 12 o'clock (-90) for 240 degrees.
    d.pieslice(inner, -90, 150, fill=255)
    return finish(m, size)


def preview(i30, i60, out):
    """The icon on black, at real size and 4x (nearest neighbour)."""
    pad, label_h = 24, 28
    w = pad + 60 * 4 + pad + 60 + pad + 30 + pad
    h = pad + label_h + 60 * 4 + pad
    sheet = Image.new("RGB", (w, h), (0, 0, 0))
    d = ImageDraw.Draw(sheet)
    try:
        f = ImageFont.truetype("segoeui.ttf", 18)
    except OSError:
        f = ImageFont.load_default()
    d.text((pad, pad - 6), "BCKYRD  lap clock", fill=(235, 235, 235), font=f)
    y = pad + label_h
    big = i60.resize((240, 240), Image.NEAREST)
    sheet.paste(big, (pad, y), big)
    sheet.paste(i60, (pad + 240 + pad, y), i60)
    sheet.paste(i30, (pad + 240 + pad + 60 + pad, y + 15), i30)
    sheet.save(out)


def main():
    i30, i60 = lap_clock(30, 3), lap_clock(60, 5)
    i30.save(os.path.join(RESOURCES, "icon_30x30.png"))
    i60.save(os.path.join(RESOURCES, "icon_60x60.png"))
    preview(i30, i60, os.path.join(HERE, "icons-preview.png"))
    print("icons ->", RESOURCES)


if __name__ == "__main__":
    main()
