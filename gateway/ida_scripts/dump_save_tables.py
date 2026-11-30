"""
Read-only IDA script: dumps the tables that describe what the original saves into a savegame
(synchronize_save, 0x62C8A): the SaveField table (261 entries of {far pointer, u16 size}, seg068:0207) and the
per-entity method-section records (734 records of 6 bytes at seg082:00C0: byte sectionCount, far pointer to the
section data; the byte size of one section comes from the 3-byte METHOD_SECTION_INFO table, last byte of each triple).

Output: save_tables.txt next to this script, one line per record (tab separated):
    F <index> <segment:offset> <size> <symbol name or ->
    M <entity> <sectionCount> <segment:offset> <sectionSize>

Run (no export):  .\run_ida_script.ps1 -Idb gatemain -ScriptName dump_save_tables.py -NoExport
"""

import os

import ida_bytes
import ida_segment
import idc

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "save_tables.txt")


def seg_base(name):
    s = ida_segment.get_segm_by_name(name)
    return s.start_ea if s else idc.BADADDR


def far_to_ea(off, seg):
    return (seg << 4) + off


def main():
    lines = []
    count_f = ida_bytes.get_word(idc.get_name_ea_simple("word_CB90A"))
    count_m = ida_bytes.get_word(idc.get_name_ea_simple("word_CBB0E"))
    lines.append("# fields=%d entities=%d" % (count_f, count_m))

    b68 = seg_base("seg068")
    for i in range(count_f):
        ea = b68 + 0x207 + 6 * i
        off = ida_bytes.get_word(ea)
        seg = ida_bytes.get_word(ea + 2)
        size = ida_bytes.get_word(ea + 4)
        name = idc.get_name(far_to_ea(off, seg)) or "-"
        lines.append("F\t%d\t%04X:%04X\t%d\t%s" % (i, seg, off, size, name))

    b82 = seg_base("seg082")
    for i in range(count_m):
        ea = b82 + 0xC0 + 6 * i
        n = ida_bytes.get_byte(ea)
        off = ida_bytes.get_word(ea + 2)
        seg = ida_bytes.get_word(ea + 4)
        size = ida_bytes.get_byte(b82 + 3 * n - 1) if n > 0 else 0
        lines.append("M\t%d\t%d\t%04X:%04X\t%d" % (i, n, seg, off, size))

    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote %s (%d lines)" % (OUT, len(lines)))


main()
