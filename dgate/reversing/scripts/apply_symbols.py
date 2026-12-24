"""
Applies reversing/analysis/symbols_<database>.tsv (made by dump_tables.py) to the open IDB: names and comments
of handlers, tables, functions and variables.

Replaces automatic names and tentative ones (trailing "?"); any other existing name is kept and reported. Can be
repeated.

    bash reversing/scripts/apply_to_idb.sh Dgate.idb reversing/scripts/apply_symbols.py --export Dgate.asm
"""
import os

import ida_auto
import ida_bytes
import ida_fixup
import ida_funcs
import ida_kernwin
import ida_nalt
import ida_segment
import ida_xref
import idautils
import idc

stem = os.path.splitext(ida_nalt.get_root_filename())[0]
rows = [(line.split("\t") + ["", ""])[:3] for line in
        open("reversing/analysis/symbols_%s.tsv" % stem, encoding="utf-8").read().splitlines()[1:]]
rows = [(int(a, 16), n, c) for a, n, c in rows]


def in_code_segment(ea):
    s = ida_segment.getseg(ea)
    return s is not None and s.type == ida_segment.SEG_CODE


def split_function(ea):
    """Makes ea a function of its own. Watcom lets a function jump into the common ending of a later one, which
    IDA then takes for one function with several parts; a handler in between isn't recognised."""
    chunk = ida_funcs.get_fchunk(ea)
    start, end, tail = chunk.start_ea, chunk.end_ea, bool(chunk.flags & ida_funcs.FUNC_TAIL)
    if tail:
        owner = ida_funcs.get_func(ea)
        if not ida_funcs.remove_func_tail(owner, ea):
            return False
        if start < ea:
            ida_funcs.append_func_tail(owner, start, ea)
    elif not ida_funcs.set_func_end(start, ea):
        return False
    return ida_funcs.add_func(ea, end)


# Functions reached by pointers from the data segment that IDA has as data: it had read a table in front of the
# function from the wrong address and too far. What follows such a function may have been made into functions
# without any reference; those are its remaining parts.
fixups = {}
ea = ida_fixup.get_first_fixup_ea()
while ea != idc.BADADDR:
    fixups[ea] = ida_bytes.get_wide_dword(ea)
    ea = ida_fixup.get_next_fixup_ea(ea)
targets = set(fixups.values())
freed = 0
for ea in sorted({t for src, t in fixups.items() if in_code_segment(t) and not in_code_segment(src)}):
    if ida_bytes.is_code(ida_bytes.get_flags(ea)) or ea in fixups:
        continue
    head = ida_bytes.get_item_head(ea)
    ida_bytes.del_items(head, ida_bytes.DELIT_SIMPLE, ea + 1 - head)
    ida_auto.auto_make_code(ea)
    ida_auto.auto_wait()
    ida_funcs.del_func(ea)
    f = ida_funcs.get_next_func(ea)
    while f and f.start_ea not in targets and not any(x.type in (ida_xref.fl_CN, ida_xref.fl_CF) for x in idautils.XrefsTo(f.start_ea)):
        ida_funcs.del_func(f.start_ea)
        f = ida_funcs.get_next_func(ea)
    ida_funcs.add_func(ea)
    ida_auto.auto_wait()
    print("function at %#x-%#x was data, renamed below" % (ea, idc.get_func_attr(ea, idc.FUNCATTR_END)))
    freed += 1

split = 0
for ea, name, _ in rows:        # ascending, so a run of handlers in one "function" is split one by one
    if in_code_segment(ea) and ida_bytes.is_code(ida_bytes.get_flags(ea)):
        f = ida_funcs.get_func(ea)
        if f is None or f.start_ea != ea:
            ok = split_function(ea) if f else ida_funcs.add_func(ea)
            split += bool(ok)
            if not ok:
                print("WARN no function at %#x for %s" % (ea, name))
ida_auto.auto_wait()

renamed = kept = same = failed = 0
for ea, name, comment in rows:
    flags = ida_bytes.get_flags(ea)
    if ida_bytes.is_tail(flags):
        # IDA defined a dword over two word variables, because Watcom loads the upper one with a dword read and a shift;
        # or a word over two byte variables
        head = ida_bytes.get_item_head(ea)
        half = ea - head
        if in_code_segment(ea) or half not in (1, 2) or ida_bytes.get_item_size(head) != 2 * half:
            print("WARN %#x %s is inside the item at %#x" % (ea, name, head))
            failed += 1
            continue
        ida_bytes.del_items(head, ida_bytes.DELIT_SIMPLE, 2 * half)
        for part in (head, ea):
            (ida_bytes.create_word if half == 2 else ida_bytes.create_byte)(part, half)
        flags = ida_bytes.get_flags(ea)
    old = idc.get_name(ea)
    if old == name:
        same += 1
    elif ida_bytes.has_user_name(flags) and not old.endswith("?") and not idc.get_func_flags(ea) & idc.FUNC_LIB:
        print("WARN %#x keeps its name %s, not %s" % (ea, old, name))
        kept += 1
        continue
    elif idc.set_name(ea, name, idc.SN_NOCHECK | idc.SN_NOWARN):
        renamed += 1
    else:
        print("WARN cannot name %#x %s" % (ea, name))
        failed += 1
        continue
    if comment:
        if ida_funcs.get_func(ea):
            idc.set_func_cmt(ea, comment, 1)
        else:
            idc.set_cmt(ea, comment, 1)

print("%s: renamed %d, unchanged %d, kept %d, failed %d, functions split off %d, freed from data %d" % (stem, renamed, same, kept, failed, split, freed))
idc.save_database(idc.get_idb_path(), 0)
if not ida_kernwin.is_idaq():
    idc.qexit(0)
