#!/usr/bin/env python3
"""Compares the OnCreate / OnInit callbacks of an engine tree with the ones of an IDA listing: for each TT*/TS* class, the ids of the
fields they set (`mov esi, <id>` before the SetValue / SetLink / SetLinks calls) against the `k...` names of the same function in the tree's
vstables/recordCallbacks*.cpp.

Usage: python tools/cmp_callbacks53.py <listing.asm> <tree dir>
"""
import re
import sys


def asm_functions(path):
    funcs = {}
    cur = None
    ids = []

    with open(path, encoding="utf-8", errors="replace") as stream:
        for line in stream:
            m = re.match(r"^(_ZN\d+(?:TT|TS)\w+?(8OnCreate|6OnInit)EP17TVisionaireObject) proc near", line)

            if m:
                cur = m.group(1)
                ids = []
                continue

            if cur is None:
                continue

            if re.match(r"^\S+ endp", line):
                funcs[cur] = ids
                cur = None
                continue

            m = re.match(r"^\s+mov\s+esi, (-?[0-9A-F]+)h?\b", line)

            if m and "offset" not in line:
                text = m.group(1)
                value = int(text, 16) if line.split(",")[1].strip().split()[0].endswith("h") else int(text)

                if value >= 100:
                    ids.append(value)

    return funcs


def main():
    asm, tree = sys.argv[1:3]
    ids = {}

    with open(tree + "/vstables/fieldIds.h", encoding="utf-8") as stream:
        for line in stream:
            m = re.match(r"\s*(k\w+) = 0x([0-9A-Fa-f]+),", line)

            if m:
                ids[m.group(1)] = int(m.group(2), 16)

    source = ""

    for name in ("recordCallbacks.cpp", "recordCallbacksManual.cpp"):
        with open(tree + "/vstables/" + name, encoding="utf-8") as stream:
            source += stream.read()

    mine = {}

    for m in re.finditer(r"^void (TT\w+|TS\w+)::(OnCreate|OnInit)\(TVisionaireObject \*\w*\) \{\n(.*?)^\}", source, re.S | re.M):
        mine[(m.group(1), m.group(2))] = [ids[k] for k in re.findall(r"\b(k[A-Z]\w*)\b", m.group(3)) if k in ids]

    theirs = {}

    for name, values in asm_functions(asm).items():
        m = re.match(r"_ZN(\d+)(\w+)", name)
        cls = m.group(2)[:int(m.group(1))]
        theirs[(cls, "OnCreate" if "8OnCreate" in name else "OnInit")] = values

    for key in sorted(set(mine) | set(theirs)):
        a, b = sorted(set(mine.get(key, []))), sorted(set(theirs.get(key, [])))

        if a != b:
            print(key, "tree only:", [i for i in a if i not in b], "listing only:", [i for i in b if i not in a])


main()
