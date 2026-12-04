"""
Writes pops.inc: for every procedure of the disassembly that returns with `ret N` / `retf N` (the callee removes N bytes of arguments), its linear address and N.
The interpreter (cpu86.cpp) needs it when it hands a call to C++ (a generated or host function): the callee would have removed the arguments.

    python gen_pops.py OUT_DIR [asm] [symbols dir]
"""
import os
import re
import sys

NL = chr(10)
TAB = chr(9)


def number(t):
    t = t.strip()
    if t.lower().endswith("h"):
        return int(t[:-1], 16)
    return int(t, 10)


def pops(asm, symdir):
    symbols = {}
    for line in open(os.path.join(symdir, "symbols.tsv")):
        n, ea, size, kind = line.rstrip(NL).split(TAB)
        symbols[n] = int(ea, 16)
    out = {}
    cur = None
    proc_re = re.compile(r"^(\S+)\s+proc (?:near|far)")
    end_re = re.compile(r"^(\S+)\s+endp")
    ret_re = re.compile(r"^\s+ret(?:f|n)?\s+([0-9A-Fa-f]+h?)\s*(?:;.*)?$")
    for line in open(asm, encoding="utf-8", errors="replace"):
        m = proc_re.match(line)
        if m:
            n = m.group(1)
            cur = None
            m2 = re.match(r"^sub_([0-9A-F]+)$", n)
            ea = symbols.get(n, int(m2.group(1), 16) if m2 else None)
            if ea is not None:
                cur = ea
            continue
        if cur is not None:
            if end_re.match(line):
                cur = None
                continue
            m = ret_re.match(line)
            if m:
                out[cur] = number(m.group(1))
    return out


def write(out_dir, asm, symdir):
    p = pops(asm, symdir)
    open(os.path.join(out_dir, "pops.inc"), "w").write(NL.join("{0x%X, %d}," % (ea, n) for ea, n in sorted(p.items())) + NL)
    return len(p)


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1]
    asm = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, "..", "gatemain.asm")
    syms = sys.argv[3] if len(sys.argv) > 3 else os.path.join(here, "..", "ida_scripts")
    print(write(out, asm, syms), "procedures pop their arguments")
