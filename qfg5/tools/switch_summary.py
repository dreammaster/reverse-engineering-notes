#!/usr/bin/env python3
"""Summarise the cases of a switch function in ida/QfG5.asm.
  python tools/switch_summary.py <function> <case offset> [out.tsv]
case offset is added to the case numbers (the `lea eax,[ebp-100h]` bias).  For each case: fields of [esi+x] touched,
direct callees, indirect calls, globals, immediates pushed.  Lines of the shared tail after `jmp loc_` are not followed."""
import re, sys, os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
fn = sys.argv[1]; bias = int(sys.argv[2], 0)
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
out = []
for c in sorted(cases):
    calls, vc, gl, fl, imm = [], [], [], [], []
    for l in cases[c]:
        code = l.split(";")[0]
        m = re.search(r"call\s+(\w+)\s*$", code.strip())
        if m and m.group(1) not in calls: calls.append(m.group(1))
        m = re.search(r"call\s+dword ptr \[\w+\+(\w+)h?\]", code)
        if m: vc.append("+" + m.group(1))
        for m in re.finditer(r"\b(g_\w+)", code):
            if m.group(1) not in gl: gl.append(m.group(1))
        for m in re.finditer(r"\[esi\+(\w+)h\]", code):
            f = "+" + m.group(1)
            if f not in fl: fl.append(f)
        m = re.match(r"\s*push\s+([0-9A-F]+h|\d+)\s*$", code)
        if m: imm.append(m.group(1))
    parts = []
    if calls: parts.append("calls=" + ",".join(calls[:6]))
    if vc: parts.append("vcalls=" + ",".join(vc[:6]))
    if gl: parts.append("g=" + ",".join(gl[:4]))
    if fl: parts.append("this=" + ",".join(fl[:8]))
    if imm: parts.append("push=" + ",".join(imm[:5]))
    out.append("0x%03X\t%s" % (c + bias, " ".join(parts) + " lines=%d" % len(cases[c])))
text = "\n".join(out)
if len(sys.argv) > 3: open(sys.argv[3], "w", newline="\n").write("# %s switch summary (case\tsummary)\n" % fn + text + "\n")
print(text)
