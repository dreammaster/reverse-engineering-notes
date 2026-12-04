#!/usr/bin/env python3
"""Summarise the 99 step types handled by QGScriptAtom_Execute (reads ida/QfG5.asm).
Writes docs/script_step_types.tsv: type<TAB>helper vtable slots (QGScript)<TAB>summary of what the case touches."""
import re, collections, subprocess, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from script_types import TYPES
here = os.path.dirname(os.path.abspath(__file__)); root = os.path.join(here, "..")
asm = open(os.path.join(root, "ida/QfG5.asm"), encoding="latin1").read().split("\n")
start = next(i for i, l in enumerate(asm) if re.match(r"QGScriptAtom_Execute\s+proc near", l))
end = next(i for i in range(start, len(asm)) if re.search(r"QGScriptAtom_Execute\s+endp", asm[i]))
body = asm[start:end]
cases = collections.OrderedDict(); cur = []
def expand(s):
    out = []
    for part in s.split(","):
        part = part.strip()
        m = re.match(r"(\d+)-(\d+)$", part)
        if m: out += list(range(int(m.group(1)), int(m.group(2)) + 1))
        elif part.isdigit(): out.append(int(part))
    return out
for l in body:
    m = re.search(r"jumptable \w+ cases? ([\d,\- ]+)", l)
    if m and not re.match(r"\s*j\w+\s", l):      # `jmp loc ; jumptable .. cases` is a jump TO a case, not its start
        cur = expand(m.group(1))
        for c in cur: cases.setdefault(c, [])
    if cur:
        for c in cur: cases[c].append(l)
# helper slots per type
steps = {}
out = subprocess.run([sys.executable, os.path.join(here, "script_steps.py")], cwd=root, capture_output=True, text=True).stdout
for l in out.splitlines():
    m = re.match(r"([0-9a-f]{3}) \S+\s+type=(\w+)", l)
    if m:
        t = m.group(2); t = int(t[:-1], 16) if t.endswith("h") else int(t)
        steps.setdefault(t, []).append("0x" + m.group(1))
with open(os.path.join(root, "docs/script_step_types.tsv"), "w", newline="\n") as o:
    o.write("# QGScriptAtom_Execute (0x4B9910) switch: step type -> QGScript helper slots that create it, and what the case touches\n")
    o.write("# (calls = direct callees, vcalls = indirect calls through [reg+off], g = globals, f = fields of [esi+x] i.e. the atom, strings)\n")
    o.write("type\tname\thelpers\tsummary\n")
    for t in range(0x63):
        ls = cases.get(t, [])
        calls = []; vc = []; g = []; strs = []; fl = []
        for l in ls:
            code = l.split(";")[0]
            m = re.search(r"call\s+(\w+)$", code.strip())
            if m and m.group(1) not in calls: calls.append(m.group(1))
            m = re.search(r"call\s+dword ptr \[\w+\+(\w+)h?\]", code)
            if m: vc.append("+" + m.group(1))
            for m in re.finditer(r"\b(g_\w+)", code):
                if m.group(1) not in g: g.append(m.group(1))
            m = re.search(r"offset (a\w+)", code)
            if m and m.group(1) not in strs: strs.append(m.group(1))
            for m in re.finditer(r"\[esi\+(\w+)h\]", code):
                f = "+" + m.group(1)
                if f not in fl: fl.append(f)
        summ = []
        if calls: summ.append("calls=" + ",".join(calls[:6]))
        if vc: summ.append("vcalls=" + ",".join(vc[:6]))
        if g: summ.append("g=" + ",".join(g[:4]))
        if strs: summ.append("str=" + ",".join(strs[:2]))
        if fl: summ.append("f=" + ",".join(fl[:8]))
        summ.append("lines=%d" % len(ls))
        o.write("0x%02X\t%s\t%s\t%s\n" % (t, TYPES[t][0] if t in TYPES else "-", " ".join(steps.get(t, [])) or "-",
                                          (TYPES[t][1] + " | " if t in TYPES else "") + " ".join(summ)))
print("ok")
