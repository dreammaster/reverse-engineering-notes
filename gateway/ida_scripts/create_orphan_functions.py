"""
Structural script: creates functions for code that IDA left outside every function ("orphan code").

Such code follows the `endp` of the previous function without a label, e.g. the callbacks of the Gateway logic walkers (seg134:031F) or helper routines of the
parser.  The generated C++ (reversing/gen_cpp.py) only contains what the disassembly lists as functions, so an indirect call to such a routine had no target.

A function is created at every address that
  * lies in a CODE segment and belongs to no function yet,
  * starts with the standard frame prologue `push bp / mov bp, sp` (55 8B EC), and
  * is the first item after the end of a function or of other data (so it is not a part of a function that IDA failed to attach to its owner).

Convention: DRY_RUN starts True; run once, check the log, then toggle it with the Edit tool and run again.
"""
import ida_bytes
import ida_funcs
import ida_segment
import ida_ua
import idautils
import idc

DRY_RUN = False

found = []
for seg_ea in idautils.Segments():
    seg = ida_segment.getseg(seg_ea)
    if ida_segment.get_segm_class(seg) not in ("CODE", "STACK"):      # some overlay segments of the flattened program are classed STACK but hold code
        continue
    ea = seg.start_ea
    while ea < seg.end_ea:
        ea = ida_bytes.next_head(ea, seg.end_ea)
        if ea == idc.BADADDR or ea >= seg.end_ea:
            break
        if ida_funcs.get_func(ea) is not None:
            continue
        if ida_bytes.get_bytes(ea, 3) == b"\x55\x8b\xec":
            found.append(ea)
        elif ida_bytes.is_code(ida_bytes.get_flags(ea)) and any(True for _ in idautils.DataRefsTo(ea)):
            found.append(ea)      # code that a data table points to (an action handler without a frame), outside every function

# entry points the generated program was seen to call indirectly although they are no function (found by running it); bytes there are not even code items yet
EXTRA_ENDS = {0x69E59: 0x69F13}      # explicit end of entry points IDA cannot size by itself
EXTRA_ENTRIES = [0x6A671, 0x6A33F, 0x69F33, 0x69F13, 0x69F23, 0x69E59,
                 # targets of the RTLink "polymorphic slot" far calls (offsets 0, 0x26, 0x1C2, 0x234, 0x25A of the overlay area), resolved per call site by
                 # reversing/gen_cpp.py (see rtlink_slots.py): code of the base segment of the overlay that was loaded when the call was made
                 0x76870, 0x76896, 0x80E90, 0x81052, 0xA3BC4, 0xA3BEA,
                 # handlers that only a table reaches and that IDA left as `db` (ida_scripts/survey_code_gaps.py lists such ranges; "indirect@A6065" in a run)
                 0x84F99, 0xA6065]
# function pointer tables of the engine: every target must be a function (the generated code reaches them through indirect calls)
def add_table(base, stride, count, what):
    for i in range(count):
        at = base + stride * i
        off = idc.get_wide_word(at)
        seg = idc.get_wide_word(at + 2)
        ea = seg * 16 + off
        if (seg or off) and ida_segment.getseg(ea) is not None and ida_funcs.get_func(ea) is None and ea not in found:
            found.append(ea)


add_table(0x3C978, 6, 0xC4, "action handlers (Parser_callActionHandler)")
for holder, count in ((0xD10E0, 512), (0xD10E2, 184)):
    add_table(idc.get_wide_word(holder) * 16, 4, count, "logic handlers")

for ea in EXTRA_ENTRIES:
    f = ida_funcs.get_func(ea)
    if f is not None and f.start_ea != ea and not DRY_RUN:
        # IDA attached the code as a tail chunk of the RTLink thunk that jumps to it (e.g. sub_2E577 -> loc_69E59): detach it so that it can be a function of its own
        print("  removing the tail chunk at %05X from %s" % (ea, idc.get_func_name(f.start_ea)))
        ida_funcs.remove_func_tail(f, ea)
    if ida_funcs.get_func(ea) is None and ea not in found:
        found.append(ea)

for ea in found:
    seg = ida_segment.getseg(ea)
    print("orphan prologue at %05X (%s:%04X)" % (ea, ida_segment.get_segm_name(seg), ea - seg.start_ea))
    if not DRY_RUN:
        ok = ida_funcs.add_func(ea)
        if not ok:
            # a segment typed as stack/data refuses code: make it a code segment and let IDA decode the bytes first
            print("  segment type %d class %s perm %d" % (seg.type, ida_segment.get_segm_class(seg), seg.perm))
            seg.type = ida_segment.SEG_CODE
            ida_segment.set_segm_class(seg, "CODE")
            seg.update()
            ida_bytes.del_items(ea, ida_bytes.DELIT_SIMPLE, 2)
            ida_ua.create_insn(ea)
            ida_funcs.add_func(ea)
            if ida_funcs.get_func(ea) is None and ea in EXTRA_ENDS:
                ok = ida_funcs.add_func(ea, EXTRA_ENDS[ea])      # IDA could not find the end itself (the code runs up to the next function)
            ok = ida_funcs.add_func(ea)
        print("  add_func -> %s" % ok)
print("%d orphan functions %s" % (len(found), "found (dry run)" if DRY_RUN else "processed"))
