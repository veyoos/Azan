#!/usr/bin/env python3
"""Packs every image the interface draws as a bitmap into one RGBA sheet.

The app never decodes a PNG at runtime: the sheet is embedded as raw RGBA and
GDI+ builds a bitmap straight from those pixels (see ui.cpp).  The offline
preview reads the very same pixel array, so both render identically.

Tiles (128x128 each, in this order):

  0 home        (round 3 icons8 "3D sugary")
  1 calendar
  2 praying person
  3 settings gear
  4 mosque
  5 Quran
  6 phone book  (round 3)
  7 logo        (round 4 upload, Logo.png)
  8 dawn        (round 4 upload, Morning.png)
  9 noon        (round 4 upload, Noon.png)
 10 sunset      (round 4 upload, Sunset.png)

usage: python3 tools/gen_icon_sheet.py [source_dir]
"""
import os
import sys
from PIL import Image, ImageDraw

TILE = 128
OUT_PNG = 'app/res/icons/ui-icons.png'
OUT_H = 'app/res/icons/ui-icons.rgba.h'

# The uploads are kept in the repository under app/assets/icons/ so a fresh
# checkout can always regenerate the sheet.
DEFAULT_SRC = 'app/assets/icons'

FILES = [
    'Home.png', 'Calendar.png', 'Mosque Prayer.png', 'Settings.png',
    'Mosque.png', 'Quran Book.png', 'Phonebook.png',
    'Logo.png', 'Morning.png', 'Noon.png', 'Sunset.png',
]


def tile(path, square=True):
    im = Image.open(path).convert('RGBA')
    box = im.getchannel('A').point(lambda v: 255 if v > 6 else 0).getbbox()
    if box:
        im = im.crop(box)
    w, h = im.size
    side = max(w, h) if square else h
    canvas = Image.new('RGBA', (side, side), (0, 0, 0, 0))
    canvas.paste(im, ((side - w) // 2, (side - h) // 2), im)
    return canvas.resize((TILE, TILE), Image.LANCZOS)


def rounded(im, ratio=0.22):
    w, h = im.size
    mask = Image.new('L', (w * 4, h * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, w * 4 - 1, h * 4 - 1], radius=int(w * ratio) * 4,
                                           fill=255)
    out = im.copy()
    out.putalpha(Image.composite(im.getchannel('A'), Image.new('L', (w, h), 0),
                                 mask.resize((w, h), Image.LANCZOS)))
    return out


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_SRC
    missing = [f for f in FILES if not os.path.isfile(os.path.join(src, f))]
    if missing:
        print('missing source images in %s: %s' % (src, ', '.join(missing)))
        print('(keeping the committed sheet)')
        return 0
    sheet = Image.new('RGBA', (TILE * len(FILES), TILE), (0, 0, 0, 0))
    for i, name in enumerate(FILES):
        art = tile(os.path.join(src, name))
        # every tile gets the same rounded-square silhouette so the navigation
        # row keeps one rhythm even though the uploads have different shapes.
        # The logo keeps its own outline: it is a pointed arch and a square mask
        # would cut its tip.
        if name == 'Logo.png':
            sheet.paste(art, (i * TILE, 0), art)
        else:
            sheet.paste(rounded(art), (i * TILE, 0), rounded(art))
    sheet.save(OUT_PNG)

    px = sheet.load()
    with open(OUT_H, 'w', encoding='utf-8') as f:
        f.write('// Generated from %s: raw RGBA, %dx%d (%d tiles).\n'
                % (OUT_PNG, sheet.size[0], sheet.size[1], len(FILES)))
        f.write('// Do not edit; run tools/gen_icon_sheet.py.\n')
        f.write('#pragma once\n')
        f.write('static const unsigned char kIconSheetRGBA[] = {')
        for y in range(TILE):
            parts = []
            for x in range(sheet.size[0]):
                r, g, b, a = px[x, y]
                parts.append('%d,%d,%d,%d' % (r, g, b, a))
            f.write(','.join(parts))
            f.write(',\n' if y + 1 < TILE else '\n')
        f.write('};\n')
    print('icon sheet written: %s (%dx%d), %s' % (OUT_PNG, sheet.size[0], sheet.size[1], OUT_H))
    return 0


if __name__ == '__main__':
    sys.exit(main())
