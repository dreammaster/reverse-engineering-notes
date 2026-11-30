"""
Applies names_from_gateway.tsv (function names carried over from gatemain.idb by BinDiff matching, similarity/confidence filtered when the
file was generated) to homemain.idb. Only renames functions that still have an auto name (sub_XXXXX). DRY_RUN starts True; flip with the Edit tool.

    .\run_ida_script.ps1 -Idb C:\dev\legend\gateway2\homemain.idb -ScriptName C:\dev\legend\gateway2\ida_scripts\apply_names_from_gateway.py [-NoExport]
"""
import os

import idc

DRY_RUN = False
TSV = os.path.join(os.path.dirname(os.path.abspath(__file__)), "names_from_gateway.tsv")

ok = skipped = failed = 0
for line in open(TSV):
    if line.startswith("#") or not line.strip():
        continue
    p = line.rstrip("\n").split("\t")
    ea, name = int(p[0], 16), p[1]
    cur = idc.get_name(ea)
    if not cur.startswith("sub_"):
        skipped += 1
        continue
    if DRY_RUN:
        ok += 1
        continue
    if idc.set_name(ea, name, idc.SN_CHECK | idc.SN_NOWARN):
        ok += 1
    else:
        failed += 1
        print("failed: %#x %s -> %s" % (ea, cur, name))
print("DRY_RUN=%s: %d renamed (or would be), %d already named, %d failed" % (DRY_RUN, ok, skipped, failed))
