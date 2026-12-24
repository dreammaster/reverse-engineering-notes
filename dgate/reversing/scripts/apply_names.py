"""
Applies reversing/analysis/names_<database>.tsv to the open IDB. Only replaces
automatic sub_ names, so it can be repeated and never undoes manual work.

    bash reversing/scripts/apply_to_idb.sh Dgate.idb reversing/scripts/apply_names.py
"""
import os

import ida_funcs
import ida_kernwin
import ida_nalt
import idc

stem = os.path.splitext(ida_nalt.get_root_filename())[0]
renamed = kept = failed = 0
for line in open("reversing/analysis/names_%s.tsv" % stem).read().splitlines()[1:]:
    addr, name = line.split("\t")[:2]
    ea = int(addr, 16)
    f = ida_funcs.get_func(ea)
    if not f or f.start_ea != ea:
        print("WARN no function at %s for %s" % (addr, name))
        failed += 1
    elif not idc.get_func_name(ea).startswith("sub_"):
        kept += 1
    elif idc.set_name(ea, name, idc.SN_NOCHECK | idc.SN_NOWARN):
        renamed += 1
    else:
        print("WARN cannot name %s %s" % (addr, name))
        failed += 1
print("%s: renamed %d, already named %d, failed %d" % (stem, renamed, kept, failed))
idc.save_database(idc.get_idb_path(), 0)
if not ida_kernwin.is_idaq():
    idc.qexit(0)
