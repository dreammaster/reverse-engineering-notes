"""Textual patches applied in memory to Xanth's decompiler modules by gw_decomp_setup.py (the Xanth files themselves are never modified)."""

# Dead store elimination (decomp_emit.py, near `locs_read`) matched stack variables by name only: the store of the high word of a far pointer into
# `var_2` was dropped when the code read the pointer as the dword `var_4` (`les bx, [bp+var_4]`), so segments of such pointers were never set.
# A store is kept when its stack slot lies inside the byte range of any stack variable read anywhere in the function.
EMIT_DEADSTORE_OLD = """        locs_read |= {h for h, l in PAIR_HI.items() if l in locs_read}
"""

EMIT_DEADSTORE_NEW = """        locs_read |= {h for h, l in PAIR_HI.items() if l in locs_read}
        _cover = []
        for b in f.blocks.values():
            _es = []
            for s in b.stmts:
                _es += [s[2]] if s[0] == "set" else list(s[3])
                if s[0] == "set" and s[1][0] == "mem":
                    _es.append(s[1])
            _es += exprs_of(Block_(b.term, getattr(b, "void_ret", False)))
            if b.term and b.term[0] == "ret":          # the returned dx:ax: the high word is read by the return statement of far-returning functions
                _es += [t for t in b.term[1:3] if isinstance(t, tuple)]
            for e in _es:
                for x in walk(e):
                    if x[0] == "loc" and loc_off(x[1]) is not None:
                        _cover.append((loc_off(x[1]) + x[2], loc_off(x[1]) + x[2] + (x[3] or 2)))
                    if x[0] == "addrof" and isinstance(x[1], tuple) and x[1][0] == "loc" and loc_off(x[1][1]) is not None:     # the callee may read the memory behind the variable
                        _cover.append((loc_off(x[1][1]) + x[1][2], loc_off(x[1][1]) + x[1][2] + 0x60))
        for b in f.blocks.values():
            for s in b.stmts:
                if s[0] == "set" and s[1][0] == "loc" and loc_off(s[1][1]) is not None:
                    _o = loc_off(s[1][1]) + s[1][2]
                    if any(a <= _o < z for a, z in _cover):
                        locs_read.add(s[1][1])
"""


# Xanth dropped the segment word of a far pointer that was kept in a variable assigned `SEG(...)` ("the pointer is one argument here"); here every word is an argument.
EMIT_SEGVARS_OLD = "    if segvars:\n"
EMIT_SEGVARS_NEW = "    if False and segvars:\n"


# After `rep movsw / rep movsb` the string registers point behind the copied block (a following movsb continues there); Xanth forgot their values.
EXEC_REPMOV_OLD = """            st.regs["cx"] = K(0)
            st.shadow.pop("di", None)
            st.shadow.pop("si", None)
        elif mn in ("movsw", "movsb") and not x.pfx:"""
EXEC_REPMOV_NEW = """            st.regs["cx"] = K(0)
            st.shadow["di"] = simp(("add", self.reg_get16(st, "di", blk), nbytes))
            st.shadow["si"] = simp(("add", self.reg_get16(st, "si", blk), nbytes))
        elif mn in ("movsw", "movsb") and not x.pfx:"""


# Flat emission: every basic block becomes a labelled run of statements ending in `goto` / `if (c) goto` / `return` / `switch` (no structuring).  The structured
# emitter of Xanth turned some jumps into `break` / `continue` of the wrong construct (e.g. Parser_proc6: a failed noun lookup went on instead of returning);
# the flat form follows the disassembly exactly.
EMIT_RENDER_OLD = "    body = em.emit(f.entry, set())\n"
EMIT_RENDER_NEW = "    body = em.emit_flat() if globals().get(\"FLAT_EMIT\") else em.emit(f.entry, set())\n"

EMIT_FLAT_METHOD = """

def _emit_flat(self):
    f = self.f
    out = []

    def jump(b, target):
        tb = f.blocks[target]
        if tb.retonly:
            return [self.ret_text(b.exit.regs.get("ax"), b.exit.regs.get("dx"))]
        self.labels.add(target)
        return ["goto L%d;" % target]

    order = [bid for bid in f.order if not getattr(f.blocks[bid], "dead", False)]
    if f.entry in order:
        order.remove(f.entry)
        order.insert(0, f.entry)
    for i, bid in enumerate(order):
        b = f.blocks[bid]
        if b.retonly and bid != f.entry:
            continue
        out.append(("label", bid))
        out += self.stmts(b)
        t = b.term
        k = t[0]
        nxt = order[i + 1] if i + 1 < len(order) else None
        if k == "goto":
            j = jump(b, t[1])
            if not (nxt is not None and j == ["goto L%d;" % nxt]):
                out += j
        elif k == "ret":
            out.append(self.ret_text(t[1], t[2]))
        elif k in ("retonly", "end"):
            out.append("return 0;")
        elif k == "tail":
            out.append("/* tail call to %s */ return %s;" % (t[1], self.names.call(t[1], [])))
        elif k == "if":
            cond, tb, fb = t[1], t[2], t[3]
            jt = jump(b, tb)
            out.append("if (%s) {" % self.rn.cond(cond))
            out += ["	" + x for x in jt]
            out.append("}")
            jf = jump(b, fb)
            if not (nxt is not None and jf == ["goto L%d;" % nxt]):
                out += jf
        elif k == "jtable":
            tname, idx = t[1], t[2]
            targets = self.f.ctx.tables[tname]
            base = 0
            sw = idx
            if idx[0] == "sub" and is_k(idx[2]):
                sw, base = idx[1], idx[2][1]
            out.append("switch (%s) {" % self.rn.R(sw))
            for n, lab in enumerate(targets):
                tb = f.labels_block[lab]
                out.append("case %d:" % (n + base))
                out += ["	" + x for x in jump(b, tb)]
            out.append("}")
            out.append("return 0;")
        else:
            raise Unsupported("terminator " + k)
    out.append("return 0;")
    return out


Emitter.emit_flat = _emit_flat
"""


# `div r16` with dx not provably zero: the 32 bit dividend dx:ax (the quotient is 16 bits, as the processor requires)
EXEC_DIV_OLD = """                if not signed and dx != K(0):
                    raise Unsupported("32-bit unsigned division")
"""
EXEC_DIV_NEW = """                if not signed and dx != K(0):
                    dxv = self.reg_get16(st, "dx", blk)
                    st.regs["ax"] = ("udiv32", ax, den, dxv)
                    st.regs["dx"] = ("umod32", ax, den, dxv)
                    st.flags = None
                    return
"""


# Operand `es:3AC8h` (a direct address behind a segment override) was not understood by parse_operand.
DECOMP_DIRECT_OLD = """        return Op("mem", seg=seg, base=[], disp=d, sym=m.group(1), size=size)
    raise Unsupported("operand " + text)
"""
DECOMP_DIRECT_NEW = """        return Op("mem", seg=seg, base=[], disp=d, sym=m.group(1), size=size)
    m = re.match(r"^[0-9][0-9A-Fa-f]*h?$", s)
    if m:
        return Op("mem", seg=seg, base=[], disp=parse_int(s), sym=None, size=size)
    raise Unsupported("operand " + text)
"""

# a call without `add sp` whose words `mov sp, bp` removes: the restore need not follow at once, moves into registers (the result being set up) may come between.
# Without this a variadic call (Gateway II's sprintf with four conversions) got only the callee's declared number of arguments.
EXEC_SPBP_OLD = """            if nx is not None and nx.mn == "mov" and nx.ops[0].strip() == "sp":
"""
EXEC_SPBP_NEW = """            _j = idx + 1
            while _j < len(self.insns) and self.insns[_j].mn == "mov" and self.insns[_j].ops[0].strip() in ("ax", "dx", "bx", "cx"):
                _j += 1
            if _j < len(self.insns) and self.insns[_j].mn == "mov" and self.insns[_j].ops[0].strip() == "sp":
"""
