"""Minimal PNG (RGBA8) decoder + ICO/PNG writer used to derive app icons.

Only what this project needs: non-interlaced, 8-bit, colour type 6 (RGBA).
"""
import struct
import zlib


def decode_png(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'\x89PNG\r\n\x1a\n', 'not a png'
    pos = 8
    w = h = bitdepth = colortype = interlace = None
    idat = bytearray()
    while pos < len(d):
        (length,) = struct.unpack_from('>I', d, pos)
        tag = d[pos + 4:pos + 8]
        data = d[pos + 8:pos + 8 + length]
        pos += 12 + length
        if tag == b'IHDR':
            w, h, bitdepth, colortype, comp, filt, interlace = struct.unpack('>IIBBBBB', data)
        elif tag == b'IDAT':
            idat += data
        elif tag == b'IEND':
            break
    assert bitdepth == 8 and colortype == 6 and interlace == 0, (bitdepth, colortype, interlace)
    raw = zlib.decompress(bytes(idat))
    bpp = 4
    stride = w * bpp
    out = bytearray(stride * h)
    prev = bytearray(stride)
    p = 0
    for y in range(h):
        f = raw[p]
        p += 1
        line = bytearray(raw[p:p + stride])
        p += stride
        if f == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 0xFF
        elif f == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif f == 3:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif f == 4:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 0xFF
        elif f != 0:
            raise ValueError('filter %d' % f)
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return w, h, out


def encode_png(w, h, rgba):
    raw = bytearray()
    stride = w * 4
    for y in range(h):
        raw.append(0)
        raw += rgba[y * stride:(y + 1) * stride]

    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF)

    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(bytes(raw), 9))
            + chunk(b'IEND', b''))


def crop(w, h, rgba, x0, y0, cw, ch):
    out = bytearray(cw * ch * 4)
    for y in range(ch):
        src = ((y0 + y) * w + x0) * 4
        out[y * cw * 4:(y + 1) * cw * 4] = rgba[src:src + cw * 4]
    return out


def resize(w, h, rgba, nw, nh):
    """Box-average downscale (good enough for icon sizes)."""
    out = bytearray(nw * nh * 4)
    for y in range(nh):
        sy0 = y * h // nh
        sy1 = max(sy0 + 1, (y + 1) * h // nh)
        for x in range(nw):
            sx0 = x * w // nw
            sx1 = max(sx0 + 1, (x + 1) * w // nw)
            r = g = b = a = 0
            n = 0
            for yy in range(sy0, sy1):
                base = (yy * w + sx0) * 4
                for xx in range(sx1 - sx0):
                    r += rgba[base]; g += rgba[base + 1]
                    b += rgba[base + 2]; a += rgba[base + 3]
                    base += 4
                    n += 1
            i = (y * nw + x) * 4
            out[i] = r // n
            out[i + 1] = g // n
            out[i + 2] = b // n
            out[i + 3] = a // n
    return out


def write_ico(path, images):
    """images: list of (size, rgba). Entries are stored as 32bpp DIB with alpha."""
    n = len(images)
    header = struct.pack('<HHH', 0, 1, n)
    entries = b''
    blobs = b''
    offset = 6 + 16 * n
    for size, rgba in images:
        # BITMAPINFOHEADER: height is doubled (image + AND mask)
        bi = struct.pack('<IiiHHIIiiII', 40, size, size * 2, 1, 32, 0,
                         size * size * 4, 0, 0, 0, 0)
        px = bytearray()
        for y in range(size - 1, -1, -1):  # bottom-up BGRA
            row = rgba[y * size * 4:(y + 1) * size * 4]
            for x in range(size):
                px += bytes((row[x * 4 + 2], row[x * 4 + 1], row[x * 4], row[x * 4 + 3]))
        mask_row = ((size + 31) // 32) * 4
        mask = bytearray(mask_row * size)
        for y in range(size):
            src_y = size - 1 - y
            for x in range(size):
                if rgba[(src_y * size + x) * 4 + 3] < 128:
                    mask[y * mask_row + (x // 8)] |= 0x80 >> (x % 8)
        blob = bi + bytes(px) + bytes(mask)
        entries += struct.pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32,
                               len(blob), offset)
        offset += len(blob)
        blobs += blob
    open(path, 'wb').write(header + entries + blobs)


def alpha_profile(w, h, rgba):
    rows = []
    for y in range(h):
        cnt = 0
        for x in range(w):
            if rgba[(y * w + x) * 4 + 3] > 32:
                cnt += 1
        rows.append(cnt)
    return rows
