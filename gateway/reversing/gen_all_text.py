"""Writes the decompiled text of every function that decompiles (Gateway, or --asm file) to one file for survey purposes: gen_all_text.py out.txt"""
import os
import re
import sys

import gw_decomp_setup as G

args = sys.argv[1:]
asm = os.path.join(G.HERE, "..", "gatemain.asm")
if args[:1] == ["--asm"]:
    asm, args = args[1], args[2:]
G.set_asm(asm)
sys.argv = [sys.argv[0]]
import decomp_gen
from decomp_emit import function_text

names = re.findall(r"^(\S+)\s+proc (?:near|far)", open(G.lift_handlers.ASM, encoding="utf-8", errors="replace").read(), re.M)
ctx = decomp_gen.Ctx()
with open(args[0], "w") as out:
    for n in names:
        try:
            out.write(function_text(ctx, n) + "\n\n")
        except BaseException:
            pass
