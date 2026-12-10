"""Decode QfG5 IMG (SPK type 3, panorama strips) + NOD (type 4, 'QFG5' header with palette) to PNG.
usage: img.py ARCHIVE ID outprefix
IMG: 0x40 byte header (first 16 bytes BE, rest LE copy: width@0x20 height@0x24), then RLE rows (as GRA mode 2) through the
NOD palette (NOD+0xA8, 256 x RGBA8 -> RGB555).  Image is `height` rows of `width` pixels (stored column-major: transposed panorama)."""
import struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk
from gra import png

def nod_palette(nod):
    return [tuple(nod[0xA8 + i * 4: 0xA8 + i * 4 + 3]) for i in range(256)]

def decode_img(b):
    w, h = struct.unpack_from('<II', b, 0x20)
    p = 0x40; rows = []
    for _ in range(h):
        row = bytearray()
        while True:
            n = b[p] - 256 if b[p] > 127 else b[p]; p += 1
            if n == 0: break
            if n > 0: row += bytes([b[p]]) * n; p += 1
            else: row += b[p:p - n]; p -= n
        rows.append(bytes(row))
    return w, h, rows, p

if __name__ == '__main__':
    c = Spk(sys.argv[1]); rid = int(sys.argv[2]); pre = sys.argv[3]
    img = c.get(3, rid); nod = c.get(4, rid)
    w, h, rows, end = decode_img(img)
    print('w', w, 'h', h, 'consumed', end, 'of', len(img), 'row lens', set(len(r) for r in rows))
    pal = nod_palette(nod)
    # transpose: rows are columns of the panorama -> output h wide, w tall
    out = bytearray()
    for y in range(w):
        for x in range(h):
            r, g, bl = pal[rows[x][y]]; out += bytes((r, g, bl, 255))
    png(pre + '.png', h, w, bytes(out))
