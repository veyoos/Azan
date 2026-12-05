#!/usr/bin/env python3
"""Rasterize the display list produced by `preview_dev` (DevTools/preview/main.cpp).

This reproduces the GDI+ drawing calls of one AzanYar frame with Pillow so the
UI can be reviewed (and screenshotted) on Linux.  Persian text is drawn with the
application's own BYekan font; the display list already carries *visual order*
glyph sequences produced by the app's shaper, so the text is drawn left to right
exactly as GDI+ would.
"""
import json
import os
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

# The app hands the rasteriser *visual* (left-to-right) text and draws it with an
# explicit LTR base direction.  Pillow/libraqm would apply the bidi algorithm a
# second time, which mirrors Persian words, so it is switched off for the
# translation pass.  (Only for preview rendering - the real app is unaffected.)
os.environ.setdefault('RAQM', '0')

SS = 2                     # supersampling factor
FONT_PATH = 'app/assets/fonts/BYekan-Azan.ttf'


def col(s, alpha_mul=1.0):
    s = s.lstrip('#')
    a = int(s[0:2], 16)
    r = int(s[2:4], 16)
    g = int(s[4:6], 16)
    b = int(s[6:8], 16)
    return (r, g, b, int(a * alpha_mul))


_font_cache = {}


def font(size):
    px = max(1, int(round(size * SS)))
    if px not in _font_cache:
        _font_cache[px] = ImageFont.truetype(FONT_PATH, px)
    return _font_cache[px]


def layer(size):
    return Image.new('RGBA', size, (0, 0, 0, 0))


def path_points(cmds):
    """Flatten a recorded path (flat token list or list of [op, args...]) into subpaths."""
    if cmds and isinstance(cmds[0], str):
        items = []
        i = 0
        while i < len(cmds):
            op = cmds[i]
            i += 1
            nargs = {'M': 2, 'L': 2, 'A': 6, 'E': 4, 'Z': 0, 'S': 0}.get(op, 1)
            args = []
            while i < len(cmds) and not isinstance(cmds[i], str) and len(args) < nargs:
                args.append(cmds[i])
                i += 1
            items.append([op] + args)
        cmds = items
    subs, cur, start = [], [], None
    import math
    for item in cmds:
        op, vals = item[0], item[1:]
        if op == 'M':
            if cur:
                subs.append(cur)
            start = (vals[0], vals[1])
            cur = [start]
        elif op == 'L':
            cur.append((vals[0], vals[1]))
        elif op == 'A':
            x, y, w, h, a0, sw = vals
            cx, cy = x + w / 2, y + h / 2
            rx, ry = abs(w) / 2, abs(h) / 2
            steps = max(6, int(abs(sw) / 6))
            for i in range(steps + 1):
                ang = math.radians(a0 + sw * i / steps)
                cur.append((cx + rx * math.cos(ang), cy + ry * math.sin(ang)))
            start = cur[0] if cur else start
        elif op == 'E':
            x, y, w, h = vals
            if cur:
                subs.append(cur)
            cx, cy = x + w / 2, y + h / 2
            ring = []
            steps = 96
            for i in range(steps + 1):
                ang = 2 * math.pi * i / steps
                ring.append((cx + w / 2 * math.cos(ang), cy + h / 2 * math.sin(ang)))
            subs.append(ring)
            cur = []
            start = None
        elif op in ('Z', 'S'):
            if cur:
                cur.append(start if start else cur[0])
                subs.append(cur)
            cur = []
            start = None
    if cur:
        subs.append(cur)
    return subs


def brush_color(b, x=0, y=0):
    if b is None:
        return None
    if b['k'] == 0:
        return col(b['c'])
    # linear gradient
    c1, c2 = col(b['c']), col(b['c2'])
    p1, p2 = b['p1'], b['p2']
    dx, dy = p2[0] - p1[0], p2[1] - p1[1]
    denom = dx * dx + dy * dy or 1
    t = ((x - p1[0]) * dx + (y - p1[1]) * dy) / denom
    t = max(0.0, min(1.0, t))
    return tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(4))


def gradient_image(size, b, ox=0.0, oy=0.0):
    """Linear gradient sampled in page coordinates (ox/oy = top-left of the layer)."""
    w, h = size
    img = Image.new('RGBA', (w, h))
    px = img.load()
    c1, c2 = col(b['c']), col(b['c2'])
    p1, p2 = b['p1'], b['p2']
    dx, dy = p2[0] - p1[0], p2[1] - p1[1]
    denom = dx * dx + dy * dy or 1
    for y in range(h):
        yy = y + oy
        for x in range(w):
            t = ((x + ox - p1[0]) * dx + (yy - p1[1]) * dy) / denom
            t = 0.0 if t < 0 else (1.0 if t > 1 else t)
            px[x, y] = tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(4))
    return img


def clip_mask(shape_size, clip):
    """Build an 'L' mask (255 keep / 0 drop) for a recorded region."""
    m = Image.new('L', shape_size, 0)
    if not clip:
        return Image.new('L', shape_size, 255)
    d = ImageDraw.Draw(m)
    if clip['kind'] == 0:
        r = clip['rect']
        d.rectangle([r[0] * SS, r[1] * SS, (r[0] + r[2]) * SS, (r[1] + r[3]) * SS], fill=255)
    for path in clip.get('paths', []):
        for sub in path_points(path):
            if len(sub) >= 3:
                d.polygon([(p[0] * SS, p[1] * SS) for p in sub], fill=255)
    for path in clip.get('exclude', []):
        for sub in path_points(path):
            if len(sub) >= 3:
                d.polygon([(p[0] * SS, p[1] * SS) for p in sub], fill=0)
    return m


def add_masked(dst, shape, x, y, clip):
    if clip is None:
        dst.alpha_composite(shape, (x, y))
        return
    # clip coordinates are absolute, so build the mask on the whole canvas
    m_full = clip_mask(dst.size, clip)
    m = m_full.crop((x, y, x + shape.size[0], y + shape.size[1]))
    shape = shape.copy()
    shape.putalpha(Image.composite(shape.getchannel('A'), Image.new('L', shape.size, 0), m))
    dst.alpha_composite(shape, (x, y))


def rect_layer(w, h, color):
    img = Image.new('RGBA', (w, h), color)
    return img


def path_layer(size, subs, color):
    w, h = size
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for sub in subs:
        if len(sub) >= 3:
            d.polygon([(p[0] * SS, p[1] * SS) for p in sub], fill=color)
        elif len(sub) == 2:
            d.line([(sub[0][0] * SS, sub[0][1] * SS), (sub[1][0] * SS, sub[1][1] * SS)],
                   fill=color, width=max(1, int(SS)))
    return img


def stroke_path(size, subs, color, width, round_cap=True):
    w, h = size
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    lw = max(1, int(round(width * SS)))
    for sub in subs:
        pts = [(p[0] * SS, p[1] * SS) for p in sub]
        if len(pts) >= 2:
            d.line(pts, fill=color, width=lw, joint='curve')
            if round_cap:
                r = lw / 2
                for p in (pts[0], pts[-1]):
                    d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=color)
    return img


def render(frame, out_path, scale=SS):
    W = int(frame['w'] * scale)
    H = int(frame['h'] * scale)
    base = Image.new('RGBA', (W, H), (233, 237, 243, 255))
    # the frame is drawn in device pixels; the recorder works in logical units
    global SS
    SS = scale

    for c in frame['cmds']:
        t = c['t']
        clip = c.get('clip')
        if t == 'rect':
            x, y, w, h = c['r']
            b = c['c']
            if b['k'] == 1:
                shape = gradient_image((max(1, int(w * SS)), max(1, int(h * SS))), b, x * SS, y * SS)
            else:
                shape = Image.new('RGBA', (max(1, int(w * SS)), max(1, int(h * SS))), col(b['c']))
            add_masked(base, shape, int(x * SS), int(y * SS), clip)
        elif t == 'srect':
            x, y, w, h = c['r']
            pen = c['c']
            shape = Image.new('RGBA', (max(1, int(w * SS)), max(1, int(h * SS))), (0, 0, 0, 0))
            d = ImageDraw.Draw(shape)
            lw = max(1, int(round(pen['w'] * SS)))
            d.rectangle([lw / 2, lw / 2, shape.size[0] - lw / 2, shape.size[1] - lw / 2],
                        outline=col(pen['c']), width=lw)
            add_masked(base, shape, int(x * SS), int(y * SS), clip)
        elif t in ('ellipse', 'sellipse'):
            x, y, w, h = c['r']
            shape = Image.new('RGBA', (max(1, int(w * SS)), max(1, int(h * SS))), (0, 0, 0, 0))
            d = ImageDraw.Draw(shape)
            if t == 'ellipse':
                b = c['c']
                if b['k'] == 1:
                    grad = gradient_image(shape.size, b, x * SS, y * SS)
                    m = Image.new('L', shape.size, 0)
                    ImageDraw.Draw(m).ellipse([0, 0, shape.size[0] - 1, shape.size[1] - 1], fill=255)
                    shape = grad
                    shape.putalpha(m)
                else:
                    d.ellipse([0, 0, shape.size[0] - 1, shape.size[1] - 1], fill=col(b['c']))
            else:
                pen = c['c']
                lw = max(1, int(round(pen['w'] * SS)))
                d.ellipse([lw / 2, lw / 2, shape.size[0] - 1 - lw / 2, shape.size[1] - 1 - lw / 2],
                          outline=col(pen['c']), width=lw)
            add_masked(base, shape, int(x * SS), int(y * SS), clip)
        elif t == 'poly':
            pts = c['pts']
            xs = [p[0] for p in pts]
            ys = [p[1] for p in pts]
            x0, y0 = min(xs), min(ys)
            w = max(1, max(xs) - x0)
            h = max(1, max(ys) - y0)
            shape = Image.new('RGBA', (int(w * SS) + 2, int(h * SS) + 2), (0, 0, 0, 0))
            d = ImageDraw.Draw(shape)
            d.polygon([((p[0] - x0) * SS, (p[1] - y0) * SS) for p in pts], fill=col(c['c']['c']))
            add_masked(base, shape, int(x0 * SS), int(y0 * SS), clip)
        elif t == 'line':
            (x1, y1), (x2, y2) = c['pts']
            pen = c['c']
            pad = pen['w'] + 2
            x0, y0 = min(x1, x2) - pad, min(y1, y2) - pad
            w = abs(x2 - x1) + 2 * pad
            h = abs(y2 - y1) + 2 * pad
            shape = Image.new('RGBA', (max(1, int(w * SS)), max(1, int(h * SS))), (0, 0, 0, 0))
            d = ImageDraw.Draw(shape)
            d.line([((x1 - x0) * SS, (y1 - y0) * SS), ((x2 - x0) * SS, (y2 - y0) * SS)],
                   fill=col(pen['c']), width=max(1, int(pen['w'] * SS)))
            add_masked(base, shape, int(x0 * SS), int(y0 * SS), clip)
        elif t == 'arc':
            x, y, w, h = c['r']
            a0, sw = c['a']
            pen = c['c']
            subs = path_points([['A', x, y, w, h, a0, sw]])
            pad = pen['w'] + 2
            shape = Image.new('RGBA', (max(1, int((w + 2 * pad) * SS)), max(1, int((h + 2 * pad) * SS))),
                              (0, 0, 0, 0))
            d = ImageDraw.Draw(shape)
            pts = [((p[0] - x + pad) * SS, (p[1] - y + pad) * SS) for sub in subs for p in sub]
            if len(pts) >= 2:
                d.line(pts, fill=col(pen['c']), width=max(1, int(pen['w'] * SS)), joint='curve')
            add_masked(base, shape, int((x - pad) * SS), int((y - pad) * SS), clip)
        elif t in ('path', 'spath'):
            subs = path_points(c['p'])
            if t == 'path':
                b = c['c']
                if b['k'] == 1:
                    xs = [p[0] for s in subs for p in s] or [0]
                    ys = [p[1] for s in subs for p in s] or [0]
                    x0, y0 = int(min(xs)), int(min(ys))
                    w = max(1, int(max(xs) - min(xs)))
                    h = max(1, int(max(ys) - min(ys)))
                    mk = Image.new('L', (w * SS, h * SS), 0)
                    dm = ImageDraw.Draw(mk)
                    for sub in subs:
                        if len(sub) >= 3:
                            dm.polygon([((p[0] - x0) * SS, (p[1] - y0) * SS) for p in sub], fill=255)
                    shape = gradient_image((w * SS, h * SS), b, x0 * SS, y0 * SS)
                    shape.putalpha(mk)
                    add_masked(base, shape, x0 * SS, y0 * SS, clip)
                else:
                    xs = [p[0] for s in subs for p in s] or [0]
                    ys = [p[1] for s in subs for p in s] or [0]
                    x0, y0 = int(min(xs)) - 2, int(min(ys)) - 2
                    w = max(1, int(max(xs) - min(xs)) + 4)
                    h = max(1, int(max(ys) - min(ys)) + 4)
                    shape = path_layer((w * SS, h * SS),
                                       [[(p[0] - x0, p[1] - y0) for p in sub] for sub in subs],
                                       col(b['c']))
                    add_masked(base, shape, x0 * SS, y0 * SS, clip)
            else:
                pen = c['c']
                xs = [p[0] for s in subs for p in s] or [0]
                ys = [p[1] for s in subs for p in s] or [0]
                pad = pen['w'] + 2
                x0, y0 = int(min(xs) - pad), int(min(ys) - pad)
                w = max(1, int(max(xs) - min(xs) + 2 * pad))
                h = max(1, int(max(ys) - min(ys) + 2 * pad))
                shape = stroke_path((w * SS, h * SS),
                                    [[(p[0] - x0, p[1] - y0) for p in sub] for sub in subs],
                                    col(pen['c']), pen['w'], pen.get('cap') == 2)
                add_masked(base, shape, x0 * SS, y0 * SS, clip)
        elif t == 'image':
            # DrawImage from the embedded UI icon sheet (128px tiles, see
            # tools/gen_icon_sheet.py)
            sheet = Image.open('app/res/icons/ui-icons.png').convert('RGBA')
            sx, sy, sw, sh = c['src']
            tile = sheet.crop((int(sx), int(sy), int(sx + sw), int(sy + sh)))
            x, y, w, h = c['r']
            if w < 1 or h < 1:
                continue
            tile = tile.resize((max(1, int(w * SS)), max(1, int(h * SS))), Image.LANCZOS)
            add_masked(base, tile, int(x * SS), int(y * SS), clip)
        elif t == 'region':
            reg = c['reg']
            b = c['c']
            paths = reg.get('paths', [])
            subs = []
            for p in paths:
                subs += path_points(p)
            if not subs and reg['kind'] == 0:
                r = reg['rect']
                subs = [[(r[0], r[1]), (r[0] + r[2], r[1]), (r[0] + r[2], r[1] + r[3]),
                         (r[0], r[1] + r[3])]]
            for ex in reg.get('exclude', []):
                subs += path_points(ex)
            xs = [p[0] for s in subs for p in s] or [0]
            ys = [p[1] for s in subs for p in s] or [0]
            x0, y0 = int(min(xs)) - 2, int(min(ys)) - 2
            w = max(1, int(max(xs) - min(xs)) + 4)
            h = max(1, int(max(ys) - min(ys)) + 4)
            shape = path_layer((w * SS, h * SS), [[(p[0] - x0, p[1] - y0) for p in s] for s in subs],
                               col(b['c']))
            add_masked(base, shape, x0 * SS, y0 * SS, clip)
        elif t == 'text':
            draw_text(base, c)

    base = base.resize((frame['w'], frame['h']), Image.LANCZOS)
    base.convert('RGB').save(out_path)
    return out_path


def _visual(text):
    # Pillow already fills in visual order for an LTR paragraph, so the logical
    # string is what it should draw; this keeps a single place for that choice.
    return text


def draw_text(base, c):
    box = c['box']
    size = c['size']
    units = c['u']
    # the display list holds *visual* order presentation forms; Pillow draws
    # string order as-is, which is exactly what GDI+ paints in the app
    text = ''.join(chr(u) for u in units)
    f = font(size)
    color = col(c['c']['c'])
    # the display list already holds visual order; draw left-to-right
    tw = ImageDraw.Draw(Image.new('RGBA', (8, 8))).textlength(_visual(text), font=f)
    ascent, descent = f.getmetrics()
    th = ascent + descent
    if c['al'] == 3:
        # positioned glyph run (GDI+ DrawDriverString): the baseline is fixed by
        # the caller, so the app decides the vertical placement of every run
        x = box[0] * SS
        y = box[1] * SS - ascent
    else:
        x = box[0] * SS
        if c['al'] == 1:
            x = (box[0] + (box[2] - tw / SS) / 2) * SS
        elif c['al'] == 2:
            x = (box[0] + box[2]) * SS - tw
        y = box[1] * SS + (box[3] * SS - th) / 2 if c['la'] == 1 else box[1] * SS
    layer_img = Image.new('RGBA', base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer_img)
    dy = 0 if c['al'] == 3 else -descent * 0.15
    d.text((round(x), round(y + dy)), _visual(text), font=f, fill=color)
    clip = c.get('clip')
    if clip:
        m = clip_mask(base.size, clip)
        layer_img.putalpha(Image.composite(layer_img.getchannel('A'),
                                           Image.new('L', base.size, 0), m))
    base.alpha_composite(layer_img)


if __name__ == '__main__':
    frame = json.load(open(sys.argv[1]))
    out = sys.argv[2] if len(sys.argv) > 2 else 'preview.png'
    print(render(frame, out))
