# Map per-class heaps: find calls to Heap_ctor (name set by annotations) and recover
# (heap object address, class name string, size).  Writes $QFG5_OUT/heaps.tsv
import os, idc, idautils, ida_funcs, ida_auto, ida_ua, ida_name, idaapi
ida_auto.auto_wait()
out = os.environ.get("QFG5_OUT", ".")
ctor = idc.get_name_ea_simple("Heap_ctor")
rows = []
for x in idautils.CodeRefsTo(ctor, 0):
    # walk back up to 12 instructions collecting: push offset <str>, push imm size, mov ecx, offset heap
    ea = x; name = size = heap = None; pushes = []
    for _ in range(12):
        ea = idc.prev_head(ea)
        m = idc.print_insn_mnem(ea)
        if m == "push" and idc.get_operand_type(ea, 0) == idc.o_imm:
            v = idc.get_operand_value(ea, 0)
            s = idc.get_strlit_contents(v)
            if s and name is None and 2 < len(s) < 40:
                name = s.decode("latin1")
            elif size is None and v >= 0x100 and not s:
                size = v
        if m == "mov" and idc.print_operand(ea, 0) == "ecx" and idc.get_operand_type(ea, 1) == idc.o_imm:
            heap = idc.get_operand_value(ea, 1)
        if m == "lea" and idc.print_operand(ea, 0) == "ecx":
            pass
    f = ida_funcs.get_func(x)
    rows.append((heap or 0, name or "?", size or 0, f.start_ea if f else 0))
with open(os.path.join(out, "heaps.tsv"), "w") as f:
    for r in sorted(rows):
        f.write("%08x\t%s\t%d\t%08x\n" % r)
print("heaps", len(rows))
idc.qexit(0)
