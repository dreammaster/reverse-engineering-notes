"""Overlay RGD entry points on a room panorama using the recovered camera.  usage: rgd_overlay.py roomSet(200) pano(2000) out.png [mirror]"""
import sys, struct, math
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk
from img import decode_img, nod_palette
from gra import png

def entries(b):
    H = struct.unpack_from('<24I', b, 0)
    posOff, posN, eo = H[16], H[15], H[6]
    n = struct.unpack_from('<I', b, eo)[0]
    pos = [struct.unpack_from('<3d', b, posOff + 24 * i) for i in range(posN)]
    out = []
    for i in range(n):
        o = struct.unpack_from('<d', b, eo + 8 + 16 * i)[0]; pi, reg = struct.unpack_from('<2I', b, eo + 16 + 16 * i)
        out.append((i, o, pos[pi] if pi < posN else None, reg))
    return out

if __name__ == '__main__':
    c = Spk('CDN.SPK'); rs, pid = int(sys.argv[1]), int(sys.argv[2]); mirror = len(sys.argv) > 4
    b = c.get(6, rs); nod = c.get(4, pid); img = c.get(3, pid)
    cam = struct.unpack_from('<3d', nod, 0x78); w, h, rows, _ = decode_img(img)
    first = struct.unpack_from('>I', img, 8)[0]; ppr = 4000 / (2 * math.pi)
    pal = nod_palette(nod)
    W = h; buf = bytearray(); 
    for y in range(400):
        for x in range(W):
            buf += bytes(pal[rows[x][y]]) + b'\xff'
    def mark(x, y, col):
        for dx in range(-5, 6):
            for dy in range(-5, 6):
                if (abs(dx) == 5 or abs(dy) == 5) and 0 <= x + dx < W and 0 <= y + dy < 400:
                    buf[((y + dy) * W + x + dx) * 4:((y + dy) * W + x + dx) * 4 + 3] = col
    n = 0
    for i, o, p, reg in entries(b):
        if p is None: continue
        dx, dy, dz = p[0] - cam[0], p[1] - cam[1], p[2] - cam[2]
        az = math.atan2(dy, dx)
        if mirror: az = -az
        C = ((3 * math.pi / 2 - az) * ppr) % 4000
        x = int(C - first); rho = math.hypot(dx, dy)
        y = int(200 - ppr * dz / rho)
        if 0 <= x < W and 0 <= y < 400: mark(x, y, b'\xff\x20\x20'); n += 1
    png(sys.argv[3], W, 400, bytes(buf)); print('markers inside the arc:', n)
