"""
Read-only IDA script: every named address of the database with its item size and kind, and every segment, for the C++ generator.

Output (next to this script): symbols.tsv   name <TAB> linear address (hex) <TAB> item size <TAB> kind (code|data|unk)
                              segments.tsv  name <TAB> start paragraph (hex) <TAB> size (hex) <TAB> class
"""
import os

import ida_bytes
import ida_segment
import idautils
import idc

D = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(D, "symbols.tsv"), "w") as f:
    for ea, name in idautils.Names():
        fl = ida_bytes.get_flags(ea)
        kind = "code" if ida_bytes.is_code(fl) else ("data" if ida_bytes.is_data(fl) else "unk")
        f.write("%s\t%X\t%d\t%s\n" % (name, ea, ida_bytes.get_item_size(ea), kind))
with open(os.path.join(D, "segments.tsv"), "w") as f:
    for s in idautils.Segments():
        seg = ida_segment.getseg(s)
        f.write("%s\t%X\t%X\t%s\n" % (ida_segment.get_segm_name(seg), seg.start_ea >> 4, seg.end_ea - seg.start_ea, ida_segment.get_segm_class(seg)))
print("done")
