#!/usr/bin/env python3
"""Build the application icon set from one square master image.

Produces:
  app/res/app.ico          multi-size Windows icon (16..256) embedded in the exe
  installer/app.ico        the same file for the NSIS installer / shortcuts
  app/assets/icon.png      256px PNG used inside the app (About page, title bar)
  installer/welcome.bmp    NSIS welcome page bitmap (164x314)
  installer/header.bmp     NSIS header bitmap (150x57)

usage: python3 tools/gen_icons.py [master.png]
"""
import sys
from PIL import Image

MASTER = sys.argv[1] if len(sys.argv) > 1 else 'app/assets/icon-master.png'
SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]


def load_square():
    im = Image.open(MASTER).convert('RGBA')
    # trim transparent margins *and* leftover white frame pixels so the artwork
    # really fills the square (the supplied PNG had a wide white border)
    box = im.getchannel('A').point(lambda v: 255 if v > 8 else 0).getbbox()
    if box:
        im = im.crop(box)
    w, h = im.size
    px = im.load()
    minx, miny, maxx, maxy = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a > 200 and not (r > 250 and g > 250 and b > 250):
                minx, maxx = min(minx, x), max(maxx, x)
                miny, maxy = min(miny, y), max(maxy, y)
    if maxx > minx and maxy > miny:
        im = im.crop((minx, miny, maxx + 1, maxy + 1))
    w, h = im.size
    side = max(w, h)
    canvas = Image.new('RGBA', (side, side), (0, 0, 0, 0))
    canvas.paste(im, ((side - w) // 2, (side - h) // 2))
    return canvas


def rounded(im, radius_ratio=0.18):
    """Rounded-square mask so the icon matches the app's neumorphic cards."""
    from PIL import ImageDraw
    w, h = im.size
    r = int(min(w, h) * radius_ratio)
    mask = Image.new('L', (w * 4, h * 4), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle([0, 0, w * 4 - 1, h * 4 - 1], radius=r * 4, fill=255)
    mask = mask.resize((w, h), Image.LANCZOS)
    out = im.copy()
    out.putalpha(Image.composite(im.getchannel('A'), Image.new('L', (w, h), 0), mask))
    return out


def main():
    master = load_square()
    # the source art is portrait; pad it into a square with the artwork centred
    frames = []
    for s in SIZES:
        small = master.resize((s, s), Image.LANCZOS)
        if s <= 32:
            # tiny sizes read better without the corner rounding
            frames.append(small)
        else:
            frames.append(rounded(small))
    big = frames[-1]
    big.save('app/res/app.ico', format='ICO', sizes=[(s, s) for s in SIZES])
    big.save('installer/app.ico', format='ICO', sizes=[(s, s) for s in SIZES])
    big.save('app/assets/icon.png')

    # NSIS bitmaps keep the light branding colour of the installer
    bg = (233, 237, 243)
    welcome = Image.new('RGB', (164, 314), bg)
    art = master.resize((132, 132), Image.LANCZOS)
    welcome.paste(art, ((164 - art.width) // 2, (314 - art.height) // 2), art)
    welcome.save('installer/welcome.bmp')

    header = Image.new('RGB', (150, 57), bg)
    art = master.resize((50, 50), Image.LANCZOS)
    header.paste(art, (150 - art.width - 8, (57 - art.height) // 2), art)
    header.save('installer/header.bmp')
    print('icons written: app/res/app.ico, installer/app.ico, app/assets/icon.png, '
          'installer/welcome.bmp, installer/header.bmp')


if __name__ == '__main__':
    main()
