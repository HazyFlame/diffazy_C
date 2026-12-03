"""Count 'text-like' pixels inside a BMP region.

Used to detect frames where an editor's text has been wiped by a bad
partial repaint: the glyph pixels simply vanish while the background stays.
"""
import struct
import sys


def load_bmp(path):
    with open(path, 'rb') as f:
        data = f.read()
    off = struct.unpack_from('<I', data, 10)[0]
    w, h = struct.unpack_from('<ii', data, 18)
    bpp = struct.unpack_from('<H', data, 28)[0]
    if bpp != 24:
        raise SystemExit('need 24bpp bmp, got %d' % bpp)
    flip = h > 0
    h = abs(h)
    row = ((w * 3 + 3) // 4) * 4
    px = data[off:off + row * h]
    return w, h, row, px, flip


def bright_count(path, x0, y0, x1, y1, thresh=90):
    w, h, row, px, flip = load_bmp(path)
    n = 0
    for y in range(y0, min(y1, h)):
        sy = (h - 1 - y) if flip else y
        base = sy * row
        for x in range(x0, min(x1, w)):
            b, g, r = px[base + x * 3], px[base + x * 3 + 1], px[base + x * 3 + 2]
            if r > thresh and g > thresh and b > thresh:
                n += 1
    return n


if __name__ == '__main__':
    x0, y0, x1, y1 = (int(v) for v in sys.argv[1:5])
    for p in sys.argv[5:]:
        print('%-28s %6d' % (p.split('/')[-1].split('\\')[-1], bright_count(p, x0, y0, x1, y1)))
