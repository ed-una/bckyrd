#!/usr/bin/env python3
"""Write the script that screenshots every page of the design gallery.

Reads the page list (X(id, "name") lines) from
Software/Apps/LVGL-GUI/gui/include/gui/gallery/GalleryPages.hpp and writes
gallery.txt next to this file: a screenshot of each page, named
"NN-name", then L2 to the next page. The same script runs in the simulator
(--script) and on the watch (una_watch run).

    py make_gallery_script.py [--wait MS]
"""
import argparse
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
PAGES = os.path.join(HERE, "..", "..", "Software", "Apps", "LVGL-GUI", "gui", "include", "gui",
                     "gallery", "GalleryPages.hpp")


def pages():
    with open(PAGES, encoding="utf-8") as f:
        return re.findall(r'^\s*X\(\s*\w+\s*,\s*"([^"]+)"\s*\)', f.read(), re.M)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--wait", type=int, default=1200, help="ms from a page change to its screenshot")
    args = ap.parse_args()
    names = pages()
    lines = ["# The design gallery: every page, then the next with L2.",
             "# Written by make_gallery_script.py from GalleryPages.hpp.",
             "2000    screenshot 01-" + names[0]]
    for i, name in enumerate(names[1:], start=2):
        lines.append("+300    click L2")
        lines.append(f"+{args.wait}   screenshot {i:02d}-{name}")
    lines.append("+500    exit")
    out = os.path.join(HERE, "gallery.txt")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{len(names)} pages -> {out}")


if __name__ == "__main__":
    main()
