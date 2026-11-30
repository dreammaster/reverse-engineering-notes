"""
Survey: tries to decompile every function of a Gateway disassembly with Xanth's decompiler (see decomp_gateway.py) and reports how many
succeed, how many contain gotos, and why the rest fail.

    python survey_decompile.py [--asm ../../gateway2/homemain.asm] [out.tsv]
"""
import collections
import os
import re
import sys
import time

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[1:]
asm = os.path.join(HERE, "..", "gatemain.asm")
if args[:1] == ["--asm"]:
    asm, args = args[1], args[2:]
outp = args[0] if args else "survey_out.tsv"
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "xanth", "reversing", "scripts")))
sys.argv = [sys.argv[0]]
import lift_handlers

lift_handlers.ASM = os.path.abspath(asm)
import decomp_gen
from decomp_emit import function_text

names = re.findall(r"^(\S+)\s+proc (?:near|far)", open(lift_handlers.ASM, encoding="utf-8", errors="replace").read(), re.M)
ctx = decomp_gen.Ctx()
ok = gotos = 0
bad = collections.Counter()
t0 = time.time()
with open(outp, "w") as out:
    for n in names:
        try:
            txt = function_text(ctx, n)
            ok += 1
            g = txt.count("goto ")
            gotos += 1 if g else 0
            out.write("OK\t%s\t%d\n" % (n, g))
        except BaseException as e:
            msg = str(e).split("\n")[0][:80]
            bad[re.sub(r"\(.*", "", msg).strip()] += 1
            out.write("BAD\t%s\t%s\n" % (n, msg))
print("%d functions, %d decompile (%d of them with gotos), %.0fs" % (len(names), ok, gotos, time.time() - t0))
for k, v in bad.most_common(12):
    print("%5d  %s" % (v, k))
