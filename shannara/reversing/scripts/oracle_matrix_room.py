"""oracle_matrix.py for another room: puts the party in ROOM first (word 0xADE96), then runs every verb against the objects that are in that room (items,
containers, characters whose location is the room) and a few party members.

    python oracle_matrix_room.py OUT.tsv ROOM [extra objects...]

Rooms with the most objects first: `python oracle_matrix_room.py --list`.  The output holds game text: keep it in game_out/.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import oracle_matrix as om   # noqa: E402
from retail_game import Game, ROOT, load_tsv   # noqa: E402


def setup():
    g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"))
    n = g.r16(0x217A0)
    ptrs = [g.r32(0x20919 + 5 * i) for i in range(n)]
    types = [g.r8(0x20918 + 5 * i) for i in range(n)]
    return g, n, ptrs, types


def children(g, n, ptrs, types, room):
    out = []
    for i in range(n):
        t = types[i]
        if t in (2, 5):
            loc = g.r16(ptrs[i] + 0xA)
        elif t == 3:
            loc = g.r16(ptrs[i] + 0xB)
        else:
            continue
        if loc == room:
            out.append(i + 1)
    return out


def main():
    if sys.argv[1] == "--list":
        g, n, ptrs, types = setup()
        counts = {}
        for i in range(n):
            if types[i] in (2, 3, 5):
                loc = g.r16(ptrs[i] + (0xB if types[i] == 3 else 0xA))
                if loc < n and types[loc - 1] == 1 if loc else False:
                    counts[loc] = counts.get(loc, 0) + 1
        for r, c in sorted(counts.items(), key=lambda x: -x[1])[:40]:
            print(r, c)
        return
    if sys.argv[1] == "--all":          # every room, one file each in the folder sys.argv[2]
        g, n, ptrs, types = setup()
        start = g.snapshot()
        for room in [i + 1 for i in range(n) if types[i] == 1]:
            g.restore(start)
            run_room(g, n, ptrs, types, os.path.join(sys.argv[2], "matrix_r%d.tsv" % room), room, [])
        return
    out_path, room = sys.argv[1], int(sys.argv[2])
    g, n, ptrs, types = setup()
    run_room(g, n, ptrs, types, out_path, room, sys.argv[3:])


def run_room(g, n, ptrs, types, out_path, room, extra):
    g.w16(0xADE96, room)
    objs = [0, 3] + children(g, n, ptrs, types, room)[:12] + [int(a) for a in extra]
    verbs = [(int(r["verb"]), r["name"], r["preposition"], r["flags"]) for r in load_tsv("retail_verb_handlers.tsv") if r["name"]]
    base = g.snapshot()
    rows = 0
    with open(out_path, "w", encoding="utf-8") as f:
        f.write("verb\tname\tdobj\tiobj\tresult\tchanges\ttext\n")
        for vid, name, prep, flags in verbs:
            nobj = int(flags or 1)
            for d in (objs if nobj >= 1 else [0]):
                for i in (objs if nobj >= 2 else [0]):
                    if nobj >= 2 and i == 0:
                        continue
                    g.restore(base)
                    before = om.state(g, ptrs, types)
                    try:
                        r = g.command(vid, d, i)
                        err = ""
                    except Exception as e:
                        r, err = -1, "ERR " + str(e)[:40]
                    after = om.state(g, ptrs, types)
                    text = (g.text() + err).replace("\n", "\\n").replace("\t", " ")
                    f.write("%d\t%s%s\t%d\t%d\t%d\t%s\t%s\n" % (vid, name, " " + prep if prep else "", d, i, r & 0xFFFFFFFF, om.diff(before, after), text))
                    rows += 1
    print("wrote", rows, "rows to", out_path, "objects", objs)


if __name__ == "__main__":
    main()
