"""
Applies data_names_from_gateway.tsv (global variable names carried over from gatemain.idb through instruction-level matching of BinDiff-matched
functions) to homemain.idb. Only touches addresses that still have an auto name. DRY_RUN starts True; flip with the Edit tool.
"""
import os

import ida_bytes
import idc

DRY_RUN = False
TSV = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data_names_from_gateway.tsv")
ok = skipped = failed = 0
for line in open(TSV):
    if line.startswith("#") or not line.strip():
        continue
    ea, name = line.rstrip("\n").split("\t")
    ea = int(ea, 16)
    if ida_bytes.has_user_name(ida_bytes.get_flags(ea)):
        skipped += 1
        continue
    if DRY_RUN:
        ok += 1
    elif idc.set_name(ea, name, idc.SN_CHECK | idc.SN_NOWARN):
        ok += 1
    else:
        failed += 1
        print("failed %#x -> %s" % (ea, name))
print("DRY_RUN=%s: %d renamed (or would be), %d already named, %d failed" % (DRY_RUN, ok, skipped, failed))
