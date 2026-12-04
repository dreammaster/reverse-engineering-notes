# Run on a room DLL: find the vtable of the room object returned by Constructor and describe each slot.
# Appends to $QFG5_OUT/room_vtables.tsv:  dll <tab> objsize <tab> vtable <tab> slot <tab> target <tab> size <tab> nop
import os, idc, idautils, idaapi, ida_auto, ida_ua, ida_funcs, ida_bytes, ida_segment
ida_auto.auto_wait()
out = os.environ.get("QFG5_OUT", ".")
dll = os.path.basename(idc.get_input_file_path())
ctor = None
for idx, ordn, ea, name in idautils.Entries():
    if name == "Constructor":
        ctor = ea
objsize = 0
callees = []
if ctor:
    for h in idautils.FuncItems(ctor):
        if idc.print_insn_mnem(h) == "push" and idc.get_operand_type(h, 0) == idc.o_imm and not objsize:
            v = idc.get_operand_value(h, 0)
            if 0x20 <= v <= 0x2000:
                objsize = v
        if idc.print_insn_mnem(h) == "call":
            for x in idautils.CodeRefsFrom(h, 0):
                callees.append(x)
text = ida_segment.get_segm_by_name(".text")
vt = None
for c in callees:
    f = ida_funcs.get_func(c)
    if not f:
        continue
    n = 0
    for h in idautils.FuncItems(f.start_ea):
        n += 1
        if n > 40:
            break
        if idc.print_insn_mnem(h) == "mov" and idc.get_operand_type(h, 1) == idc.o_imm and                 (idc.get_operand_type(h, 0) == idc.o_phrase or (idc.get_operand_type(h, 0) == idc.o_displ and idc.get_operand_value(h, 0) == 0)):
            v = idc.get_operand_value(h, 1)
            t = ida_bytes.get_dword(v) if ida_bytes.is_loaded(v) else 0
            if text.start_ea <= t < text.end_ea:
                vt = v
                break
    if vt:
        break
rows = []
if vt:
    i = 0
    while True:
        ea = vt + 4 * i
        t = ida_bytes.get_dword(ea)
        if not (text.start_ea <= t < text.end_ea) or (i > 0 and any(True for _ in idautils.XrefsTo(ea, 0))):
            break
        f = ida_funcs.get_func(t)
        size = (f.end_ea - f.start_ea) if f else 0
        rows.append((i, t, size, 1 if size <= 4 else 0))
        i += 1
with open(os.path.join(out, "rv_" + dll + ".tsv"), "w") as o:
    o.write("# %s ctor=%x objsize=%x vt=%x slots=%d\n" % (dll, ctor or 0, objsize, vt or 0, len(rows)))
    for i, t, size, nop in rows:
        o.write("%s\t%x\t%x\t%d\t%x\t%d\t%d\n" % (dll, objsize, vt, i, t, size, nop))
idc.qexit(0)
