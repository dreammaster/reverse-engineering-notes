#!/usr/bin/env python3
"""QGScript (vtable 0x50F0E0) typed step helpers: for every vtable slot that is a thunk onto slot +0x3C (AddStep),
print slot, step type constant and the number of caller arguments.  Reads ida/QfG5.asm (no IDA needed)."""
import re, struct, sys, collections
asm = open("ida/QfG5.asm", encoding="latin1").read().split("\n")
# vtable words from .rdata lines: "off_50F0E0 dd offset sub_xxx" style
vt = {}
start = next(i for i, l in enumerate(asm) if (l.startswith("off_50F0E0") or l.startswith("QGScript_vtbl")))
n = 0
for l in asm[start:]:
    if l.strip().startswith(";"): continue
    mm = re.search(r"dd offset (\w+)", l)
    if not mm or n >= 135: break
    vt[0x50F0E0 + 4 * n] = re.sub(r"^(loc|off)_", "sub_", mm.group(1)); n += 1
funcs = {}
name = None
for i, l in enumerate(asm):
    m = re.match(r"(\w+)\s+proc near", l)
    if m: name = m.group(1); funcs[name] = []; continue
    if name: funcs[name].append(l)
    if re.search(r"\s+endp", l): name = None
for a in sorted(vt):
    f = funcs.get(vt[a])
    if not f: print("%03x %s ?" % (a - 0x50F0E0, vt[a])); continue
    body = [x.split(";")[0].strip() for x in f]
    body = [b for b in body if b]
    pushes = []
    for b in body:
        if b.startswith("push"):
            pushes.append(b.split(None, 1)[1].strip())
        if re.match(r"call\s+dword ptr \[eax\+3Ch\]", b):
            args = pushes[-8:][::-1]
            nargs = len([x for x in body if re.match(r"arg_\w+\s*=", x)])
            print("%03x %-12s type=%-6s args=%d  %s" % (a - 0x50F0E0, vt[a], args[2] if len(args) > 2 else "?", nargs, args))
            break
    else:
        print("%03x %-12s (impl) size=%d" % (a - 0x50F0E0, vt[a], len(body)))
