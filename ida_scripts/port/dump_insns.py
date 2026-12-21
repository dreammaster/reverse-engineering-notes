"""
Step 2 (run on the SOURCE database): dump the linear instruction list of every function,
[size, itype, direct-memory operands, 16-bit immediates] per instruction.

    writes  work/insns_src.json

Run with -NoExport.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *  # noqa: E402,F401,F403
import common as C  # noqa: E402

res = {}
for fea in idautils.Functions():
    f = ida_funcs.get_func(fea)
    ea = fea
    lst = []
    while ea < f.end_ea and len(lst) < 4000:
        insn = ida_ua.insn_t()
        n = ida_ua.decode_insn(insn, ea)
        if n == 0:
            break
        lst.append([n, insn.itype, C.mem_operands(insn, ea), C.imm_operands(insn)])
        ea += n
    res[fea] = lst
json.dump(res, open(C.wpath("insns_src.json"), "w"))
print("functions", len(res))
