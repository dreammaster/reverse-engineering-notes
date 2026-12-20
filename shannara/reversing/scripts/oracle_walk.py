"""
Random walk through the real game logic (retail_game.py): OUT.tsv gets one row per command in the oracle_matrix format, but the state carries over
from command to command (changes are relative to the previous command).  Verb 16 is the direction command: its dobj column holds the direction
(written to the byte at 0xCD930 first).  The output holds the game's own text, so keep it in game_out/.

    python oracle_walk.py OUT.tsv [seed] [steps]
"""
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from retail_game import Game, ROOT, load_tsv   # noqa: E402
from oracle_matrix import state, diff          # noqa: E402
from oracle_matrix_room import children        # noqa: E402


def main():
    out_path = sys.argv[1]
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    steps = int(sys.argv[3]) if len(sys.argv) > 3 else 300
    rnd = random.Random(seed)
    g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"))
    g.max_insns = 400_000        # a command that waits for input would otherwise take minutes to give up
    n = g.r16(0x217A0)
    ptrs = [g.r32(0x20919 + 5 * i) for i in range(n)]
    types = [g.r8(0x20918 + 5 * i) for i in range(n)]
    verbs = [(int(r["verb"]), r["name"], r["preposition"], int(r["flags"] or 1)) for r in load_tsv("retail_verb_handlers.tsv") if r["name"]]
    rooms = [i + 1 for i in range(n) if types[i] == 1]

    def room_exit(g, d, room):
        snap = g.snapshot()
        g.w8(0xCD930, d)
        try:
            g.command(16, 0, 0)
        except Exception:
            pass
        moved = g.r16(0xADE96) != room
        g.restore(snap)
        g.text()
        return moved

    with open(out_path, "w", encoding="utf-8", buffering=1) as f:
        f.write("verb\tname\tdobj\tiobj\tresult\tchanges\ttext\n")
        for step in range(steps):
            room = g.r16(0xADE96)
            near = [0, 3] + children(g, n, ptrs, types, room) + children(g, n, ptrs, types, 2)
            if step % 40 == 0 and step:            # the start region has no way out: jump to another room (the word of the current room only)
                room = rnd.choice(rooms)
                g.w16(0xADE96, room)
                f.write("0\ttele\t%d\t0\t1\t\t\n" % room)
                continue
            if rnd.random() < 0.45:
                exits = [d for d in range(1, 13) if room_exit(g, d, room)]
                vid, name, prep, nobj, d, i = 16, "go", "", 0, rnd.choice(exits or list(range(1, 13))), 0
            else:
                vid, name, prep, nobj = rnd.choice(verbs)
                d, i = rnd.choice(near), 0
                if nobj >= 2:
                    i = rnd.choice([o for o in near if o])
            print(step, room, vid, d, i, file=sys.stderr, flush=True)
            snap = g.snapshot()
            before = state(g, ptrs, types)
            try:
                if vid == 16:
                    g.w8(0xCD930, d)
                r = g.command(vid, 0 if vid == 16 else d, i)
                err = ""
            except Exception as e:
                r, err = -1, "ERR " + str(e)[:40]
            if err:
                g.restore(snap)
                g.text()
                continue
            after = state(g, ptrs, types)
            text = g.text().replace("\n", "\\n").replace("\t", " ")
            f.write("%d\t%s%s\t%d\t%d\t%d\t%s\t%s\n" % (vid, name, " " + prep if prep else "", d, i, r & 0xFFFFFFFF, diff(before, after), text))
    print("wrote", out_path)


if __name__ == "__main__":
    main()
