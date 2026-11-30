"""
Read-only survey for a freshly created RTLink-flattened IDB: finds the overlay-thunk routine by counting, over the whole image, the
targets of `call near <X>` instructions (E8 rel16) that are immediately followed by a jmp (E9 near / EA far) - the shape of the linker
generated call stubs - and reports the most frequent callee. In gatemain.idb that routine is `rtlink_thunk`.

    .\run_ida_script.ps1 -Idb ..\..\gateway2\homemain.idb -ScriptName C:\dev\legend\gateway2\ida_scripts\find_thunk_routine.py -NoExport
"""
import collections

import ida_bytes
import ida_segment
import idautils
import idc

counts = collections.Counter()
for seg_ea in idautils.Segments():
    end = idc.get_segm_end(seg_ea)
    ea = seg_ea
    while ea < end - 8:
        if ida_bytes.get_byte(ea) == 0xE8:
            nxt = ida_bytes.get_byte(ea + 3)
            if nxt in (0xE9, 0xEA):
                rel = ida_bytes.get_word(ea + 1)
                if rel & 0x8000:
                    rel -= 0x10000
                target = ((ea + 3 - idc.get_segm_start(ea)) + rel) & 0xFFFF
                counts[(idc.get_segm_name(ea), target)] += 1
        ea += 1
tot = collections.Counter()
for (seg, tgt), n in counts.items():
    tot[(seg, tgt)] += n
print("candidate thunk callees (segment, offset): count")
for (seg, tgt), n in tot.most_common(8):
    base = idc.get_segm_by_sel(idc.selector_by_name(seg)) if False else None
    print("  %s:%04X  %d" % (seg, tgt, n))
