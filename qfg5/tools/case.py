#!/usr/bin/env python3
"""Print the body of one or more step-type cases of QGScriptAtom_Execute (comments stripped).  python tools/case.py 0x31 0x32"""
import re, sys, os, subprocess
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
asm = open(os.path.join(root, "ida/QfG5.asm"), encoding="latin1").read().split("\n")
s = next(i for i, l in enumerate(asm) if re.match(r"QGScriptAtom_Execute\s+proc near", l))
e = next(i for i in range(s, len(asm)) if re.search(r"QGScriptAtom_Execute\s+endp", asm[i]))
body = asm[s:e]
def expand(t):
    o = []
    for p in t.split(","):
        m = re.match(r"(\d+)-(\d+)$", p.strip())
        if m: o += range(int(m.group(1)), int(m.group(2)) + 1)
        elif p.strip().isdigit(): o.append(int(p))
    return o
cases = {}; cur = []
for l in body:
    m = re.search(r"jumptable \w+ cases? ([\d,\- ]+)", l)
    if m and not re.match(r"\s*j\w+\s", l): cur = expand(m.group(1)); [cases.setdefault(c, []) for c in cur]
    if cur:
        for c in cur: cases[c].append(l)
for a in sys.argv[1:]:
    t = int(a, 0)
    print("=== 0x%02X" % t)
    for l in cases.get(t, []):
        c = l.split(";")[0].rstrip()
        if c.strip(): print(c.replace("                ", "  "))
