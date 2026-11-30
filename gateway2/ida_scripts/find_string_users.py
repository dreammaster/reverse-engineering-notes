"""
Read-only: finds code that loads the offset of a data string as an immediate (`mov r16, imm16` B8..BF, `push imm16` 68) when IDA made no xref
(typical in this flattened image). Prints the function and a few instructions around each hit.
"""
import ida_bytes
import ida_funcs
import idautils
import idc

NAMES = ["aSIni", "aPleaseRunInsta", "aMouseS", "aMusicSCS", "aModeS"]
for nm in NAMES:
    ea = idc.get_name_ea_simple(nm)
    seg = idc.get_segm_start(ea)
    off = ea - seg if False else (ea - (idc.get_segm_attr(ea, idc.SEGATTR_START)))
    # data segment paragraph base: offset relative to segment start
    print("== %s ea=%#x offset-in-segment=%#x" % (nm, ea, off))
    lo, hi = off & 0xFF, (off >> 8) & 0xFF
    for s in idautils.Segments():
        if idc.get_segm_attr(s, idc.SEGATTR_TYPE) != 2:   # code
            continue
        a, e = s, idc.get_segm_end(s)
        p = a
        while p < e - 3:
            b = ida_bytes.get_byte(p)
            if (0xB8 <= b <= 0xBF or b == 0x68) and ida_bytes.get_byte(p + 1) == lo and ida_bytes.get_byte(p + 2) == hi:
                f = ida_funcs.get_func(p)
                print("  hit %#x in %s : %s" % (p, idc.get_func_name(p) if f else "?", idc.GetDisasm(p)))
            p += 1
