"""Render a TRIM model: texture sheet + orthographic front/side projection of all parts.  usage: mdl_view.py ID out_prefix"""
import sys, struct
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk
import mdl
from gra import png

def pal(b):   # 256 x 4 bytes at 0x2C; entry = (pad, c1, c2, c3)
    return [tuple(b[0x2c + i * 4 + 1:0x2c + i * 4 + 4]) for i in range(256)]

def place(m, anm, frame):
    """apply ANM frame to the model parts -> list of (verts, faces)"""
    out = []
    for p, r in zip(m['parts'], anm['frames'][frame]):
        M, t = r['m'], r['t']
        vs = [(M[0] * x + M[1] * y + M[2] * z + t[0], M[3] * x + M[4] * y + M[5] * z + t[1], M[6] * x + M[7] * y + M[8] * z + t[2]) for x, y, z in p['verts']]
        out.append((p, vs))
    return out

if __name__ == '__main__':
    mid = int(sys.argv[1]); pre = sys.argv[2]
    b = Spk('HDNW.SPK').get(13, mid); m = mdl.parse(b); P = pal(b)
    for p in m['parts']:
        for k, (w, h, off) in enumerate(p['texs']):
            rgba = bytearray()
            for v in b[off:off + w * h]: rgba += bytes(P[v]) + b'\xff'
            png('%s_%s_tex%d.png' % (pre, p['name'].replace(' ', '_'), k), w, h, bytes(rgba))
    # projection
    W, H = 400, 500; img = bytearray(b'\x20\x20\x20\xff' * (W * H))
    seen = set(); parts = []
    for p in m['parts']:
        if p['name'] not in seen: seen.add(p['name']); parts.append(p)
    allv = [v for p in parts for v in p['verts']]
    print('bbox x', min(v[0] for v in allv), max(v[0] for v in allv), 'z', min(v[2] for v in allv), max(v[2] for v in allv))
    xs = [v[0] for v in allv]; zs = [v[2] for v in allv]
    sc = min((W - 20) / (max(xs) - min(xs) + 1e-6), (H - 20) / (max(zs) - min(zs) + 1e-6))
    def pt(v): return int(10 + (v[0] - min(xs)) * sc), int(H - 10 - (v[2] - min(zs)) * sc)
    def line(a, b2):
        x0, y0 = a; x1, y1 = b2; n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for i in range(n + 1):
            x = x0 + (x1 - x0) * i // n; y = y0 + (y1 - y0) * i // n
            if 0 <= x < W and 0 <= y < H: img[(y * W + x) * 4:(y * W + x) * 4 + 3] = b'\xe0\xe0\x80'
    for p in parts:
        for f in p['faces']:
            vs = [pt(p['verts'][i]) for i in f[0:3] if i < len(p['verts'])]
            if len(vs) == 3:
                line(vs[0], vs[1]); line(vs[1], vs[2]); line(vs[2], vs[0])
    png(pre + '_front.png', W, H, bytes(img))
    print(m['name'], len(m['parts']), 'parts', sum(len(p['faces']) for p in m['parts']), 'faces')
