"""
Read-only IDA script: dumps the entity -> handler mapping used by Logic_call (0x148CC..) and sub_12497.

Entity table: seg082:0x00BA + 6*entity (entity 1..734): byte type (1..8), far pointer to the entity's type-specific record. The handler index sits in
that record at a type dependent offset (type 1: 0x10, 2: 0x22, 3: 0x0A, 4: 0x12, 5: 0x14, 6 and 8: 0x16, 7: 0x1E). Handler index k (1 based, <= 0x2B8):
the handler is the far pointer ((k-1) & 0x1FF) of the table in seg084 (k <= 512) or seg085 (k > 512); it is called with one argument, the action number.

Output: logic_entities.txt next to this script, tab separated:  E <entity> <type> <handlerIndex> <handler name or ->   and   H <index> <address> <name>
"""
import os

import ida_bytes
import ida_segment
import idc

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "logic_entities.txt")
FIELD = {1: 0x10, 2: 0x22, 3: 0x0A, 4: 0x12, 5: 0x14, 6: 0x16, 7: 0x1E, 8: 0x16}


def base(name):
    return ida_segment.get_segm_by_name(name).start_ea


def far_ea(ea):
    return (ida_bytes.get_word(ea + 2) << 4) + ida_bytes.get_word(ea)


def main():
    count = ida_bytes.get_word(idc.get_name_ea_simple("word_CBB0E"))
    b82, b84, b85 = base("seg082"), base("seg084"), base("seg085")
    lines = ["# entities=%d" % count]
    used = set()
    for e in range(1, count + 1):
        rec = b82 + 0xBA + 6 * e
        typ = ida_bytes.get_byte(rec)
        if typ not in FIELD:
            lines.append("E\t%d\t%d\t0\t-" % (e, typ))
            continue
        k = ida_bytes.get_word(far_ea(rec + 2) + FIELD[typ])
        name = "-"
        if 0 < k <= 0x2B8:
            used.add(k)
            tgt = far_ea((b84 if k <= 512 else b85) + 4 * ((k - 1) & 0x1FF))
            name = idc.get_name(tgt) or "-"
        lines.append("E\t%d\t%d\t%d\t%s" % (e, typ, k, name))
    for k in sorted(used):
        tgt = far_ea((b84 if k <= 512 else b85) + 4 * ((k - 1) & 0x1FF))
        lines.append("H\t%d\t%#x\t%s" % (k, tgt, idc.get_name(tgt)))
    open(OUT, "w").write("\n".join(lines) + "\n")
    print("wrote %s (%d lines)" % (OUT, len(lines)))


main()
