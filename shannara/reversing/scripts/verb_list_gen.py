"""
sub_105B0 (the verbs offered for an object: the popup menu's list) answered by the original under unicorn, start state:
    python verb_list_gen.py OUT.tsv
columns: object, then the verb numbers of the list (a dword list ended by 0)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from retail_game import Game, ROOT   # noqa: E402

BUF = 0xC10000


def main():
    g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"))
    addr = g.byname["sub_105B0"]
    snap = g.snapshot()
    with open(sys.argv[1], "w") as f:
        for obj in list(range(0, 760)):
            g.restore(snap)
            g.uc.mem_write(BUF, bytes(256))
            try:
                g.call(addr, eax=obj, edx=BUF)
            except Exception:
                f.write("%d\tERR\n" % obj)
                continue
            vs = []
            for i in range(30):
                v = int.from_bytes(g.uc.mem_read(BUF + 4 * i, 4), "little")
                if v == 0:
                    break
                vs.append(v)
            f.write("%d\t%s\n" % (obj, " ".join(map(str, vs))))


main()
