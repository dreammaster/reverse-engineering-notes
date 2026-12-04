#!/usr/bin/env python3
"""Aggregate ou_*.tsv (tools/ida_obj_uses.py via survey_rooms.py) into docs/room_object_usage.tsv:
for every object a room obtains from a QGGame slot ('R2C' = result of game->vtbl[0x2C]) the vtable slots it calls and
fields it touches.   python tools/aggregate_object_survey.py <survey dir>"""
import collections, glob, os, sys
survey = sys.argv[1]
docs = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs")
CLS = {"R2C": "QGScript", "R30": "QGScript", "R34": "QGScript", "RB4": "QGSound", "RBC": "QGSound(GetSound)", "R11C": "QGMessageTree",
       "R4": "FindObject() result", "RD8": "QGCharacter", "RD4": "QGCharacter", "RDC": "QGCharacter", "R0": "?"}
c = collections.Counter(); d = collections.defaultdict(set)
for fn in sorted(glob.glob(os.path.join(survey, "ou_*.tsv"))):
    for l in open(fn):
        if l.startswith("#"): continue
        p = l.rstrip("\n").split("\t")
        if len(p) != 5: continue
        dll, kind, path, disp, n = p
        k = (path, kind, int(disp, 16)); c[k] += int(n); d[k].add(dll)
tot = collections.Counter()
for (path, kind, disp), n in c.items(): tot[path] += n
with open(os.path.join(docs, "room_object_usage.tsv"), "w", newline="\n") as o:
    o.write("# Objects returned to rooms by QGGame slots (path R<slot>; 'R2C+10' = object stored at field +0x10 of it), what rooms call on them.\n")
    o.write("# kind vcall = call [vtable+off]; field = [obj+off] read/write (off 0 = vtable load). Counts are lower bounds (linear scan).\n")
    o.write("path\tclass\tkind\toffset\tuses\tdlls\n")
    for path, _ in tot.most_common():
        if tot[path] < 5: continue
        for (pa, kind, disp), n in sorted(c.items(), key=lambda kv: -kv[1]):
            if pa == path and n >= 2:
                o.write("%s\t%s\t%s\t0x%X\t%d\t%d\n" % (path, CLS.get(path.split("+")[0], "?"), kind, disp & 0xFFFFFFFF, n, len(d[(pa, kind, disp)])))
print("ok")
