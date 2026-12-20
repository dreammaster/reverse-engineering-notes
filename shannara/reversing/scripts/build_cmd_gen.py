"""
build_command_line? (0x1E304) answered by the original under unicorn: vectors for src/tests/build_cmd_diff.cpp (start state)
    python build_cmd_gen.py OUT.tsv [seed] [count]
columns: eax edx ebx ecx  result  words CD914 CD918 CD920 CD922 CD924 CD92C  text(hex)    (the text comes from the game's files: keep OUT in game_out/)
"""
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from retail_game import Game, ROOT   # noqa: E402

OBJS = [0, 3, 4, 11, 35, 48, 54, 77, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 103, 5, 6, 7, 20, 40, 60]
VERBS = [0, 1, 2, 3, 4, 5, 6, 7, 10, 15, 16, 24, 31, 34, 37]
BUF = 0xC10000


def main():
    out = sys.argv[1]
    rnd = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 6000
    g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"))
    addr = g.byname["build_command_line?"]
    snap = g.snapshot()
    with open(out, "w") as f:
        for _ in range(count):
            a, d, b, c = rnd.choice(OBJS), rnd.choice(VERBS), rnd.choice(OBJS), rnd.choice(OBJS)
            g.restore(snap)
            g.uc.mem_write(BUF, bytes(256))
            try:
                r = g.call(addr, eax=a, edx=d, ebx=b, ecx=c, stack=(BUF,))
            except Exception as e:
                f.write("%d\t%d\t%d\t%d\tERR\n" % (a, d, b, c))
                continue
            txt = bytes(g.uc.mem_read(BUF, 256)).split(b"\0")[0]
            words = [int.from_bytes(g.uc.mem_read(x, 2), "little") for x in (0xCD914, 0xCD918, 0xCD920, 0xCD922, 0xCD924, 0xCD92C)]
            f.write("%d\t%d\t%d\t%d\t%d\t%s\t%s\n" % (a, d, b, c, r & 0xFFFFFFFF, " ".join(map(str, words)), txt.hex()))


main()
