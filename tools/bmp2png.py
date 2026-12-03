import struct, sys, zlib

def bmp_to_png(src, dst):
    d = open(src, 'rb').read()
    off = struct.unpack_from('<I', d, 10)[0]
    w, h = struct.unpack_from('<ii', d, 18)
    topdown = h < 0
    h = abs(h)
    row = ((w * 3 + 3) // 4) * 4

    raw = bytearray()
    for y in range(h):
        sy = y if topdown else (h - 1 - y)
        raw.append(0)  # filter: none
        base = off + sy * row
        line = d[base:base + w * 3]
        for x in range(w):
            b, g, r = line[x * 3], line[x * 3 + 1], line[x * 3 + 2]
            raw += bytes((r, g, b))

    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(bytes(raw), 9))
    png += chunk(b'IEND', b'')
    open(dst, 'wb').write(png)

if __name__ == '__main__':
    bmp_to_png(sys.argv[1], sys.argv[2])
    print('ok')
