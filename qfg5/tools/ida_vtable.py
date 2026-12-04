# Dump a vtable: env QFG5_VT=hex address, QFG5_OUT=dir (writes vtable_<addr>.txt).
# For each slot: index, byte offset, target, function size, referenced strings, direct callees.
import os, idc, idautils, ida_funcs, ida_bytes, ida_auto, ida_name, ida_segment
ida_auto.auto_wait()
va = int(os.environ["QFG5_VT"], 16)
out = os.environ.get("QFG5_OUT", ".")
text = ida_segment.get_segm_by_name(".text")
lines = []
i = 0
while True:
    ea = va + 4 * i
    t = ida_bytes.get_dword(ea)
    f = ida_funcs.get_func(t)
    if not (text.start_ea <= t < text.end_ea):
        break
    if not f:
        ida_funcs.add_func(t)
        f = ida_funcs.get_func(t)
    if not f:
        break
    if i > 0 and any(True for _ in idautils.XrefsTo(ea, 0)):
        break
    strs, calls, gl = [], [], []
    for h in idautils.FuncItems(f.start_ea):
        for x in idautils.DataRefsFrom(h):
            nm = ida_name.get_name(x)
            if nm.startswith('g_') and nm not in gl:
                gl.append(nm)
            s = idc.get_strlit_contents(x)
            if s and len(s) > 3:
                strs.append(s.decode("latin1")[:40])
        for x in idautils.CodeRefsFrom(h, 0):
            if idc.print_insn_mnem(h) == "call" and x != t:
                calls.append(ida_name.get_name(x))
    lines.append("%2d +%03x %08x %-28s size=%-5d%s strs=%s globals=%s calls=%s" % (i, 4 * i, t, ida_name.get_name(t), f.end_ea - f.start_ea, '' if f.start_ea == t else ' (inside %x)' % f.start_ea, strs[:2], gl[:4], calls[:5]))
    i += 1
open(os.path.join(out, "vtable_%x.txt" % va), "w").write("\n".join(lines) + "\n")
idc.qexit(0)
