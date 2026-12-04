#!/usr/bin/env python3
"""Aggregate the per-DLL survey files made by ida_engine_uses.py (eu_*.tsv) and ida_room_vtable.py (rv_*.tsv).

  python tools/aggregate_room_survey.py <survey dir>

Writes (committed, human-readable):
  docs/room_slot_usage.tsv   QGGame vtable slots called by room DLLs: offset, total call sites, number of DLLs
  docs/room_field_usage.tsv  QGGame fields read/written by room DLLs: offset, accesses, DLLs
  docs/room_vtables.tsv      per room DLL: room object vtable slots that are real methods (vs. empty stubs)

How the survey works: in every room DLL the engine pointer passed to Constructor(QGGame *) is stored in a global; the
script follows that global through ~24 instructions of every load and records `[engine+disp]` accesses and
`call [vtable+disp]` calls (a vtable load `mov edx,[ecx]` is followed through registers).  It is a linear scan, so it
undercounts (indirect uses through the room object's own fields are not seen).
"""
import collections, glob, os, sys

survey = sys.argv[1]
docs = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs")

sub = collections.Counter(); subd = collections.defaultdict(set)   # second level: paths E+nn
vc = collections.Counter(); fc = collections.Counter()
vd = collections.defaultdict(set); fd = collections.defaultdict(set)
noglobal = []
ndll = 0
for fn in sorted(glob.glob(os.path.join(survey, "eu_*.tsv"))):
    ndll += 1
    for l in open(fn):
        if l.startswith("#"):
            if "global=?" in l:
                noglobal.append(l.split()[1])
            continue
        p = l.rstrip("\n").split("\t")
        if len(p) == 5 and p[2].startswith("E+") and p[2].count("+") == 1:
            sub[(p[2], p[1], int(p[3], 16))] += int(p[4]); subd[(p[2], p[1], int(p[3], 16))].add(p[0])
        if len(p) != 5 or p[2] != "E":
            continue
        dll, kind, path, disp, n = p
        key = int(disp, 16)
        if kind == "vcall":
            vc[key] += int(n); vd[key].add(dll)
        else:
            fc[key] += int(n); fd[key].add(dll)

with open(os.path.join(docs, "room_slot_usage.tsv"), "w", newline="\n") as o:
    o.write("# QGGame vtable slots called from %d room DLLs (%d without a detected engine global: %s)\n" % (ndll, len(noglobal), " ".join(noglobal) or "none"))
    o.write("offset\tcall_sites\tdlls\n")
    for k in sorted(vc, key=lambda k: -vc[k]):
        o.write("0x%03X\t%d\t%d\n" % (k, vc[k], len(vd[k])))
with open(os.path.join(docs, "room_field_usage.tsv"), "w", newline="\n") as o:
    o.write("offset\taccesses\tdlls\n")
    for k in sorted(fc, key=lambda k: -fc[k]):
        o.write("0x%03X\t%d\t%d\n" % (k, fc[k], len(fd[k])))

with open(os.path.join(docs, "room_engine_subobjects.tsv"), "w", newline="\n") as o:
    o.write("# what rooms do with objects held in QGGame fields (path E+80 = *(game+0x80)): vtable slots called / fields touched\n")
    o.write("path\tkind\toffset\tuses\tdlls\n")
    for k in sorted(sub, key=lambda k: (k[0], -sub[k])):
        if sub[k] >= 2:
            o.write("%s\t%s\t0x%X\t%d\t%d\n" % (k[0], k[1], k[2], sub[k], len(subd[k])))

rv = {}
for fn in sorted(glob.glob(os.path.join(survey, "rv_*.tsv"))):
    for l in open(fn):
        if l.startswith("#"):
            head = l.split()
            name = head[1]
            rv[name] = {"slots": []}
            continue
        p = l.rstrip("\n").split("\t")
        if len(p) == 7:
            rv[p[0]]["slots"].append((int(p[3]), int(p[5]), int(p[6])))
if rv:   # only rewrite when rv_*.tsv files (ida_room_vtable.py) are present
  with open(os.path.join(docs, "room_vtables.tsv"), "w", newline="\n") as o:
      o.write("# room object vtable per DLL: 'R' = method body, '.' = empty stub (retn); slot 0 (destructor) is part of a larger function\n")
      o.write("dll\tslots\tpattern\n")
      for name in sorted(rv):
          s = sorted(rv[name]["slots"])
          pat = "".join("." if nop else "R" for _, _, nop in s)
          o.write("%s\t%d\t%s\n" % (name, len(s), pat or "?"))
print("%d eu files, %d rv files, %d vcall slots, %d fields" % (ndll, len(rv), len(vc), len(fc)))
