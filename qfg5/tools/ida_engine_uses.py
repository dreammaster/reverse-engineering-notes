# IDAPython, run on a room DLL (idat -A -c -S...): records how the engine pointer passed to
# Constructor(Engine *) is used.  Output (appended) to $QFG5_OUT/engine_uses.tsv:
#   dll <tab> kind <tab> path <tab> disp <tab> count
# kind: 'field' (read/write of [obj+disp]) or 'vcall' (call [vtable+disp]) ; path names the object the access is
# relative to: 'E' = the engine object, 'E+54' = object loaded from engine field +0x54 ... ('.vt' = its vtable).
import os, collections
import idc, idautils, idaapi, ida_auto, ida_ua, ida_funcs, ida_bytes, ida_segment

ida_auto.auto_wait()
out_dir = os.environ.get("QFG5_OUT", ".")
dll = os.path.basename(idc.get_input_file_path())

def regname(op):
    return idaapi.get_reg_name(op.reg, 4)

MAXLEN = 24
MAXDEPTH = 3

def find_ctor():
    for idx, ordn, ea, name in idautils.Entries():
        if name == "Constructor":
            return ea
    return None

def find_engine_global(ctor):
    g = _find_global_in(ctor)
    if g is not None:
        return g
    for h in idautils.FuncItems(ctor):
        if idc.print_insn_mnem(h) == "call":
            for x in idautils.CodeRefsFrom(h, 0):
                g = _find_global_in(x)
                if g is not None:
                    return g
    return None

def _find_global_in(ctor):
    ea = ctor
    end = idc.find_func_end(ctor)
    while ea < end:
        insn = ida_ua.insn_t()
        ida_ua.decode_insn(insn, ea)
        if insn.get_canon_mnem() == "mov" and insn.Op1.type == ida_ua.o_mem and insn.Op2.type == ida_ua.o_reg:
            return insn.Op1.addr
        ea = idc.next_head(ea)
    return None

counts = collections.Counter()

def scan_from(start, gaddr):
    insn = ida_ua.insn_t()
    ea = start
    # taint: reg -> path
    taint = {}
    first = ida_ua.insn_t()
    ida_ua.decode_insn(first, ea)
    taint[regname(first.Op1)] = "E"
    ea = idc.next_head(ea)
    n = 0
    while n < MAXLEN and ea != idaapi.BADADDR:
        n += 1
        ln = ida_ua.decode_insn(insn, ea)
        if ln == 0:
            break
        m = insn.get_canon_mnem()
        ops = [insn.Op1, insn.Op2]
        if m in ("retn", "ret"):
            break
        # memory operands through tainted base
        loaded_path = None
        for oi, op in enumerate(ops):
            if op.type == ida_ua.o_displ or op.type == ida_ua.o_phrase:
                base = regname_base(op)
                if base in taint:
                    path = taint[base]
                    disp = op.addr if op.type == ida_ua.o_displ else 0
                    disp &= 0xFFFFFFFF
                    if disp >= 0x80000000:
                        disp -= 0x100000000
                    if m == "call":
                        if path.endswith(".vt"):
                            counts[("vcall", path[:-3], disp)] += 1
                    elif m == "lea":
                        pass
                    else:
                        counts[("field", path, disp)] += 1
                        if m == "mov" and oi == 1 and insn.Op1.type == ida_ua.o_reg and insn.Op1.dtype == ida_ua.dt_dword:
                            if disp == 0:
                                loaded_path = path + ".vt" if not path.endswith(".vt") else None
                            elif path.count("+") < MAXDEPTH and not path.endswith(".vt"):
                                loaded_path = "%s+%X" % (path, disp & 0xFFFFFFFF)
        # update taint for destination register
        if insn.Op1.type == ida_ua.o_reg and m not in ("push", "cmp", "test", "call"):
            d = regname(insn.Op1)
            if loaded_path:
                taint[d] = loaded_path
            elif m == "mov" and insn.Op2.type == ida_ua.o_reg and regname(insn.Op2) in taint:
                taint[d] = taint[regname(insn.Op2)]
            elif m in ("add", "sub", "inc", "dec", "and", "or") and d in taint:
                pass
            elif d in taint:
                del taint[d]
        if m == "call":
            for r in ("eax", "ecx", "edx"):
                taint.pop(r, None)
        if m in ("jmp",):
            break
        ea = idc.next_head(ea)

def regname_base(op):
    # base register of a displ/phrase operand (x86: op.phrase holds base reg for o_displ/o_phrase)
    return idaapi.get_reg_name(op.phrase, 4)

ctor = find_ctor()
g = find_engine_global(ctor) if ctor else None
if g is not None:
    for xr in idautils.XrefsTo(g, 0):
        insn = ida_ua.insn_t()
        if ida_ua.decode_insn(insn, xr.frm) == 0:
            continue
        if insn.get_canon_mnem() == "mov" and insn.Op1.type == ida_ua.o_reg and insn.Op2.type == ida_ua.o_mem and insn.Op2.addr == g:
            scan_from(xr.frm, g)
with open(os.path.join(out_dir, "eu_" + dll + ".tsv"), "w") as f:
    f.write("# %s ctor=%x global=%s\n" % (dll, ctor or 0, "%x" % g if g else "?"))
    for (kind, path, disp), c in sorted(counts.items()):
        f.write("%s\t%s\t%s\t%x\t%d\n" % (dll, kind, path, disp & 0xFFFFFFFF, c))
idc.qexit(0)
