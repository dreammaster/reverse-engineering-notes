"""
Helpers shared by the porting scripts (run inside idat; see README.md).

All three IDA-side scripts read and write JSON files in a work directory:
    CADAVER_WORK  (default: ida_scripts/port/work)
"""
import json
import os
import re
import sys

import idautils
import ida_bytes
import ida_funcs
import ida_name
import ida_segment
import ida_ua
import idc

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
WORK = os.environ.get("CADAVER_WORK") or os.path.join(HERE, "work")
os.makedirs(WORK, exist_ok=True)


def wpath(name):
    return os.path.join(WORK, name)


def code_range():
    """[lo, hi): the code of the image, up to the start of the data segment (seg002 in every IDB here)."""
    return 0x10000, data_base()


def data_base():
    """Linear address of ds:0 (the first data segment, 'seg002'; paragraph 1F17 in Cadaver 1, 1F1C in Cadaver 2)."""
    for i in range(ida_segment.get_segm_qty()):
        s = ida_segment.getnseg(i)
        if ida_segment.get_segm_name(s) == "seg002":
            return s.start_ea
    raise RuntimeError("no seg002")


def data_para():
    return data_base() >> 4


def masked(ea, maxlen=40, limit=None):
    """(bytes, mask) of whole instructions from ea (at most maxlen bytes, and not past ea+limit).
    Operand bytes that move between the builds (near targets, direct addresses, 16-bit displacements
    and 16-bit immediates >= 100h) are masked off."""
    out = bytearray()
    mask = []
    pos = ea
    while len(out) < maxlen and (limit is None or pos < ea + limit):
        insn = ida_ua.insn_t()
        n = ida_ua.decode_insn(insn, pos)
        if n == 0:
            break
        b = bytearray(ida_bytes.get_bytes(pos, n))
        m = [True] * n
        for op in insn.ops:
            if op.type == ida_ua.o_void:
                break
            if op.offb == 0:
                continue
            o = op.offb
            if op.type in (ida_ua.o_near, ida_ua.o_far):
                for k in range(o, n):
                    m[k] = False
            elif op.type == ida_ua.o_mem:
                for k in range(o, min(o + 2, n)):
                    m[k] = False
            elif op.type == ida_ua.o_displ:
                if (b[o - 1] >> 6) == 2:
                    for k in range(o, min(o + 2, n)):
                        m[k] = False
            elif op.type == ida_ua.o_imm and op.dtype == ida_ua.dt_word and (op.value & 0xFFFF) >= 0x100:
                for k in range(o, min(o + 2, n)):
                    m[k] = False
        out += b
        mask += m
        pos += n
    return bytes(out), mask


def to_regex(b, mask):
    return re.compile(b"".join(re.escape(bytes([x])) if mk else b"." for x, mk in zip(b, mask)), re.DOTALL)


def sig_str(b, mask, n=16):
    return " ".join(("%02X" % x) if mk else "??" for x, mk in list(zip(b, mask))[:n])


def segoff(ea):
    for i in range(ida_segment.get_segm_qty()):
        s = ida_segment.getnseg(i)
        if s.start_ea <= ea < s.end_ea:
            return "%04X:%04X" % (s.sel, ea - s.sel * 16)
    return ""


def mem_operands(insn, ea):
    """Per operand: the direct-memory / 16-bit-displacement address, else -1."""
    out = []
    for op in insn.ops:
        if op.type == ida_ua.o_void:
            break
        if op.type == ida_ua.o_mem:
            out.append(op.addr)
        elif op.type == ida_ua.o_displ and (ida_bytes.get_byte(ea + op.offb - 1) >> 6) == 2:
            out.append(op.addr)
        else:
            out.append(-1)
    return out


def imm_operands(insn):
    return [(op.value & 0xFFFF) if (op.type == ida_ua.o_imm and op.dtype == ida_ua.dt_word) else -1
            for op in insn.ops if op.type != ida_ua.o_void]
