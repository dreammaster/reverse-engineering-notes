"""
Common setup for running Xanth's decompiler on the Early-engine games' disassembly, WITHOUT modifying the Xanth files: points
lift_handlers.ASM at the requested .asm and adds the 8086 idioms of the Microsoft C compiler's large-model code that Xanth's code never
needed. Import this module before decomp_gen / decomp_emit.

Patches:
  * decomp_gen is loaded from source with one fix: phi registers `si`/`sp` were taken for stack slots `s<N>`.
  * raw `[bp+8]` / `[bp-58h]` operands (IDA frame analysis gave up) are renamed to arg_N / var_N and registered as locals.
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
XANTH_SCRIPTS = os.path.normpath(os.path.join(HERE, "..", "..", "xanth", "reversing", "scripts"))
if XANTH_SCRIPTS not in sys.path:
    sys.path.insert(0, XANTH_SCRIPTS)
import types


def _load_patched(name, replacements):
    """import a Xanth script module from its (unmodified) source with textual fixes applied in memory"""
    path = os.path.join(XANTH_SCRIPTS, name + ".py")
    src = open(path, encoding="utf-8").read()
    for old, new in replacements:
        assert old in src, (name, old)
        src = src.replace(old, new)
    mod = types.ModuleType(name)
    mod.__file__ = path
    sys.modules[name] = mod
    exec(compile(src, path, "exec"), mod.__dict__)
    return mod


_argv = sys.argv
sys.argv = [sys.argv[0]]
import lift_handlers
import decomp_exec
# phi resolution: a register called `si` / `sp` was mistaken for the stack slot `s<N>` ("invalid literal for int()")
decomp_gen = _load_patched("decomp_gen", [('if reg.startswith("s"):', 'if reg.startswith("s") and reg[1:].isdigit():')])
sys.argv = _argv

CSEG = ("cseg",)
_orig_call = decomp_exec.Evaluator.call


def _call(self, st, stmts, x, blk):
    near = "near ptr" in x.ops[0]
    had_cs = near and bool(st.stack) and st.stack[-1] == CSEG
    n0 = len(stmts)
    _orig_call(self, st, stmts, x, blk)
    if had_cs:
        for k in range(len(stmts) - 1, n0 - 1, -1):
            st_ = stmts[k]
            if st_[0] == "call" and st_[3] and st_[3][0] == CSEG:
                stmts[k] = st_[:3] + (st_[3][1:],) + st_[4:]
                break


decomp_exec.Evaluator.call = _call

_normalised = set()
_orig_init = decomp_exec.Evaluator.__init__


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
    return _orig_R(self, e, top)


decomp_out.Renderer.R = _R


def set_asm(path):
    lift_handlers.ASM = os.path.abspath(path)
