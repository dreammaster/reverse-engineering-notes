"""Decoder for QfG5 GRA (SPK type 2) graphics -> PNG.  usage: gra.py ARCHIVE ID [outprefix]

Layout (reverse engineered from QGGraphic, sub_4623F0/4625F0/4628E0):
  u32 mode          0 raw, 1 raw with depth, 2 RLE, 3 RLE with transparency (index 0xFF), 4 RLE over saved background
  u32 numFrames
  u16 palette[256]  RGB555 (engine converts to 565 on 565 displays)
  u32 frameOff[numFrames]            (at 0x208)
  frame:  i32 x, y, w, h; u32 numSub; u32 ?(delay/ms); u32 ?; u32 subOff[numSub] (offset from frame start)
  sub-frame data: mode 0: h rows of w (rounded up to 4) palette indexes
                  mode 1: the same with two bytes a pixel, palette index and depth (the depth is not written out here)
                  mode 2/3: per row  { s8 n; n>0: run of n of next byte; n<0: -n literal bytes; 0: end of row }
                  mode 3: index 0xFF is transparent
"""
import struct, sys, zlib
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk

def png(path, w, h, rgba):
    raw = b''.join(b'\0' + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    def ch(t, d): c = struct.pack('>I', len(d)) + t + d; return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))

def palette(b):
    p = []
    for i in range(256):
        v = struct.unpack_from('<H', b, 8 + i * 2)[0]
        r, g, bl = (v >> 10) & 31, (v >> 5) & 31, v & 31
        p.append(((r << 3) | (r >> 2), (g << 3) | (g >> 2), (bl << 3) | (bl >> 2)))
    return p

def decode(b):
    """returns list of frames; frame = list of subframes; subframe = (x,y,w,h,idx bytes with 0x100 = transparent as list)"""
    mode, nf = struct.unpack_from('<II', b, 0)
    first = struct.unpack_from('<I', b, 0x208)[0]
    nf = (first - 0x208) // 4
    frames = []
    for fo in struct.unpack_from('<%dI' % nf, b, 0x208):
        x, y, w, h, ns, a, c = struct.unpack_from('<iiiiIII', b, fo)
        subs = []
        for so in struct.unpack_from('<%dI' % ns, b, fo + 0x1C):
            p = fo + so
            pix = []
            if mode in (0, 1):
                step = 2 if mode == 1 else 1
                stride = (w * step + 3) & ~3
                for _ in range(h):
                    pix.append(list(b[p:p + w * step:step])); p += stride
            else:
                for _ in range(h):
                    row = []
                    while True:
                        n = struct.unpack_from('b', b, p)[0]; p += 1
                        if n == 0: break
                        if n > 0:
                            v = b[p]; p += 1; row.extend([v] * n)
                        else:
                            row.extend(b[p:p - n]); p -= n
                    row = (row + [255] * w)[:w] if len(row) < w else row[:w]
                    pix.append(row)
            subs.append((x, y, w, h, pix))
        frames.append(subs)
    return mode, frames

def to_rgba(pal, pix, w, h, mode):
    out = bytearray()
    for row in pix:
        for v in row:
            r, g, bl = pal[v]
            out += bytes((r, g, bl, 0 if (mode >= 3 and v == 255) else 255))
    return bytes(out)

if __name__ == '__main__':
    ar, rid = sys.argv[1], int(sys.argv[2]); pre = sys.argv[3] if len(sys.argv) > 3 else 'gra%d' % rid
    b = Spk(ar).get(2, rid); pal = palette(b); mode, frames = decode(b)
    print('mode', mode, 'frames', len(frames), [(s[0][2], s[0][3], len(s)) for s in frames][:8])
    for i, subs in enumerate(frames):
        for j, (x, y, w, h, pix) in enumerate(subs[:3]):
            png('%s_%d_%d.png' % (pre, i, j), w, h, to_rgba(pal, pix, w, h, mode))
