"""
Structural script: makes functions out of code that IDA left as `db` items (nothing but a table or an overlay slot call reaches it, so the auto analysis never
decoded it).  ida_scripts/survey_code_gaps.py finds the start addresses.

For each entry: the items from the entry up to the next function (at most MAX_BYTES) are undefined, the bytes are decoded straight on up to the first far
return, and a function is added at the entry; IDA's flow analysis then follows the branches and decodes the rest of the routine (also the parts that are
still `db`).

Convention: DRY_RUN starts True; run once, check the log, then toggle it with the Edit tool and run again.
"""
import ida_auto
import ida_bytes
import ida_funcs
import ida_segment
import ida_ua
import idc

DRY_RUN = False
MAX_BYTES = 0x200
ENTRIES = [0x84F99, 0xA6065]

for ea in ENTRIES:
    if ida_funcs.get_func(ea) is not None:
        print("%05X: already inside a function" % ea)
        continue
    seg = ida_segment.getseg(ea)
    nxt = ida_funcs.get_next_func(ea)
    limit = min(seg.end_ea, ea + MAX_BYTES, nxt.start_ea if nxt else seg.end_ea)
    print("%05X: undefining %05X..%05X" % (ea, ea, limit))
    if DRY_RUN:
        continue
    ida_bytes.del_items(ea, ida_bytes.DELIT_SIMPLE, limit - ea)
    at = ea
    while at < limit:
        n = ida_ua.create_insn(at)
        if n == 0:
            print("  cannot decode at %05X" % at)
            break
        mnem = idc.print_insn_mnem(at)
        at += n
        if mnem == "retf":
            break
    ida_auto.auto_wait()
    print("  add_func -> %s" % ida_funcs.add_func(ea))
    f = ida_funcs.get_func(ea)
    if f:
        print("  function %05X..%05X" % (f.start_ea, f.end_ea))
