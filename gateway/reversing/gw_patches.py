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
