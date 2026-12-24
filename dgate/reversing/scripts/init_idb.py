"""
First pass over a freshly created IDB: finish auto-analysis, repair what IDA gets
wrong with this compiler (shared function tails, handlers and callbacks only reachable through pointers), write a summary, save.

Run by create_idb.sh; see there.
"""
import ida_auto
import ida_bytes
import ida_fixup
import ida_funcs
import ida_ida
import ida_kernwin
import ida_nalt
import ida_segment
import ida_xref
import idautils
import idc

out = open("init_idb.log", "w")


def log(s):
    out.write(s + "\n")


# Every real pointer in an LE has a fixup, which IDA turns into an offset by itself.
# Its guessing for plain numbers only does harm here: the image is linked at 0x10000,
# so constants such as 0x10101 or the VGA window 0xA0000 look like addresses.
ida_ida.inf_set_af(ida_ida.inf_get_af() & ~(ida_ida.AF_IMMOFF | ida_ida.AF_DATOFF | ida_ida.AF_DREFOFF))
ida_auto.auto_wait()
log("input %s md5 %s" % (ida_nalt.get_root_filename(), ida_nalt.retrieve_input_file_md5().hex()))
log("functions after auto-analysis: %d" % ida_funcs.get_func_qty())

code = [s for s in map(ida_segment.getnseg, range(ida_segment.get_segm_qty())) if s.type == ida_segment.SEG_CODE]


def in_code(ea):
    return any(s.start_ea <= ea < s.end_ea for s in code)


# The fixup table is therefore a complete list of address-taken locations.
targets = set()
fixups = set()
ea = ida_fixup.get_first_fixup_ea()
while ea != idc.BADADDR:
    fd = ida_fixup.fixup_data_t()
    if ida_fixup.get_fixup(fd, ea):
        fixups.add(ea)
        t = ida_bytes.get_wide_dword(ea)
        if in_code(t):
            targets.add(t)
    ea = ida_fixup.get_next_fixup_ea(ea)
log("distinct code addresses in fixups: %d" % len(targets))

# 0. Calls through a table can only reach addresses that have a fixup. IDA reads such
#    tables past their end, or from the wrong place when the index is biased, and
#    then decodes whatever it finds there.
for seg in code:
    for h in list(idautils.Heads(seg.start_ea, seg.end_ea)):
        if not ida_bytes.is_code(ida_bytes.get_flags(h)) or idc.print_insn_mnem(h) not in ("call", "jmp") \
                or idc.get_operand_type(h, 0) not in (idc.o_mem, idc.o_phrase, idc.o_displ):
            continue
        for t in list(idautils.CodeRefsFrom(h, 0)):
            if t in targets:
                continue
            log("computed call at %#x: wrong target %#x removed" % (h, t))
            ida_xref.del_cref(h, t, 0)
            if not in_code(t):
                continue
            ida_funcs.del_func(t)
            prev = idc.prev_head(t)
            while not ida_bytes.is_code(ida_bytes.get_flags(prev)):
                prev = idc.prev_head(prev)
            restart = ida_bytes.get_item_end(prev)
            ida_bytes.del_items(restart, ida_bytes.DELIT_SIMPLE, t + 16 - restart)
            ida_auto.auto_make_code(restart)
ida_auto.auto_wait()

# 1. Data segments hold no code in a Watcom flat program.
for i in range(ida_segment.get_segm_qty()):
    s = ida_segment.getnseg(i)
    if s.type == ida_segment.SEG_CODE:
        continue
    wrong = [h for h in idautils.Heads(s.start_ea, s.end_ea) if ida_bytes.is_code(ida_bytes.get_flags(h))]
    for h in wrong:
        ida_bytes.del_items(h, ida_bytes.DELIT_SIMPLE, ida_bytes.get_item_size(h))
    if wrong:
        log("code removed from %s: %d instructions, %#x-%#x" % (ida_segment.get_segm_name(s), len(wrong), wrong[0], wrong[-1]))


def is_code(ea):
    return ida_bytes.is_code(ida_bytes.get_flags(ea))


def is_padding(ea):
    """nop, int 3, mov eax,eax / lea eax,[eax+0] and friends used as alignment"""
    d = idc.generate_disasm_line(ea, 0).split(";")[0].split()
    if not d:
        return True
    if d[0] in ("nop", "align", "int"):
        return True
    ops = "".join(d[1:]).split(",")
    return len(ops) == 2 and (d[0] in ("mov", "xchg") and ops[0] == ops[1]
                              or d[0] == "lea" and ops[1] in ("[%s+0]" % ops[0], "[%s]" % ops[0]))


def is_flow(ea):
    return ida_bytes.is_flow(ida_bytes.get_flags(ea))


# 2. Address-taken code: handler tables and callbacks. A target that itself holds a
#    pointer is a table, not code.
created, left = [], []
for t in sorted(targets):
    if ida_funcs.get_func(t) or t in fixups:
        continue
    if not is_code(t):
        left.append(t)
        continue
    if not is_flow(t) and ida_funcs.add_func(t):
        created.append(t)
    else:
        left.append(t)
ida_auto.auto_wait()
log("functions created from pointers: %d" % len(created))
for t in left:
    log("  pointer target left as data: %#x: %s" % (t, idc.generate_disasm_line(t, 0)))

# 3. Watcom merges identical function tails. IDA gives such a tail to one of the
#    functions jumping to it, and cuts off the function that simply runs into it.
#    Attach the tail to that one too, and add code nobody refers to (unused parts of
#    linked modules) as functions.
nadd = ntail = next_ = 0
for _ in range(6):
    changed = False
    for seg in code:
        ea = seg.start_ea
        while ea != idc.BADADDR and ea < seg.end_ea:
            n = ida_bytes.get_item_end(ea)
            if is_code(ea) and not is_padding(ea):
                f = ida_funcs.get_fchunk(ea)
                prev = ida_bytes.get_item_head(ea - 1) if ea > seg.start_ea else idc.BADADDR
                flows = prev != idc.BADADDR and is_code(prev) and is_flow(ea)
                pf = ida_funcs.get_func(prev) if flows else None
                if flows and pf and f and f.flags & ida_funcs.FUNC_TAIL and f.start_ea == ea \
                        and not ida_funcs.func_contains(pf, ea):
                    if ida_funcs.append_func_tail(pf, f.start_ea, f.end_ea):
                        ntail += 1
                        changed = True
                elif f is None:
                    end = ea
                    while end < seg.end_ea and is_code(end) and ida_funcs.get_fchunk(end) is None \
                            and (end == ea or is_flow(end)):
                        end = ida_bytes.get_item_end(end)
                    if pf:
                        pc = ida_funcs.get_fchunk(prev)
                        ok = ida_funcs.set_func_end(pc.start_ea, end) if pc.flags & ida_funcs.FUNC_TAIL == 0 \
                            else ida_funcs.append_func_tail(pf, ea, end)
                        next_ += bool(ok)
                    else:
                        ok = ida_funcs.add_func(ea) or ida_funcs.add_func(ea, end)
                        nadd += bool(ok)
                    changed |= bool(ok)
            ea = n
    ida_auto.auto_wait()
    if not changed:
        break
log("unreferenced code made into functions: %d, functions extended: %d, shared tails attached: %d" % (nadd, next_, ntail))

# main() is what __CMain calls last
cmain = idc.get_name_ea_simple("__CMain")
if cmain != idc.BADADDR and idc.get_name_ea_simple("main_") == idc.BADADDR:
    calls = [h for h in idautils.FuncItems(cmain) if idc.print_insn_mnem(h) == "call"]
    main = idc.get_operand_value(calls[-1], 0) if calls else idc.BADADDR
    if idc.get_func_name(main).startswith("sub_"):
        idc.set_name(main, "main_")
        log("main_ is %#x" % main)

# Summary
fn = list(idautils.Functions())
named = [f for f in fn if not idc.get_func_name(f).startswith(("sub_", "nullsub", "unknown_lib"))]
lib = [f for f in fn if idc.get_func_flags(f) & idc.FUNC_LIB]
log("functions: %d (%d named, %d library)" % (len(fn), len(named), len(lib)))
for i in range(ida_funcs.get_idasgn_qty()):
    log("signature %s" % (ida_funcs.get_idasgn_desc(i),))
for i in range(ida_segment.get_segm_qty()):
    s = ida_segment.getnseg(i)
    covered = instr = 0
    e = s.start_ea
    while e != idc.BADADDR and e < s.end_ea:
        n = ida_bytes.get_item_end(e)
        if ida_bytes.is_code(ida_bytes.get_flags(e)):
            instr += n - e
            if ida_funcs.get_func(e):
                covered += n - e
        e = n
    log("segment %s %#x-%#x: %#x bytes of code, %#x inside functions"
        % (ida_segment.get_segm_name(s), s.start_ea, s.end_ea, instr, covered))

out.close()
idc.save_database(idc.get_idb_path(), 0)
if not ida_kernwin.is_idaq():
    idc.qexit(0)
