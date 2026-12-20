"""
Random window / region tables answered by the ORIGINAL get_region_ (0x7C980) under unicorn: vectors for src/tests/test_region.cpp
    python region_set_fuzz_gen.py OUT.txt [count] [seed]
file: "T nwin" then per window "W x1 y1 x2 y2 nreg" and per region "R type flags x1 y1 x2 y2 n (px py)*n", then "Q x y found type window index" lines; next table starts with T
"""
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from retail_game import Game, ROOT   # noqa: E402

WX1, WX2, WY1, WY2, NREG, RGN, NWIN = 0xD4658, 0xD4680, 0xD45E0, 0xD4630, 0xD4AE4, 0xD4B0C, 0xCA1FC


def main():
    out, count, seed = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 300, int(sys.argv[3]) if len(sys.argv) > 3 else 1
    rnd = random.Random(seed)
    g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"), keep_extra=("get_region_", "in_region_", "sub_79E3C"))
    addr = g.byname["get_region_"]
    heap = 0xC20000
    outp = 0xC1F000
    with open(out, "w") as f:
        for k in range(count):
            nwin = rnd.randint(1, 4)
            g.w32(NWIN, nwin)
            f.write("T %d\n" % nwin)
            cur = heap
            for w in range(nwin):
                x1, y1 = rnd.randint(0, 10), rnd.randint(0, 10)
                x2, y2 = x1 + rnd.randint(10, 40), y1 + rnd.randint(10, 40)
                for base, v in ((WX1, x1), (WX2, x2), (WY1, y1), (WY2, y2)):
                    g.w32(base + 4 * w, v)
                nreg = rnd.randint(0, 6)
                g.w32(NREG + 4 * w, nreg)
                g.w32(RGN + 4 * w, cur)
                f.write("W %d %d %d %d %d\n" % (x1, y1, x2, y2, nreg))
                arr = cur
                cur += 32 * max(nreg, 1)
                for r in range(nreg):
                    kind = rnd.choice([1, 3, 3, 4, 5, 8])
                    flags = rnd.choice([0, 0, 0, 0x80, 5])
                    rx1, ry1 = rnd.randint(x1 - 3, x2), rnd.randint(y1 - 3, y2)
                    rx2, ry2 = rx1 + rnd.randint(0, 25), ry1 + rnd.randint(0, 25)
                    n = rnd.randint(3, 7) if kind == 3 and rnd.random() < 0.8 else 0
                    P = [(rnd.randint(rx1, rx2), rnd.randint(ry1, ry2)) for _ in range(n)]
                    rec = arr + 32 * r
                    g.uc.mem_write(rec, bytes(32))
                    g.w8(rec, kind)
                    g.w8(rec + 1, flags)
                    for off, v in ((2, rx1), (6, ry1), (0xA, rx2), (0xE, ry2), (0x18, n), (0x1C, cur)):
                        g.w32(rec + off, v & 0xFFFFFFFF)
                    for i, (px, py) in enumerate(P):
                        g.w32(cur + 8 * i, px)
                        g.w32(cur + 8 * i + 4, py)
                    cur += 8 * max(n, 1)
                    f.write("R %d %d %d %d %d %d %d %s\n" % (kind, flags, rx1, ry1, rx2, ry2, n, " ".join("%d %d" % p for p in P)))
            for _ in range(40):
                qx, qy = rnd.randint(-2, 60), rnd.randint(-2, 60)
                for k2 in range(3):
                    g.w32(outp + 4 * k2, 0x7777)
                r = g.call(addr, eax=qx & 0xFFFFFFFF, edx=qy & 0xFFFFFFFF, ebx=outp + 4, ecx=outp + 8, stack=[outp]) & 0xFFFFFFFF
                f.write("Q %d %d %d %d %d %d\n" % (qx, qy, r & 0xFF, g.r32(outp) if r & 0xFF else -1, g.r32(outp + 4) if True else 0, g.r32(outp + 8)))
    print("wrote", out)


if __name__ == "__main__":
    main()
