"""
Common setup for running Xanth's decompiler on the Early-engine games' disassembly, WITHOUT modifying the Xanth files: points
lift_handlers.ASM at the requested .asm and adds the 8086 idioms of the Microsoft C compiler's large-model code that Xanth's code never
needed. Import this module before decomp_gen / decomp_emit.

Patches:
  * decomp_gen is loaded from source with one fix: phi registers `si`/`sp` were taken for stack slots `s<N>`.
  * raw `[bp+8]` / `[bp-58h]` operands (IDA frame analysis gave up) are renamed to arg_N / var_N and registered as locals.
  * shifts by one and `rcl`/`rcr` (32-bit shifts as shl+rcl loops); the carry of an `add` (result below the first operand) so `add ax,..` / `adc dx,..` pairs work.
  * `[bp+si+var]` local array elements are read through the stack segment; switch default labels `def_` are renamed (see set_asm).
  * call arguments are never merged: every word is one argument (far pointer = offset, segment).
  * a bare stack/code segment value renders as SEG_SS / SEG_CS instead of failing.
  * `repne movsw` etc. (F2 prefix on a string move, same as `rep`) is treated as `rep`.
  * `call F / pop cx` (older compiler, Gateway II): an argument cleaned up with pops of a scratch register instead of `add sp, N`; rewritten
    to `add sp, 2k` before evaluation.
  * `push cs / call near ptr F` (a far procedure called from its own segment): the pushed cs is the return segment, not an argument; it is
    dropped from the call's argument list instead of failing with "render cseg".
"""
import os
import sys

sys.dont_write_bytecode = True   # never leave .pyc files in the Xanth tree
HERE = os.path.dirname(os.path.abspath(__file__))
# (GW_XANTH_SCRIPTS: a snapshot of the scripts to build from, when Xanth's are being edited)
XANTH_SCRIPTS = os.environ.get("GW_XANTH_SCRIPTS") or os.path.normpath(os.path.join(HERE, "..", "..", "xanth", "reversing", "scripts"))
if XANTH_SCRIPTS not in sys.path:
    sys.path.insert(0, XANTH_SCRIPTS)
import types


def _load_patched(name, replacements, append=""):
    """import a Xanth script module from its (unmodified) source with textual fixes applied in memory"""
    path = os.path.join(XANTH_SCRIPTS, name + ".py")
    src = open(path, encoding="utf-8").read()
    for old, new in replacements:
        if old not in src and new in src:          # the fix has since been made in Xanth's script itself
            continue
        assert old in src, (name, old)
        src = src.replace(old, new)
    src += append
    mod = types.ModuleType(name)
    mod.__file__ = path
    sys.modules[name] = mod
    exec(compile(src, path, "exec"), mod.__dict__)
    return mod


_argv = sys.argv
sys.argv = [sys.argv[0]]
import gw_patches
# a direct address with a segment override (`mov al, es:3AC8h`, the older compiler of Gateway II) is a memory operand without symbol or registers
decomp = _load_patched("decomp", [(gw_patches.DECOMP_DIRECT_OLD, gw_patches.DECOMP_DIRECT_NEW)])
import lift_handlers
decomp_exec = _load_patched("decomp_exec", [(gw_patches.EXEC_REPMOV_OLD, gw_patches.EXEC_REPMOV_NEW), (gw_patches.EXEC_DIV_OLD, gw_patches.EXEC_DIV_NEW), (gw_patches.EXEC_SPBP_OLD, gw_patches.EXEC_SPBP_NEW)])

# dead store elimination matched stack variables by name only (see gw_patches.py)
decomp_emit = _load_patched("decomp_emit", [(gw_patches.EMIT_DEADSTORE_OLD, gw_patches.EMIT_DEADSTORE_NEW), (gw_patches.EMIT_SEGVARS_OLD, gw_patches.EMIT_SEGVARS_NEW), (gw_patches.EMIT_RENDER_OLD, gw_patches.EMIT_RENDER_NEW), ("r[0] not in (\"res\", \"in\", \"undef\")", "r[0] not in (\"in\", \"undef\")")], gw_patches.EMIT_FLAT_METHOD)
decomp_emit.FLAT_EMIT = os.environ.get("GW_STRUCTURED") is None
# phi resolution: a register called `si` / `sp` was mistaken for the stack slot `s<N>` ("invalid literal for int()")
decomp_gen = _load_patched("decomp_gen", [
    ('if reg.startswith("s"):', 'if reg.startswith("s") and reg[1:].isdigit():'),
    # si / di read before any assignment (the value is restored by longjmp, or left by the caller): an uninitialised variable instead of a failure
    ('if not jb.pred:\n                            raise Unsupported("register %s read before it is set" % reg)',
     'if not jb.pred:\n                            if reg in ("si", "di"):\n                                continue\n                            raise Unsupported("register %s read before it is set" % reg)')])
sys.argv = _argv

CSEG = ("cseg",)
_orig_call = decomp_exec.Evaluator.call


def _call(self, st, stmts, x, blk):
    """a far procedure called from its own segment: `push cs / call near ptr F`. The pushed cs is the return segment (popped by `retf`, not counted by the
    caller's `add sp, N`), so it is removed from the pending arguments before the call is evaluated."""
    if "near ptr" in x.ops[0] and st.stack and st.stack[-1] == CSEG:
        st.stack.pop()
    if x.ops[0].strip().split()[-1] == "__aFlshl":
        # the compiler's `dx:ax <<= cl` helper takes its operands in registers: pass them as three arguments (lo, hi, count)
        st.stack.append(self.reg_get8(st, "cl", blk))
        st.stack.append(self.reg_get16(st, "dx", blk))
        st.stack.append(self.reg_get16(st, "ax", blk))
    _note_zero_arg_callee(x)
    _orig_call(self, st, stmts, x, blk)


_ZERO_ARG = {}


def _zero_arg_functions():
    """functions whose listing never touches a stack argument: a call to one of them without an `add sp` after it takes no words (the evaluator would otherwise
    hand every pending pushed word to the callee, e.g. the `push dx / push ax` waiting for a later call around `call _rand`)"""
    if not _ZERO_ARG:
        text = open(lift_handlers.ASM, encoding="utf-8", errors="replace").read()
        for m in re.finditer(r"^(\S+)\s+proc (?:near|far)[^\n]*\n(.*?)^(?:\S+)\s+endp", text, re.M | re.S):
            body = m.group(2)
            _ZERO_ARG[m.group(1)] = not re.search(r"arg_|\[bp\+(?:6|8|0Ah|0Ch)\]|retf\s+\d|retn\s+\d", body)
        _ZERO_ARG[""] = False
    return _ZERO_ARG


def _note_zero_arg_callee(x):
    import decomp_eval
    tgt = decomp_eval.clean_target(x.ops[0])
    if tgt not in decomp_eval.CALLSIG and _zero_arg_functions().get(tgt):
        decomp_eval.CALLSIG[tgt] = {0}


decomp_exec.Evaluator.call = _call

_orig_step = decomp_exec.Evaluator.step
_orig_carry = decomp_exec.Evaluator.carry


def _step(self, st, stmts, x, i, blk, term, b):
    """`add` remembers its operands so that a following `adc` / `jc` / `sbb` can use the carry (a + b wrapped is below a); a shift by one remembers the
    bit it shifts out, and `rcl` / `rcr` by one (the second half of a 32-bit shift) use it"""
    K, simp = decomp_exec.K, decomp_exec.simp
    mn = x.mn
    # Gateway II's compiler cleans arguments with `pop bx` / `pop cx`, and shares such a pop between paths that jump to it: the call before it has already taken the pushed words, so
    # there is nothing left to discard
    if mn == "pop" and x.ops and x.ops[0].strip() in ("bx", "cx", "dx") and not st.stack:
        return
    if mn in ("rcl", "rcr") and len(x.ops) == 2 and x.ops[1].strip() == "1":
        size = self.operand_size(x.ops[0])
        a = self.read(st, x.ops[0], blk, size)
        cf = ("b2i", self.carry(st))
        cf = ("b2i", ("ne", self.tmp(stmts, cf), K(0))) if cf[1][0] not in ("k", "tmp") else cf
        keep = a if a[0] in ("k", "tmp") else self.tmp(stmts, a)
        if mn == "rcl":
            r = simp(("or", simp(("shl", a, K(1))), cf))
            st.flags = ("shcf", keep, "msb")
        else:
            r = simp(("or", simp(("shr", a, K(1))), simp(("shl", cf, K(15)))))
            st.flags = ("shcf", keep, "lsb")
        self.store(st, stmts, x.ops[0], r, blk, size)
        return
    pre = None
    if mn == "add" and len(x.ops) == 2 and x.ops[0].strip() != "sp":
        try:
            size = self.operand_size(x.ops[0], x.ops[1])
            pre = (self.read(st, x.ops[0], blk, size), self.read(st, x.ops[1], blk, size))
            nxt = self.insns[x.idx + 1] if x.idx + 1 < len(self.insns) else None
            if x.ops[0].strip() not in decomp_exec.REG16 and x.ops[0].strip() not in decomp_exec.REG8 and nxt is not None and nxt.mn in ("adc", "sbb", "jb", "jc", "jnb", "jnc", "jae", "ja", "jbe"):
                # `add [bp+x], 3380h / adc [bp+y], 1E1h`: the carry compares the new value with the OLD one, which a variable would no longer hold after the store
                a0 = pre[0]
                pre = (a0 if a0[0] in ("k", "tmp") else self.tmp(stmts, a0), pre[1])
        except decomp_exec.Unsupported:
            pre = None
    shift = None
    if mn in ("shl", "sal", "shr") and len(x.ops) == 2 and x.ops[1].strip() == "1" and x.ops[0].strip() in decomp_exec.REG16:
        sv = self.read(st, x.ops[0], blk, 2)
        shift = (sv if sv[0] in ("k", "tmp") else self.tmp(stmts, sv), "msb" if mn != "shr" else "lsb")
    # an 8-bit `inc` reaches zero from 0xFF, not from 0xFFFF (`inc al / jnz`: is the byte -1?)
    wraps = None
    if mn == "inc" and len(x.ops) == 1 and (x.ops[0].strip() in decomp_exec.REG8 or x.ops[0].strip().startswith("byte ptr")):
        try:
            v = self.read(st, x.ops[0], blk, 1)
            wraps = v if v[0] in ("k", "tmp") else self.tmp(stmts, v)
        except decomp_exec.Unsupported:
            wraps = None
    _orig_step(self, st, stmts, x, i, blk, term, b)
    if wraps is not None:
        nxt = self.insns[x.idx + 1] if x.idx + 1 < len(self.insns) else None
        if nxt is not None and nxt.mn in ("jz", "jnz", "je", "jne"):
            st.flags = ("cmp", wraps, K(0xFF))
    if pre is not None and st.flags is not None and st.flags[0] == "res" and len(st.flags) == 2:
        st.flags = ("res", st.flags[1], pre[0], pre[1])
    if shift is not None:
        st.flags = ("shcf", shift[0], shift[1])


def _carry(self, st):
    f = st.flags
    if f is not None and f[0] == "res" and len(f) == 4:
        return decomp_exec.cmp_expr("ult", f[1], f[2])
    if f is not None and f[0] == "shcf":
        K, simp = decomp_exec.K, decomp_exec.simp
        return decomp_exec.cmp_expr("ne", simp(("and", f[1], K(0x8000 if f[2] == "msb" else 1))), K(0))
    return _orig_carry(self, st)


_orig_reg_set8 = decomp_exec.Evaluator.reg_set8


def _reg_set8(self, st, r, e, blk):
    """a write to ah (and the cases of al that Xanth did not model): the 16-bit register is rebuilt from its other half"""
    try:
        _orig_reg_set8(self, st, r, e, blk)
    except decomp_exec.Unsupported as ex:
        if not str(ex).startswith("write to"):
            raise
        K, simp = decomp_exec.K, decomp_exec.simp
        base, hi = decomp_exec.REG8[r]
        cur = self.reg_get16(st, base, blk)
        e = simp(e)
        if hi:
            st.regs[base] = simp(("or", simp(("and", cur, K(0xFF))), simp(("shl", simp(("and", e, K(0xFF))), K(8)))))
        else:
            st.regs[base] = simp(("or", simp(("and", cur, K(0xFF00))), simp(("and", e, K(0xFF)))))


decomp_exec.Evaluator.reg_set8 = _reg_set8

_orig_store = decomp_exec.Evaluator.store


def _store(self, st, stmts, text, val, blk, size=None):
    """`mov si, [bp+x] / inc [bp+x] / mov [bp+si+buf], c`: si holds the OLD value of x. Xanth kept si / di values as lazy expressions in a shadow table that was
    not materialised when a variable they read was stored, so the later use saw the new value."""
    op = decomp_exec.parse_operand(text, self.locs)
    if op.kind != "reg" and st.shadow:
        try:
            lhs = self.mem_expr(st, op, blk, op.size or size)
        except decomp_exec.Unsupported:
            lhs = None
        if lhs is not None and lhs[0] in ("loc", "glob"):
            for r, e in list(st.shadow.items()):
                if e[0] not in ("tmp", "k") and decomp_exec.reads(e, lhs[1]):
                    st.shadow[r] = self.tmp(stmts, e)
    _orig_store(self, st, stmts, text, val, blk, size)
    if op.kind == "reg" and op.reg in ("si", "di"):
        sh = st.shadow.get(op.reg)
        if sh is not None and sh[0] not in ("tmp", "k") and decomp_exec.reads(sh, op.reg):
            st.shadow.pop(op.reg, None)      # `add di, 2`: the shadow value `di + 2` refers to the variable that was just assigned that value: later reads use the variable


decomp_exec.Evaluator.store = _store
decomp_exec.Evaluator.step = _step
decomp_exec.Evaluator.carry = _carry

_normalised = set()
_orig_init = decomp_exec.Evaluator.__init__
_all_locs = {}
_RET = {}


def _deeper_ret_used(ins, used):
    """does the caller use dx (the high word of the result) in one of the next few instructions, not only in the first? (`mov [bp+x], ax / mov [bp+x+2], dx`)"""
    strip = re.compile(r"^((short|near ptr|far ptr|near|far)\s+)+")
    used = dict(used)
    for i, x in enumerate(ins[:-6]):
        if x.mn != "call" or not x.ops:
            continue
        tgt = strip.sub("", x.ops[0].strip())
        j = i + 1
        if ins[j].mn == "add" and ins[j].ops and ins[j].ops[0].strip() == "sp":
            j += 1
        for k in range(j, j + 5):
            n = ins[k]
            if n.mn in ("call", "ret", "retf", "retn", "jmp") or n.mn.startswith("j"):
                break
            txt = " ".join(n.ops)
            if re.search(r"\bdx\b", txt):
                dst_only = n.mn in ("mov", "xor", "sub", "lea") and n.ops and n.ops[0].strip() == "dx" and not re.search(r"\bdx\b", " ".join(n.ops[1:]))
                if dst_only:
                    break
                used[tgt] = 2
                break
    return used


def _normalise_pops(insns):
    """`call X` followed by pops of bx/cx/dx = argument cleanup: turn the first pop into `add sp, 2k` and the others into `add sp, 0`."""
    if id(insns) in _normalised:
        return
    _normalised.add(id(insns))
    n = len(insns)
    for x in insns:      # the compiler's `rep movs/stos/lods` is F2 (printed `repne` by IDA) as often as F3: same meaning for these instructions
        if x.pfx in ("repne", "repnz") and x.mn in ("movsb", "movsw", "stosb", "stosw", "lodsb", "lodsw"):
            x.pfx = "rep"
    i = 0
    while i < n - 1:
        if insns[i].mn == "call":
            k = 0
            while i + 1 + k < n and insns[i + 1 + k].mn == "pop" and insns[i + 1 + k].ops[0].strip() in ("bx", "cx", "dx") and not insns[i + 1 + k].label:
                k += 1
            if k:
                for j in range(k):
                    x = insns[i + 1 + j]
                    x.mn = "add"
                    x.ops = ["sp", str(2 * k if j == 0 else 0)]
                i += k
        i += 1


def _init(self, func, insns, labels, locs, tables, entry_insn):
    _normalise_pops(insns)
    # a function may run into the body of another one (tail chunks): that body's stack variables belong to this frame too
    try:
        procs = set(insns[i].proc for i in lift_handlers.reachable(insns, labels, tables, entry_insn))
    except Exception:
        procs = set()
    for p in procs:
        for k, v in _all_locs.get(p, {}).items():
            locs.setdefault(k, v)
    _orig_init(self, func, insns, labels, locs, tables, entry_insn)


decomp_exec.Evaluator.__init__ = _init


import re

import decomp
import decomp_out

_BP = re.compile(r"\[bp([+-])([0-9A-Fa-f]+)h?\]")
_orig_ctx_init = decomp_gen.Ctx.__init__


def _ctx_init(self):
    """IDA sometimes leaves stack accesses as raw `[bp+8]` / `[bp-58h]` (it gave up on the frame): name them after their offset (arg_N / var_N, same
    scheme as IDA) and register them as locals of the function, reusing a declared local that has the same offset."""
    _orig_ctx_init(self)
    # the compiler's 32 bit helpers pop their four argument words themselves (`retf 8`), no `add sp` follows the call
    import decomp_eval
    for _h in ("__aFlmul", "__aFldiv", "__aNldiv", "__aFuldiv", "__aFulrem"):
        decomp_eval.CALLSIG[_h] = {4}
    decomp_eval.CALLSIG["__aFlshl"] = {3}
    self.ret_used = _deeper_ret_used(self.insns, self.ret_used)
    _RET.clear()
    _RET.update(self.ret_used)
    _all_locs.clear()
    _all_locs.update(self.locs)
    for x in self.insns:
        if not x.proc:
            continue
        locs = self.locs.setdefault(x.proc, {})
        byoff = {v[1]: k for k, v in locs.items()}
        new = []
        for t in x.ops:
            def sub(m):
                off = int(m.group(2), 16) * (-1 if m.group(1) == "-" else 1)
                nm = byoff.get(off)
                if nm is None:
                    nm = ("arg_%X" % (off - 6)) if off >= 6 else ("var_%X" % (-off))
                    while nm in locs:
                        nm += "x"
                    locs[nm] = (2, off, None)
                    byoff[off] = nm
                return "[bp+%s]" % nm
            new.append(_BP.sub(sub, t))
        x.ops = new


decomp_gen.Ctx.__init__ = _ctx_init

_orig_R = decomp_out.Renderer.R


def _R(self, e, top=True):
    """a bare stack / code segment value (e.g. `push ss` for a pointer whose offset is not a plain local address) renders as a symbol"""
    if isinstance(e, tuple) and e and e[0] in ("sseg", "cseg"):
        return "SEG_" + e[0][:2].upper()
    if isinstance(e, tuple) and len(e) == 3 and e[0] in ("lt", "ge", "le", "gt"):
        # a signed comparison with a constant of 0x8000..0xFFFF means a negative number (`cmp ax, 0FFFFh / jl`): print it as one, `(int16)x >= 0xFFFF` is never true
        a, b = e[1], e[2]
        if isinstance(b, tuple) and len(b) == 2 and b[0] == "k" and 0x8000 <= b[1] <= 0xFFFF:
            b = ("k", b[1] - 0x10000)
        if isinstance(a, tuple) and len(a) == 2 and a[0] == "k" and 0x8000 <= a[1] <= 0xFFFF:
            a = ("k", a[1] - 0x10000)
        if (a, b) != (e[1], e[2]):
            e = (e[0], a, b)
    if isinstance(e, tuple) and len(e) == 3 and e[0] == "add" and getattr(self, "offmode", False) and (
            (isinstance(e[1], tuple) and e[1][0] == "addr") or (isinstance(e[2], tuple) and e[2][0] == "addr")):
        # `[bx + table]`: the symbol is the address of the table (the bare name of a Var would read its content as a number)
        def part(x):
            return self.names.addr(x[1]) if isinstance(x, tuple) and x and x[0] == "addr" else self.R(x, False)
        return "(%s + %s)" % (part(e[1]), part(e[2]))
    if isinstance(e, tuple) and len(e) == 3 and e[0] in decomp_out.UNSIGNED:
        # an unsigned (carry / borrow) comparison of 16 bit values: temporaries and call results here are wider than a register (the merged dx:ax of a call), so both sides are cut to 16 bits
        def side(x):
            r = self.R(x, False)
            return r if (isinstance(x, tuple) and x[0] == "k") else "(uint16)(%s)" % r
        return "%s %s %s" % (side(e[1]), decomp_out.CMPOP[e[0]], side(e[2]))
    if isinstance(e, tuple) and len(e) == 4 and e[0] in ("udiv32", "umod32"):
        return "((uint16_t)(((((uint32_t)(uint16_t)(%s)) << 16) | (uint16_t)(%s)) %s (uint16_t)(%s)))" % (self.R(e[3], False), self.R(e[1], False), "/" if e[0] == "udiv32" else "%", self.R(e[2], False))
    if isinstance(e, tuple) and len(e) == 3 and e[0] == "mulhi":        # dx after `mul r16`: the high word of the 32-bit product
        return "((((uint32_t)(uint16_t)(%s) * (uint16_t)(%s)) >> 16) & 0xFFFF)" % (self.R(e[1], False), self.R(e[2], False))
    return _orig_R(self, e, top)


decomp_out.Renderer.R = _R

# a function returns dx:ax when its callers use dx (Xanth had a fixed table of such functions)
decomp_out.Names.returns_far = lambda self, name: _RET.get(name, 0) == 2

import decomp_emit

# every 16-bit word of a call is one argument (a far pointer = offset word, segment word): Xanth merged such pairs into one value, which loses information here
decomp_emit.pack_args = lambda args, null_ok=False: list(args)
# two stores into the halves of a far pointer variable stay two stores (Xanth merged them into one and dropped the segment half)
decomp_emit.pair_far_sets = lambda f: None


# code IDA did not turn into a function (it follows the `endp` of the previous function, without a label): (the first instructions, name of the function to create).
# The function ends at the first `retf` after its start.
_NL = chr(10)
ORPHAN_PROCS = []      # (gatemain.idb has these functions since create_orphan_functions.py ran)


# orphan code that starts at a label (referenced by a `jmp far ptr` of an RTLink thunk) and runs up to the next procedure: label -> function name
ORPHAN_LABELS = [("loc_69E59", "sub_69E59")]
_NL = chr(10)
_BS = chr(92)
_PROC_RE = re.compile("^" + _BS + "S+" + _BS + "s+proc (?:near|far)", re.M)


def _add_orphan_procs(text):
    for label, name in ORPHAN_LABELS:
        m = re.search("^" + label + ":[^" + _NL + "]*" + _NL, text, re.M)
        if not m:
            continue
        nxt = _PROC_RE.search(text, m.end())
        end = nxt.start() if nxt else len(text)
        sep = text.rfind("; ----", m.end(), end)          # the separator lines before the next procedure stay outside
        cut = text.rfind(_NL, m.end(), sep) + 1 if sep > 0 else end
        body = text[m.end():cut]
        text = text[:m.start()] + name + " proc far" + _NL + body + name + " endp" + _NL + text[cut:]
        text = re.sub(_BS + "b" + label + _BS + "b", name, text)
    # `jmp short near ptr unk_69ED9` jumps to a lone retf byte (0CBh) that IDA left as data
    text = re.sub("jmp" + _BS + "s+short near ptr unk_69ED9", "retf", text)
    return text


def set_asm(path):
    """points the decompiler at an IDA listing; a patched copy is used: IDA's switch default labels (`def_XXXXX`) become `loc_def_XXXXX`, because the loader
    only follows labels that start with `loc` (a `ja def_...` was taken for a jump out of the function and the function failed with KeyError None)"""
    import tempfile
    src = os.path.abspath(path)
    dst = os.path.join(tempfile.gettempdir(), "gw_patched_" + os.path.basename(src))
    if not os.path.exists(dst) or os.path.getmtime(dst) < os.path.getmtime(src):
        text = open(src, encoding="utf-8", errors="replace").read()
        text = re.sub(r"\bdef_([0-9A-Fa-f]+)\b", r"loc_def_\1", text)
        text = _add_orphan_procs(text)
        open(dst, "w", encoding="utf-8", newline="\n").write(text)
    lift_handlers.ASM = dst


_orig_mem_expr = decomp_exec.Evaluator.mem_expr


def _mem_expr(self, st, op, blk, size):
    """`[bp+si+var_74]` (an element of a local array): the address of the local plus the index register, read through the stack segment"""
    nm = op.sym.lstrip("-") if op.sym else None
    if "bp" in op.base and len(op.base) > 1 and nm is not None and nm in self.locs and op.seg in (None, "ss"):
        off = ("addrof", ("loc", nm, 0, self.locs[nm][0] or 2))
        if op.disp:
            off = decomp_exec.simp(("add", off, decomp_exec.K(op.disp)))
        for b in op.base:
            if b != "bp":
                off = decomp_exec.simp(("add", off, self.reg_get16(st, b, blk)))
        return ("mem", ("sseg",), off, size or self.locs[nm][0] or 2)
    return _orig_mem_expr(self, st, op, blk, size)


decomp_exec.Evaluator.mem_expr = _mem_expr


_orig_ret_text = decomp_emit.Emitter.ret_text


def _ret_text(self, ax, dx):
    """a function that returns dx:ax with dx = the data segment hands back a far pointer: the offset alone would lose the segment word (callers split the result)"""
    if not self.rets_void and ax is not None and dx == ("dseg",) and not (ax == decomp_exec.K(0)):
        return "return DSEGFAR(%s);" % self.rn.R(ax)
    return _orig_ret_text(self, ax, dx)


decomp_emit.Emitter.ret_text = _ret_text


_orig_operand_size = decomp_exec.Evaluator.operand_size


def _operand_size(self, text, other_text=None):
    """`mul es:byte_4DF3E`: a memory operand named after a byte variable is a byte operand even when the listing has no `byte ptr`"""
    r = _orig_operand_size(self, text, other_text)
    if r is None and re.search(r"(?<![A-Za-z0-9_])byte_[0-9A-Fa-f]+", text) and not re.search(r"(?<![A-Za-z_])(?:ax|bx|cx|dx|si|di|bp|sp)(?![A-Za-z_])", text.split("[")[0]):
        return 1
    return r


decomp_exec.Evaluator.operand_size = _operand_size
