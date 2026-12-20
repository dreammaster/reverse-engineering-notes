"""
Random regions (rectangles and polygons) and points, answered by the ORIGINAL in_region_ (0x7D4A8) under unicorn: writes vectors for src/tests/test_region.cpp
    python region_fuzz_gen.py OUT.txt [count] [seed]
line: type x1 y1 x2 y2 n (px py)*n  qx qy  expected
"""
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from retail_game import Game, ROOT   # noqa: E402


def main():
    out, count, seed = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 5000, int(sys.argv[3]) if len(sys.argv) > 3 else 1
    rnd = random.Random(seed)
    g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"), keep_extra=("in_region_",))
    addr = g.byname["in_region_"]
    rec, pts = 0xC10000, 0xC11000
    with open(out, "w") as f:
        for k in range(count):
            kind = rnd.choice([1, 3, 3, 3, 4])
            x1, y1 = rnd.randint(0, 20), rnd.randint(0, 20)
            x2, y2 = x1 + rnd.randint(0, 25), y1 + rnd.randint(0, 25)
            n = rnd.randint(3, 8) if kind == 3 and rnd.random() < 0.9 else 0
            P = [(rnd.randint(x1, x2), rnd.randint(y1, y2)) for _ in range(n)]
            if n and rnd.random() < 0.3:           # horizontal edges and repeated vertices
                for i in range(1, n):
                    if rnd.random() < 0.4:
                        P[i] = (P[i][0], P[i - 1][1])
            g.uc.mem_write(rec, bytes(32))
            g.w8(rec, kind)
            for off, v in ((2, x1), (6, y1), (0xA, x2), (0xE, y2), (0x18, n), (0x1C, pts)):
                g.w32(rec + off, v & 0xFFFFFFFF)
            for i, (px, py) in enumerate(P):
                g.w32(pts + 8 * i, px)
                g.w32(pts + 8 * i + 4, py)
            for _ in range(8):
                qx, qy = rnd.randint(x1 - 2, x2 + 2), rnd.randint(y1 - 2, y2 + 2)
                if P and rnd.random() < 0.3:
                    qx, qy = rnd.choice(P)
                r = g.call(addr, eax=rec, edx=qx & 0xFFFFFFFF, ebx=qy & 0xFFFFFFFF) & 0xFFFFFFFF
                f.write("%d %d %d %d %d %d %s %d %d %d\n" % (kind, x1, y1, x2, y2, n, " ".join("%d %d" % p for p in P), qx, qy, r))
    print("wrote", out)


if __name__ == "__main__":
    main()
