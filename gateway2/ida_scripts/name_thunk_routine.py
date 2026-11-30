"""
Names the RTLink overlay-thunk routine in homemain.idb (found with find_thunk_routine.py: seg066:05F8, 1008 `call; jmp` stubs) as
`rtlink_thunk`, the same name used in gatemain.idb, and prints its first instructions for a visual check against gatemain's.
DRY_RUN starts True; flip with the Edit tool, then re-run.
"""
import ida_funcs
import ida_segment
import idc

DRY_RUN = False

seg = ida_segment.get_segm_by_name("seg066")
ea = seg.start_ea + 0x05F8
print("thunk routine at %#x (current name %r, function %s)" % (ea, idc.get_name(ea), ida_funcs.get_func(ea) is not None))
cur = ea
for _ in range(24):
    print("  %05X  %s" % (cur, idc.GetDisasm(cur)))
    cur = idc.next_head(cur)
if not DRY_RUN:
    if ida_funcs.get_func(ea) is None:
        print("add_func ->", idc.add_func(ea))
    print("set_name ->", idc.set_name(ea, "rtlink_thunk", idc.SN_CHECK))
