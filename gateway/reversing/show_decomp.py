"""Decompiles the named functions of gatemain.asm: try_decomp.py reports whether they decompile, show_decomp.py prints the decompiler's text. Usage: python show_decomp.py name..."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gw_decomp_setup as G
names = sys.argv[1:]
G.set_asm(os.path.join(G.HERE, "..", "gatemain.asm"))
sys.argv = [sys.argv[0]]
import decomp_gen
from decomp_emit import function_text
ctx = decomp_gen.Ctx()
for n in names:
    print(function_text(ctx, n))
