# IDAPython, run on a room DLL (idat -A -c -S...): second-level survey.
# Follows the objects *returned* by QGGame vtable calls (path 'R<slot hex>') through registers, globals and room-object
# fields, and records which of their vtable slots / fields the room uses.
# Writes $QFG5_OUT/ou_<dll>.tsv : dll <tab> kind(vcall|field) <tab> path <tab> disp <tab> count
# Paths: 'E' = engine, 'R2C' = object returned by game->vtbl[0x2C](...), 'R2C+10' = object read from field +0x10 of it,
# '.vt' suffix = its vtable (only used internally).
import os, collections
import idc, idautils, idaapi, ida_auto, ida_ua, ida_funcs, ida_segment

ida_auto.auto_wait()
out_dir = os.environ.get("QFG5_OUT", ".")
dll = os.path.basename(idc.get_input_file_path())
MAXLEN = 28
MAXDEPTH = 3
text = ida_segment.get_segm_by_name(".text")
counts = collections.Counter()
gmap = collections.defaultdict(collections.Counter)    # global addr -> {path: n}
fmap = collections.defaultdict(collections.Counter)    # room-object field disp -> {path: n}

def rn(r):
    return idaapi.get_reg_name(r, 4)

def sdisp(op):
    d = op.addr & 0xFFFFFFFF
    return d - 0x100000000 if d >= 0x80000000 else d

def find_ctor():
    for idx, ordn, ea, name in idautils.Entries():
        if name == "Constructor":
            return ea

def find_global_in(fea):
    for h in idautils.FuncItems(fea):
        insn = ida_ua.insn_t()
        ida_ua.decode_insn(insn, h)
        if insn.get_canon_mnem() == "mov" and insn.Op1.type == ida_ua.o_mem and insn.Op2.type == ida_ua.o_reg:
            return insn.Op1.addr

def find_engine_global(ctor):
    g = find_global_in(ctor)
    if g is not None:
        return g
    for h in idautils.FuncItems(ctor):
        if idc.print_insn_mnem(h) == "call":
            for x in idautils.CodeRefsFrom(h, 0):
                g = find_global_in(x)
                if g is not None:
                    return g

def is_result(path):
    return path.startswith("R") and "." not in path

def scan_from(start, path, record=True):
    """start: address of a load instruction `mov reg, <source>`; reg gets `path`."""
    insn = ida_ua.insn_t()
    ida_ua.decode_insn(insn, start)
    taint = {rn(insn.Op1.reg): path}
    ea = idc.next_head(start)
    n = 0
    while n < MAXLEN and ea != idaapi.BADADDR:
        n += 1
        if ida_ua.decode_insn(insn, ea) == 0:
            break
        m = insn.get_canon_mnem()
        if m in ("retn", "ret", "jmp"):
            break
        ops = [insn.Op1, insn.Op2]
        loaded = None
        for oi, op in enumerate(ops):
            if op.type in (ida_ua.o_displ, ida_ua.o_phrase):
                base = rn(op.phrase)
                if base in taint:
                    p = taint[base]
                    d = sdisp(op) if op.type == ida_ua.o_displ else 0
                    if m == "call":
                        if p.endswith(".vt"):
                            counts[("vcall", p[:-3], d)] += 1
                            # result of an engine call defines a new result object
                            if p == "E.vt" and record:
                                pass
                    elif m != "lea":
                        counts[("field", p, d)] += 1
                        if m == "mov" and oi == 1 and insn.Op1.type == ida_ua.o_reg and insn.Op1.dtype == ida_ua.dt_dword:
                            if d == 0 and not p.endswith(".vt"):
                                loaded = p + ".vt"
                            elif not p.endswith(".vt") and p.count("+") < MAXDEPTH and d > 0:
                                loaded = "%s+%X" % (p, d)
                        # store of a result object into a room-object field / through tainted base: ignore
        # engine call on E.vt -> eax = result object
        result_set = False
        if m == "call" and insn.Op1.type in (ida_ua.o_displ, ida_ua.o_phrase):
            base = rn(insn.Op1.phrase)
            if taint.get(base) == "E.vt":
                d = sdisp(insn.Op1) if insn.Op1.type == ida_ua.o_displ else 0
                for r in ("eax", "ecx", "edx"):
                    taint.pop(r, None)
                taint["eax"] = "R%X" % d
                result_set = True
        if m == "call" and not result_set:
            for r in ("eax", "ecx", "edx"):
                taint.pop(r, None)
        # stores of a result object: mov [mem], reg / mov [base+disp], reg
        if m == "mov" and insn.Op2.type == ida_ua.o_reg and rn(insn.Op2.reg) in taint and is_result(taint[rn(insn.Op2.reg)]):
            p = taint[rn(insn.Op2.reg)]
            if insn.Op1.type == ida_ua.o_mem:
                gmap[insn.Op1.addr][p] += 1
            elif insn.Op1.type == ida_ua.o_displ and rn(insn.Op1.phrase) not in taint and sdisp(insn.Op1) >= 0x8:
                fmap[sdisp(insn.Op1)][p] += 1
        # register moves / kills
        if insn.Op1.type == ida_ua.o_reg and m not in ("push", "cmp", "test", "call") and not result_set:
            d = rn(insn.Op1.reg)
            if loaded:
                taint[d] = loaded
            elif m == "mov" and insn.Op2.type == ida_ua.o_reg and rn(insn.Op2.reg) in taint:
                taint[d] = taint[rn(insn.Op2.reg)]
            elif m in ("add", "sub", "inc", "dec", "and", "or") and d in taint:
                pass
            elif d in taint:
                del taint[d]
        ea = idc.next_head(ea)

def scan_all(pass_name):
    insn = ida_ua.insn_t()
    for fea in idautils.Functions():
        f = ida_funcs.get_func(fea)
        for h in idautils.FuncItems(fea):
            if ida_ua.decode_insn(insn, h) == 0 or insn.get_canon_mnem() != "mov":
                continue
            if insn.Op1.type != ida_ua.o_reg or insn.Op1.dtype != ida_ua.dt_dword:
                continue
            if insn.Op2.type == ida_ua.o_mem:
                a = insn.Op2.addr
                if a == EG:
                    scan_from(h, "E")
                elif a in gmap:
                    scan_from(h, gmap[a].most_common(1)[0][0])
            elif insn.Op2.type == ida_ua.o_displ and pass_name == "fields":
                d = sdisp(insn.Op2)
                if d in fmap and d >= 0x8 and rn(insn.Op2.phrase) not in ("esp", "ebp"):
                    scan_from(h, fmap[d].most_common(1)[0][0])

ctor = find_ctor()
EG = find_engine_global(ctor) if ctor else None
if EG is not None:
    # round 1: collect where results go
    scan_all("fields")
    # rounds 2-3: use the maps (counts are reset except round 3)
    for _ in range(2):
        counts.clear()
        scan_all("fields")
with open(os.path.join(out_dir, "ou_" + dll + ".tsv"), "w") as f:
    f.write("# %s global=%s\n" % (dll, "%x" % EG if EG else "?"))
    for (kind, path, disp), c in sorted(counts.items()):
        if path.startswith("R"):
            f.write("%s\t%s\t%s\t%x\t%d\n" % (dll, kind, path, disp & 0xFFFFFFFF, c))
idc.qexit(0)
