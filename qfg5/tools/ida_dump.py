# Dump strings (with xrefs) and named functions to a directory given as env QFG5_OUT
import os, idc, idautils, ida_funcs, ida_bytes, ida_auto, ida_nalt, ida_name
ida_auto.auto_wait()
out = os.environ.get("QFG5_OUT", ".")
sc = idautils.Strings()
sc.setup(strtypes=[ida_nalt.STRTYPE_C], minlen=4)
with open(os.path.join(out, "strings.txt"), "w", encoding="utf-8", errors="replace") as f:
    for s in sc:
        xr = [x.frm for x in idautils.XrefsTo(s.ea)]
        fn = ""
        if xr:
            fo = ida_funcs.get_func(xr[0])
            fn = ida_name.get_name(fo.start_ea) if fo else ""
        f.write("%08x\t%s\t%s\t%s\n" % (s.ea, ",".join("%x" % x for x in xr[:4]), fn, str(s).replace("\n","\n")))
with open(os.path.join(out, "funcs.txt"), "w") as f:
    for ea in idautils.Functions():
        fn = ida_funcs.get_func(ea)
        f.write("%08x\t%d\t%s\n" % (ea, fn.end_ea - ea, ida_name.get_name(ea)))
idc.qexit(0)
