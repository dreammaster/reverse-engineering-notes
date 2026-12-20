"""
get_room_pic_id (0x1D324) for every room, answered by the original under unicorn (start state, the room variable set):
    python room_pic_gen.py OUT.tsv      columns: room, picture id (file << 8 | entry; 0x32 = none)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from retail_game import Game, ROOT   # noqa: E402

g = Game(os.path.join(ROOT, "game", "SHANNARA.EXE"), os.path.join(ROOT, "game", "SHANSTR.DAT"))
addr = g.byname["get_room_pic_id"]
snap = g.snapshot()
with open(sys.argv[1], "w") as f:
    for room in range(1, 745):
        g.restore(snap)
        g.w16(0xADE96, room)
        try:
            f.write("%d\t%d\n" % (room, g.call(addr, eax=room) & 0xFFFFFFFF))
        except Exception:
            f.write("%d\tERR\n" % room)
