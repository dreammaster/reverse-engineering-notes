"""
Runs Xanth's structured decompiler (xanth/reversing/scripts, used read-only, not copied) on Gateway's disassembly.

    python decomp_gateway.py Score_add Parser_perform      # decompile functions of gateway/gatemain.asm to stdout
    python decomp_gateway.py --asm ../../gateway2/homemain.asm Score_add   # Gateway II
"""
import os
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

ctx = decomp_gen.Ctx()
for n in args:
    print(function_text(ctx, n))
    print()
