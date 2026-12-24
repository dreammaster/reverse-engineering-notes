"""
Lists everything suspicious about code recognition in the open IDB:
code outside functions, jump tables decoded as instructions, code in the data
segment, functions whose body falls through into nothing.

    idat.exe -A -S"survey_code.py" copy-of.idb      -> survey_code.log
"""
import ida_bytes
import ida_fixup
import ida_funcs
import ida_kernwin
import ida_segment
import ida_ua
import idautils
import idc

out = open("survey_code.log", "w")


def log(s):
    out.write(s + "\n")


log("== runs of code outside functions")
for sea in idautils.Segments():
    end = idc.get_segm_end(sea)
    e = sea
    run = None
    while e < end and e != idc.BADADDR:
        n = ida_bytes.get_item_end(e)
        orphan = ida_bytes.is_code(ida_bytes.get_flags(e)) and not ida_funcs.get_func(e)
        if orphan and run is None:
            run = e
        if not orphan and run is not None:
            xr = [hex(x.frm) for x in idautils.XrefsTo(run)][:3]
            log("%#x-%#x %s xrefs %s" % (run, e, idc.generate_disasm_line(run, 0), xr))
            run = None
        e = n

log("== fixups in the middle of instructions that are not operands (tables decoded as code)")
ea = ida_fixup.get_first_fixup_ea()
bad = {}
while ea != idc.BADADDR:
    h = ida_bytes.get_item_head(ea)
    if ida_bytes.is_code(ida_bytes.get_flags(h)):
        ins = ida_ua.insn_t()
        ok = False
        if ida_ua.decode_insn(ins, h):
            ok = any(op.type != ida_ua.o_void and (h + op.offb == ea or h + op.offo == ea) for op in ins.ops)
        if not ok:
            bad.setdefault(h, ea)
    ea = ida_fixup.get_next_fixup_ea(ea)
for h, f in sorted(bad.items()):
    fn = ida_funcs.get_func(h)
    log("%#x fixup %#x %s in %s" % (h, f, idc.generate_disasm_line(h, 0), hex(fn.start_ea) if fn else None))

log("== references to image addresses without a fixup (numbers taken for addresses)")
fixups = set()
ea = ida_fixup.get_first_fixup_ea()
while ea != idc.BADADDR:
    fixups.add(ea)
    ea = ida_fixup.get_next_fixup_ea(ea)
for sea in idautils.Segments():
    for h in idautils.Heads(sea, idc.get_segm_end(sea)):
        for x in idautils.DataRefsFrom(h):
            if ida_segment.getseg(x) and not any(q in fixups for q in range(h, ida_bytes.get_item_end(h))):
                log("%#x -> %#x %s" % (h, x, idc.generate_disasm_line(h, 0)))

log("== functions that do not end in a terminating instruction")
for f in idautils.Functions():
    fn = ida_funcs.get_func(f)
    last = idc.prev_head(fn.end_ea, fn.start_ea)
    m = idc.print_insn_mnem(last)
    if m not in ("retn", "retf", "ret", "jmp", "iret", "iretd") and not (fn.flags & ida_funcs.FUNC_NORET) \
            and not ida_funcs.func_contains(fn, fn.end_ea):
        log("%#x %s ends %#x %s" % (f, idc.get_func_name(f), last, idc.generate_disasm_line(last, 0)))

out.close()
if not ida_kernwin.is_idaq():
    idc.qexit(0)
