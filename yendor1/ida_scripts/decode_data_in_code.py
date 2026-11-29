"""Turn byte data inside code segments into code (a block IDA's auto-analysis left as `db` because nothing in the program calls it directly:
PROG18's routine after shared_1f8a83 is reached through a pointer table). Each run of data bytes becomes instructions up to the first byte
that does not decode, and a function starts at the first of them.

    .\run_ida_script.ps1 prog18 decode_data_in_code.py
    .\run_ida_script.ps1 prog18 label_orphans.py
"""
import idaapi
import idautils
import idc
import ida_bytes
import ida_ua
import ida_funcs
import ida_name

made = 0
for seg_ea in idautils.Segments():
    if idc.get_segm_attr(seg_ea, idc.SEGATTR_TYPE) != idc.SEG_CODE:
        continue
    start, end = idc.get_segm_start(seg_ea), idc.get_segm_end(seg_ea)
    ea = start
    while ea < end:
        flags = ida_bytes.get_full_flags(ea)
        if ida_bytes.is_code(flags):
            ea = idc.next_head(ea, end)
            if ea == idc.BADADDR:
                break
            continue
        # a run of non-code heads: decode it
        run_start = ea
        ea2 = ea
        count = 0
        while ea2 < end:
            if ida_bytes.is_code(ida_bytes.get_full_flags(ea2)):
                break
            ida_bytes.del_items(ea2, ida_bytes.DELIT_SIMPLE, 1)
            n = ida_ua.create_insn(ea2)
            if n == 0:
                break
            ea2 += n
            count += 1
        if count:
            if not ida_funcs.get_func(run_start):
                ida_funcs.add_func(run_start)
            made += count
            print("decoded %d instructions at %X..%X" % (count, run_start, ea2))
            ea = ea2
        else:
            ea = idc.next_head(ea, end)
            if ea == idc.BADADDR:
                break
print("decode_data_in_code: %d instructions" % made)
