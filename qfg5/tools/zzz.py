"""Decode QfG5 ZZZ (SPK type 8) per-pixel depth maps; usage: zzz.py ARCHIVE ID out.png
Stream (sub_432F20): s8 n; n>0 run of n copies of the next byte; n<0 -n literal bytes; 0 ends. Output is one byte per panorama
pixel, stored row-major in panorama terms: value(x,y) = o[y*W + x] (the engine fills a 400-wide, W-tall surface column by column).  The engine stores each value duplicated into a
16-bit word (v*0x0101) in an RGB565 sized surface.  Depth maps to distance via the NOD near/far doubles."""
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk
from gra import png

def decode_zzz(b):
    out = bytearray(); p = 0
    while True:
        n = b[p] - 256 if b[p] > 127 else b[p]; p += 1
        if n == 0: return out, p
        if n > 0: out += bytes([b[p]]) * n; p += 1
        else: out += b[p:p - n]; p -= n

if __name__ == '__main__':
    c = Spk(sys.argv[1]); rid = int(sys.argv[2])
    o, p = decode_zzz(c.get(8, rid)); H = 400; W = len(o) // H
    rgba = bytearray()
    for y in range(H):
        for x in range(W):
            v = o[y * W + x]; rgba += bytes((v, v, v, 255))
    png(sys.argv[3], W, H, bytes(rgba))
