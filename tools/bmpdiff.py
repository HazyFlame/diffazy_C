"""Compare two 24bpp BMPs and report differing pixel bounding box + count."""
import struct
import sys


def load(path):
    with open(path, 'rb') as f:
        d = f.read()
    off = struct.unpack_from('<I', d, 10)[0]
    w, h = struct.unpack_from('<ii', d, 18)
    row = ((w * 3 + 3) // 4) * 4
    return w, abs(h), row, d[off:off + row * abs(h)]


a, b = sys.argv[1], sys.argv[2]
wa, ha, ra, pa = load(a)
wb, hb, rb, pb = load(b)
if (wa, ha) != (wb, hb):
    print('size differs: %dx%d vs %dx%d' % (wa, ha, wb, hb))
    sys.exit(1)
n = 0
x0 = y0 = 10 ** 9
x1 = y1 = -1
for y in range(ha):
    base = y * ra
    for x in range(wa):
        i = base + x * 3
        if pa[i:i + 3] != pb[i:i + 3]:
            n += 1
            x0 = min(x0, x)
            x1 = max(x1, x)
            y0 = min(y0, y)
            y1 = max(y1, y)
print('%s vs %s: %d differing px' % (a, b, n))
if n:
    print('  bbox x %d..%d  y %d..%d' % (x0, x1, y0, y1))
