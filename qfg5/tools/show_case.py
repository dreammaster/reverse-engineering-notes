#!/usr/bin/env python3
"""python tools/show_case.py <function> <case...>  - print the code of switch cases (comments stripped, pushes kept)"""
import re, sys, os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
fn = sys.argv[1]
asm = open(os.path.join(root, "ida/QfG5.asm"), encoding="latin1").read().split("\n")
s = next(i for i, l in enumerate(asm) if re.match(re.escape(fn) + r"\s+proc near", l))
e = next(i for i in range(s, len(asm)) if re.search(re.escape(fn) + r"\s+endp", asm[i]))
def expand(t):
    o = []
    for p in t.split(","):
        m = re.match(r"(\d+)-(\d+)$", p.strip())
        if m: o += range(int(m.group(1)), int(m.group(2)) + 1)
        elif p.strip().isdigit(): o.append(int(p))
    return o
cases = {}; cur = []
for l in asm[s:e]:
    m = re.search(r"jumptable \w+ cases? ([\d,\- ]+)", l)
    if m and not re.match(r"\s*j\w+\s", l): cur = expand(m.group(1)); [cases.setdefault(c, []) for c in cur]
    if cur:
        for c in cur: cases[c].append(l)
for a in sys.argv[2:]:
    t = int(a, 0); print("=== 0x%X" % t)
    for l in cases.get(t, []):
        c = re.sub(r"\s+", " ", l.split(";")[0]).strip()
        if c: print("  " + c)
