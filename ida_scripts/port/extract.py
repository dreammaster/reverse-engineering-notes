"""
Step 1 (run on the SOURCE database, e.g. cadaver1/cad): complete the candidate rows.

    reads   work/candidates.json   [{ea, kind: func|data, new, comment, size?, skip_target?, target_note?}, ...]
    writes  work/rows_src.json     the same rows plus old name, segoff, signature, masked pattern, data operand sizes

Run with -NoExport (nothing in the database is changed).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *  # noqa: E402,F401,F403
import common as C  # noqa: E402

cands = json.load(open(C.wpath("candidates.json")))
for _c in cands:
    _c["ea"] = int(_c["ea"], 0) if isinstance(_c["ea"], str) else _c["ea"]
lo, hi = C.code_range()
dbase = C.data_base()

# access sizes of every direct data operand in the code
sizes = {}
ea = lo
while ea < hi:
    insn = ida_ua.insn_t()
    n = ida_ua.decode_insn(insn, ea)
    if n == 0:
        ea += 1
        continue
    for op in insn.ops:
        if op.type == ida_ua.o_void:
            break
        if op.type == ida_ua.o_mem:
            sz = {ida_ua.dt_byte: 1, ida_ua.dt_word: 2, ida_ua.dt_dword: 4}.get(op.dtype, 0)
            sizes.setdefault(op.addr, set()).add(sz)
    ea += n

AUTO = re.compile(r"^(sub|loc|locret|byte|word|dword|qword|unk|off|asc|stru|nullsub|flt|dbl|seg|def|algn|stk|var|arg)_[0-9A-Fa-f]+$")
out = []
for c in cands:
    ea = c["ea"]
    r = dict(c)
    cur = ida_name.get_ea_name(ea)
    r["old"] = cur if AUTO.match(cur or "") else ""
    r["segoff"] = C.segoff(ea)
    if c["kind"] == "func":
        f = ida_funcs.get_func(ea)
        isfunc = bool(f and f.start_ea == ea)
        b, m = C.masked(ea, 40, (f.end_ea - ea) if isfunc else None)
        r["pat"] = [b.hex(), "".join("1" if x else "0" for x in m)]
        r["sig"] = C.sig_str(b, m, 16)
        r["isfunc"] = isfunc
    else:
        r["off"] = ea - dbase
        r["refsizes"] = sorted(sizes.get(ea - dbase, []))
    out.append(r)
json.dump(dict(data_base=dbase, rows=out), open(C.wpath("rows_src.json"), "w"), indent=1)
print("wrote %d rows (data segment at %#x)" % (len(out), dbase))
