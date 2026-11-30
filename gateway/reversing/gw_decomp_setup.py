"""
Common setup for running Xanth's decompiler on the Early-engine games' disassembly, WITHOUT modifying the Xanth files: points
lift_handlers.ASM at the requested .asm and adds the 8086 idioms of the Microsoft C compiler's large-model code that Xanth's code never
needed. Import this module before decomp_gen / decomp_emit.

Patches:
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
_argv = sys.argv
sys.argv = [sys.argv[0]]
import lift_handlers
import decomp_exec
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


def set_asm(path):
    lift_handlers.ASM = os.path.abspath(path)
