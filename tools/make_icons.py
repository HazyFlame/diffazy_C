"""Generates app/resources/diffazy.ico and app/src/logo_png.h from logo.png.

The artwork is a square app tile sitting on a dark, glowing backdrop. This
script finds the tile by itself (bright warm pixels), cuts it out with a
transparent silhouette so the glow does not end up inside the icon, and
writes every size the app needs.

Run from the project root:  python tools/make_icons.py
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__)))
from pngtool import decode_png, crop, resize, write_ico, encode_png

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'logo.png')

ICO_SIZES = (16, 24, 32, 48, 64, 128, 256)
# Must match the pixel size the toolbar draws the badge at (main.cpp, Toolbar::draw).
# Generating it 1:1 means FLTK never rescales it: Fl_Image::RGB_scaling() is
# FL_RGB_SCALING_NEAREST by default, which turned a 48 px badge drawn at 30 px
# into dropped/duplicated pixel rows (the "broken" logo).
TOOLBAR_SIZE = 30

# A pixel belongs to the tile when it is bright and warm; the backdrop glow
# around it is dark red (r < 130), the tile itself is r > 200.
TILE_R = 200
TILE_A = 200
# Softening passes over the silhouette, in pixels. 1 keeps 16 px crisp.
FEATHER = 2
# Unsharp amount (percent) for icons at or below SHARPEN_MAX pixels. 60 keeps
# the document edges crisp without the white ringing that 120 produces.
SHARPEN = 60
SHARPEN_MAX = 64


def tile_spans(w, h, px):
    """Per-row [first, last] column of the tile, or None for empty rows."""
    spans = []
    for y in range(h):
        base = y * w * 4
        first = last = -1
        for x in range(w):
            i = base + x * 4
            if px[i] > TILE_R and px[i + 3] > TILE_A:
                if first < 0:
                    first = x
                last = x
        spans.append((first, last) if first >= 0 else None)
    return spans


def fill_rows(w, h, spans):
    """Filled silhouette: the tile is convex, so each row is one solid run."""
    mask = bytearray(w * h)
    for y, span in enumerate(spans):
        if span:
            base = y * w
            mask[base + span[0]:base + span[1] + 1] = b'\xff' * (span[1] - span[0] + 1)
    return mask


def feather(w, h, mask, passes):
    """Separable box blur -> antialiased alpha edge."""
    for _ in range(passes):
        tmp = bytearray(w * h)
        for y in range(h):
            base = y * w
            for x in range(w):
                s = n = 0
                for dx in (-1, 0, 1):
                    xx = x + dx
                    if 0 <= xx < w:
                        s += mask[base + xx]
                        n += 1
                tmp[base + x] = s // n
        out = bytearray(w * h)
        for y in range(h):
            base = y * w
            up = (y - 1) * w if y > 0 else -1
            dn = (y + 1) * w if y + 1 < h else -1
            for x in range(w):
                s = mask[base + x]
                n = 1
                if up >= 0:
                    s += tmp[up + x]
                    n += 1
                if dn >= 0:
                    s += tmp[dn + x]
                    n += 1
                out[base + x] = s // n
        mask = out
    return mask


def square_box(mask, w, h):
    """Opaque bounds of the silhouette, grown to a centred square."""
    x0, y0, x1, y1 = w, h, -1, -1
    for y in range(h):
        base = y * w
        for x in range(w):
            if mask[base + x] > 8:
                if x < x0:
                    x0 = x
                if x > x1:
                    x1 = x
                if y < y0:
                    y0 = y
                if y > y1:
                    y1 = y
    if x1 < 0:
        side = min(w, h)
        return (w - side) // 2, (h - side) // 2, side, side
    side = max(x1 - x0 + 1, y1 - y0 + 1)
    cx = (x0 + x1 + 1) // 2
    cy = (y0 + y1 + 1) // 2
    bx = min(max(cx - side // 2, 0), w - side)
    by = min(max(cy - side // 2, 0), h - side)
    return bx, by, side, side


def premultiply(rgba):
    out = bytearray(rgba)
    for i in range(0, len(out), 4):
        a = out[i + 3]
        if a != 255:
            out[i] = out[i] * a // 255
            out[i + 1] = out[i + 1] * a // 255
            out[i + 2] = out[i + 2] * a // 255
    return out


def unpremultiply(rgba):
    out = bytearray(rgba)
    for i in range(0, len(out), 4):
        a = out[i + 3]
        if a == 0:
            out[i] = out[i + 1] = out[i + 2] = 0
        elif a != 255:
            for c in range(3):
                v = out[i + c] * 255 // a
                out[i + c] = 255 if v > 255 else v
    return out


def scaled(w, h, rgba, nw, nh):
    """Resize without dark fringes: average premultiplied, then undo."""
    return unpremultiply(resize(w, h, premultiply(rgba), nw, nh))


def blur3(w, h, rgba):
    """3x3 box blur, edges clamped by skipping out-of-range taps."""
    tmp = bytearray(w * h * 4)
    for y in range(h):
        for x in range(w):
            acc = [0, 0, 0, 0]
            n = 0
            for dx in (-1, 0, 1):
                xx = x + dx
                if 0 <= xx < w:
                    i = (y * w + xx) * 4
                    for c in range(4):
                        acc[c] += rgba[i + c]
                    n += 1
            o = (y * w + x) * 4
            for c in range(4):
                tmp[o + c] = acc[c] // n
    out = bytearray(w * h * 4)
    for y in range(h):
        for x in range(w):
            acc = [0, 0, 0, 0]
            n = 0
            for dy in (-1, 0, 1):
                yy = y + dy
                if 0 <= yy < h:
                    i = (yy * w + x) * 4
                    for c in range(4):
                        acc[c] += tmp[i + c]
                    n += 1
            o = (y * w + x) * 4
            for c in range(4):
                out[o + c] = acc[c] // n
    return out


def sharpen(w, h, rgba, amount):
    """Unsharp mask on premultiplied data (no halo around the silhouette).

    A 772 px master averaged down to 30 px loses a lot of contrast; without
    this the badge reads as a soft blob at toolbar size.
    """
    pm = premultiply(rgba)
    soft = blur3(w, h, pm)
    out = bytearray(pm)
    for i in range(0, len(pm), 4):
        for c in range(3):
            v = pm[i + c] + amount * (pm[i + c] - soft[i + c]) // 100
            out[i + c] = 0 if v < 0 else (255 if v > 255 else v)
    return unpremultiply(out)


def sized(side, tile, n):
    """One icon at n x n: filtered downscale, sharpened when it is small."""
    img = scaled(side, side, tile, n, n)
    return sharpen(n, n, img, SHARPEN) if n <= SHARPEN_MAX else img


def main():
    w, h, px = decode_png(SRC)

    mask = feather(w, h, fill_rows(w, h, tile_spans(w, h, px)), FEATHER)
    x, y, side, _ = square_box(mask, w, h)
    print('tile box: %d,%d %dx%d (source %dx%d)' % (x, y, side, side, w, h))

    tile = crop(w, h, px, x, y, side, side)
    for row in range(side):
        src = (y + row) * w + x
        dst = row * side
        for col in range(side):
            a = tile[(dst + col) * 4 + 3] * mask[src + col] // 255
            tile[(dst + col) * 4 + 3] = a

    images = [(s, sized(side, tile, s)) for s in ICO_SIZES]
    out_ico = os.path.join(ROOT, 'app', 'resources', 'diffazy.ico')
    os.makedirs(os.path.dirname(out_ico), exist_ok=True)
    write_ico(out_ico, images)
    print('wrote', out_ico, os.path.getsize(out_ico), 'bytes')

    # Small PNG embedded in the executable for the toolbar badge.
    small = sized(side, tile, TOOLBAR_SIZE)
    png = encode_png(TOOLBAR_SIZE, TOOLBAR_SIZE, small)
    hdr = os.path.join(ROOT, 'app', 'src', 'logo_png.h')
    lines = [
        '// Generated by tools/make_icons.py - do not edit.',
        '// %dx%d PNG of logo.png used for the toolbar badge.' % (TOOLBAR_SIZE, TOOLBAR_SIZE),
        '#pragma once',
        '',
        'static const unsigned char kLogoPng[] = {',
    ]
    for i in range(0, len(png), 16):
        chunk = ', '.join('0x%02x' % b for b in png[i:i + 16])
        lines.append('    ' + chunk + ',')
    lines.append('};')
    lines.append('static const unsigned int kLogoPngLen = %d;' % len(png))
    lines.append('')
    open(hdr, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
    print('wrote', hdr, len(png), 'bytes of png')


if __name__ == '__main__':
    main()
