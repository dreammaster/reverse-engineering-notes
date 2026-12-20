"""Prints, for each address in the list below (or the XREF_ADDRS of build/tww/xrefs_in.txt), the code that refers to it and the function around it."""
import idautils
import idc
import ida_funcs

ADDRS = [int(w, 16) for w in open(r"C:\dev\visionnaire\build\tww\xrefs_in.txt").read().split()]

with open(r"C:\dev\visionnaire\build\tww\xrefs_out.txt", "w") as out:
    for addr in ADDRS:
        out.write("== 0x%x %s\n" % (addr, idc.get_strlit_contents(addr) or b""))

        for ref in [x.frm for x in idautils.XrefsTo(addr)]:
            func = ida_funcs.get_func(ref)
            out.write("   from 0x%x in %s\n" % (ref, "func 0x%x-0x%x" % (func.start_ea, func.end_ea) if func else "no function"))
print("xrefs done")
