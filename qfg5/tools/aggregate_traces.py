#!/usr/bin/env python3
"""Aggregate ida/trace/Room*.txt (made by tools/trace_all.sh with build/roomtrace.exe) into docs/room_trace_calls.tsv.

One row per (class, vtable slot): how many calls were logged while room DLLs ran Constructor()/Init() against the mock
engine, in how many rooms, the distinct values seen for every argument position (first 6) and an example call.
Traces stop at the first mock-engine crash, so counts are lower bounds and biased to the start of Init()."""
import collections, glob, os, re
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rows = collections.OrderedDict()
ndll = 0; ndone = 0
pat = re.compile(r"^\s*(Game|QG\w+?)(?:#\d+)? ?\+0x([0-9A-F]+) (\w+)\((.*)\) -> 0x([0-9A-F]+)(?: \w+#\d+)?$")
for fn in sorted(glob.glob(os.path.join(root, "ida/trace/Room*.txt"))):
    ndll += 1
    room = os.path.basename(fn)[4:-4]
    txt = open(fn, errors="replace").read()
    ndone += "== Init done" in txt
    for l in txt.split("\n"):
        m = pat.match(l.rstrip())
        if not m: continue
        cls, off, name, args, ret = m.groups()
        k = (cls, int(off, 16), name)
        r = rows.setdefault(k, {"n": 0, "rooms": set(), "args": collections.defaultdict(collections.Counter), "ex": ""})
        r["n"] += 1; r["rooms"].add(room)
        a = [x.strip() for x in args.split(",")] if args.strip() else []
        for i, x in enumerate(a[:6]): r["args"][i][x] += 1
        if not r["ex"]: r["ex"] = "(%s) -> 0x%s" % (args, ret)
with open(os.path.join(root, "docs/room_trace_calls.tsv"), "w", newline="\n") as o:
    o.write("# Engine calls logged while %d room DLLs ran Constructor()+Init() against the mock engine (src/tools/roomtrace.cpp); %d reached the end of Init(),\n" % (ndll, ndone))
    o.write("# the rest stopped at the first missing mock field.  args: per argument position, up to 5 most common values (count).\n")
    o.write("class\tslot\tname\tcalls\trooms\targs\texample\n")
    for k in sorted(rows, key=lambda k: (k[0] != "Game", k[0], k[1])):
        r = rows[k]
        al = []
        for i in sorted(r["args"]):
            al.append("a%d: %s" % (i + 1, " ".join("%s(%d)" % (v, c) for v, c in r["args"][i].most_common(5))))
        o.write("%s\t0x%X\t%s\t%d\t%d\t%s\t%s\n" % (k[0], k[1], k[2], r["n"], len(r["rooms"]), " | ".join(al), r["ex"]))
print("%d rooms, %d complete, %d distinct (class,slot)" % (ndll, ndone, len(rows)))
