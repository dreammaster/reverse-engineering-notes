"""
Read-only survey: byte ranges of CODE segments that are outside every function and not code items (listed as `db` by IDA) but decode as plausible code.

Such ranges are the entry points IDA never found because only a data table, an indirect call, or an overlay-slot call reaches them (the original's per-room
logic of the vent in seg215 is an example). A candidate must decode linearly (without creating anything) into at least MIN_INSNS valid instructions and end
with a far return (the engine's handlers are far procedures).  The result is written to survey_code_gaps.txt next to this script; the entries it lists
are what create_orphan_functions.py gets in EXTRA_ENTRIES.
"""
import os

import ida_bytes
import ida_funcs
import ida_segment
import ida_ua
import idautils
import idc

MIN_INSNS = 4
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "survey_code_gaps.txt")


def decode_run(ea, end):
    """number of instructions from ea up to and including the first retf, or -1 if the bytes do not decode as one straight run of code"""
    n = 0
    insn = ida_ua.insn_t()
    while ea < end and n < 400:
        ln = ida_ua.decode_insn(insn, ea)
        if ln == 0:
            return -1
        n += 1
        mnem = idc.print_insn_mnem(ea)
        if mnem == "retf":
            return n
        if mnem in ("retn", "ret", "iret", "int3", "hlt"):
            return -1
        if mnem == "jmp":
            return n if n >= MIN_INSNS else -1
        ea += ln
    return -1


lines = []
for seg_ea in idautils.Segments():
    seg = ida_segment.getseg(seg_ea)
    if ida_segment.get_segm_class(seg) not in ("CODE", "STACK"):
        continue
    ea = seg.start_ea
    while ea < seg.end_ea:
        ea = ida_bytes.next_head(ea, seg.end_ea)
        if ea == idc.BADADDR or ea >= seg.end_ea:
            break
        fl = ida_bytes.get_flags(ea)
        if ida_funcs.get_func(ea) is not None or ida_bytes.is_code(fl):
            continue
        if not ida_bytes.is_data(fl) and not ida_bytes.is_unknown(fl):
            continue
        # only the first item after code (function end or data): previous head must be code or the end of a function
        prev = ida_bytes.prev_head(ea, seg.start_ea)
        if prev == idc.BADADDR or ida_bytes.is_data(ida_bytes.get_flags(prev)):
            continue
        n = decode_run(ea, seg.end_ea)
        if n >= MIN_INSNS:
            lines.append("%05X %s:%04X insns=%d" % (ea, ida_segment.get_segm_name(seg), ea - seg.start_ea, n))
open(OUT, "w").write("\n".join(lines) + "\n")
print("%d candidates -> %s" % (len(lines), OUT))
