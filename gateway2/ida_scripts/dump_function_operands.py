"""
Dumps, for the functions listed in %TEMP%\gw_bindiff\pairs.tsv (column 1 = address in gatemain.idb, column 2 = address in homemain.idb), the
instruction mnemonics and the data-memory operands (user-named or not) so the two games' functions can be compared instruction by
instruction offline (transfer of global variable names). Output: %TEMP%\gw_bindiff\operands_<root filename>.json

    run_ida_script.ps1 -Idb <either idb> -ScriptName C:\dev\legend\gateway2\ida_scripts\dump_function_operands.py -NoExport
"""
import json
import os

import ida_bytes
import ida_funcs
import ida_segment
import idc
import idautils

D = os.path.join(os.environ["TEMP"], "gw_bindiff")
root = idc.get_root_filename().lower()
col = 0 if root.startswith("gatemain") else 1
res = {}
for line in open(os.path.join(D, "pairs.tsv")):
    p = line.split("\t")
    ea = int(p[col])
    f = ida_funcs.get_func(ea)
    if not f:
        continue
    ins = []
    for h in idautils.FuncItems(ea):
        mn = idc.print_insn_mnem(h)
        ops = []
        for tgt in idautils.DataRefsFrom(h):
            fl = ida_bytes.get_flags(tgt)
            ops.append([tgt, idc.get_name(tgt), 1 if ida_bytes.has_user_name(fl) else 0])
        ins.append([h, mn, ops])
    res[str(ea)] = ins
json.dump(res, open(os.path.join(D, "operands_%s.json" % ("gw1" if col == 0 else "gw2")), "w"))
print("dumped %d functions" % len(res))
