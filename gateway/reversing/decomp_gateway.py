"""
Runs Xanth's structured decompiler (xanth/reversing/scripts, used read-only, not copied) on Gateway's disassembly.

    python decomp_gateway.py Score_add Parser_perform      # decompile functions of gateway/gatemain.asm to stdout
    python decomp_gateway.py --asm ../../gateway2/homemain.asm Score_add   # Gateway II

The Xanth scripts hard-code their input as `lift_handlers.ASM`; this wrapper points it at Gateway's .asm before anything is loaded.
"""
import os
import sys

sys.dont_write_bytecode = True   # never leave .pyc files in the Xanth tree
HERE = os.path.dirname(os.path.abspath(__file__))
XANTH_SCRIPTS = os.path.normpath(os.path.join(HERE, "..", "..", "xanth", "reversing", "scripts"))
args = sys.argv[1:]
asm = os.path.join(HERE, "..", "gatemain.asm")
if args[:1] == ["--asm"]:
    asm, args = args[1], args[2:]
sys.path.insert(0, XANTH_SCRIPTS)
sys.argv = [sys.argv[0]]
import lift_handlers

lift_handlers.ASM = os.path.abspath(asm)
import decomp_gen
from decomp_emit import function_text

ctx = decomp_gen.Ctx()
for n in args:
    print(function_text(ctx, n))
    print()
