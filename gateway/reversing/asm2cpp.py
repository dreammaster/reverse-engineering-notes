#!/usr/bin/env python3
"""asm2cpp: translates the hand written 8086 routines of the original program (the graphics library, the picture decoder, the sound driver ...) to C++.

The interpreter of src/gateway/cpu86.cpp runs these routines on the registers, flags and memory helpers of src/gateway/cpu86_ops.h.  This tool decodes the
same machine code (from the loaded image: `GW_IMAGEOUT=<file> gw_extract ...`) and writes one C++ function per routine that executes every instruction with
the very same helpers, so that the result is bit-for-bit what the interpreter computes (registers, flags, memory, port and interrupt calls), without decoding
at run time:

    asm2cpp.py --image image.bin --segments ida_scripts/segments.tsv --entries entries.txt --out emu_trans.cpp

entries.txt: one routine per line: <linear address hex> [name]; lines "E<hex>" / "J<hex>" / "I<hex>" of a GW_EMUCOV file are entries / jump table targets /
executed instructions found by running the interpreter (indirect calls and jumps cannot be found by looking at the code).

Calls: `call` goes through callNear/callFar of cpu86.cpp (bridge to generated and host functions, else the translated or interpreted routine), `ret` pops the
return address and returns from the C++ function.  A routine that jumps into another routine (jmp far, indirect jmp) continues there with jumpTo().  The
stack is the emulated one, so routines that share their frame with callees or tail jump with a live frame work unchanged.

Routines with an instruction that is not translated (or code that cannot be followed) are left to the interpreter and listed on stderr.
"""
import argparse
import re
import sys

REG16 = ["ax", "cx", "dx", "bx", "sp", "bp", "si", "di"]
SEGR = ["es", "cs", "ss", "ds"]


class Untranslatable(Exception):
    pass


class Image:
    def __init__(self, path):
        self.data = open(path, "rb").read()

    def b(self, ea):
        return self.data[ea]

    def w(self, ea):
        return self.data[ea] | (self.data[ea + 1] << 8)


class Operand:
    """a decoded r/m operand: a register or memory (segment expression, offset expression)"""

    def __init__(self, reg=None, seg=None, off=None, seg_is_stack=False, rm=0, mod=0):
        self.reg = reg
        self.seg = seg
        self.off = off
        self.rm = rm
        self.mod = mod

    def is_reg(self):
        return self.reg is not None


class Insn:
    def __init__(self, ea, length, stmts, kind="seq", targets=None, next_ea=None):
        self.ea = ea
        self.len = length
        self.stmts = stmts            # list of C++ statements
        self.kind = kind              # seq jcc jmp ret stop
        self.targets = targets or []  # linear addresses of labels it jumps to
        self.next_ea = next_ea


class Decoder:
    def __init__(self, img, cs_para):
        self.img = img
        self.csbase = cs_para << 4

    # --- raw fetch
    def u8(self):
        v = self.img.b(self.pos)
        self.pos += 1
        return v

    def s8(self):
        v = self.u8()
        return v - 256 if v >= 128 else v

    def u16(self):
        v = self.img.w(self.pos)
        self.pos += 2
        return v

    def s16(self):
        v = self.u16()
        return v - 65536 if v >= 32768 else v

    def ip_of(self, ea):
        """the offset of a linear address relative to the code segment register at run time (the same code is called with different segment values)"""
        return "(uint16_t)(0x%05X - (c.cs << 4))" % ea

    # --- operands
    def modrm(self, modrm, segov):
        mod, rm = modrm >> 6, modrm & 7
        if mod == 3:
            return Operand(reg=rm, rm=rm, mod=mod)
        defseg = "c.ds"
        if rm == 0:
            off = "c.bx + c.si"
        elif rm == 1:
            off = "c.bx + c.di"
        elif rm == 2:
            off = "c.bp + c.si"
            defseg = "c.ss"
        elif rm == 3:
            off = "c.bp + c.di"
            defseg = "c.ss"
        elif rm == 4:
            off = "c.si"
        elif rm == 5:
            off = "c.di"
        elif rm == 6:
            if mod == 0:
                off = "0x%04X" % self.u16()
            else:
                off = "c.bp"
                defseg = "c.ss"
        else:
            off = "c.bx"
        if mod == 1:
            d = self.s8()
            if d:
                off += " %s 0x%X" % ("+" if d > 0 else "-", abs(d))
        elif mod == 2:
            d = self.u16()
            if d:
                off += " + 0x%04X" % d
        seg = {0: "c.es", 1: "c.cs", 2: "c.ss", 3: "c.ds"}[segov] if segov is not None else defseg
        if re.fullmatch(r"0x[0-9A-F]+", off):
            offe = off
        else:
            offe = "(uint16_t)(%s)" % off
        return Operand(seg=seg, off=offe, rm=rm, mod=mod)

    # statement helpers: a memory operand is evaluated once into o_ (block scope)
    @staticmethod
    def pre(op):
        return "" if op.is_reg() else "uint16_t o_ = %s; " % op.off

    @staticmethod
    def get(op, bits):
        if op.is_reg():
            return ("reg8(%d)" % op.reg) if bits == 8 else "c.%s" % REG16[op.reg]
        return ("rb(%s, o_)" if bits == 8 else "rw(%s, o_)") % op.seg

    @staticmethod
    def put(op, bits, val):
        if op.is_reg():
            if bits == 8:
                return "reg8(%d) = (uint8_t)(%s);" % (op.reg, val)
            return "c.%s = (uint16_t)(%s);" % (REG16[op.reg], val)
        return ("wb(%s, o_, (uint8_t)(%s));" if bits == 8 else "ww(%s, o_, (uint16_t)(%s));") % (op.seg, val)

    @staticmethod
    def getreg(i, bits):
        return ("reg8(%d)" % i) if bits == 8 else "c.%s" % REG16[i]

    @staticmethod
    def putreg(i, bits, val):
        if bits == 8:
            return "reg8(%d) = (uint8_t)(%s);" % (i, val)
        return "c.%s = (uint16_t)(%s);" % (REG16[i], val)

    @staticmethod
    def blk(op, body):
        """wraps the statements in a block (a memory operand is evaluated once into o_; a goto must not jump over a declaration)"""
        return ["{ %s%s }" % (Decoder.pre(op), " ".join(body))]

    # --- the instruction
    def decode(self, ea):
        img = self.img
        self.pos = ea
        segov = None
        rep = 0
        # prefixes
        while True:
            op = self.u8()
            if op == 0x26:
                segov = 0
            elif op == 0x2E:
                segov = 1
            elif op == 0x36:
                segov = 2
            elif op == 0x3E:
                segov = 3
            elif op == 0xF2:
                rep = 1
            elif op == 0xF3:
                rep = 2
            elif op == 0xF0:
                pass
            else:
                break
        S = []
        kind = "seq"
        targets = []

        def done(stmts, kind="seq", targets=None):
            return Insn(ea, self.pos - ea, stmts, kind, targets or [], self.pos)

        def dseg():
            return {0: "c.es", 1: "c.cs", 2: "c.ss", 3: "c.ds"}[segov] if segov is not None else "c.ds"

        if op < 0x40 and (op & 7) < 6:
            aluop, form = op >> 3, op & 7
            bits = 16 if form & 1 else 8
            if form < 4:
                modrm = self.u8()
                o = self.modrm(modrm, segov)
                r = (modrm >> 3) & 7
                if form < 2:
                    e = "alu(%d, %s, %s, %d)" % (aluop, self.get(o, bits), self.getreg(r, bits), bits)
                    if aluop != 7:
                        S = self.blk(o, ["uint32_t r_ = %s; %s" % (e, self.put(o, bits, "r_"))])
                    else:
                        S = self.blk(o, ["%s;" % e])
                else:
                    e = "alu(%d, %s, %s, %d)" % (aluop, self.getreg(r, bits), self.get(o, bits), bits)
                    if aluop != 7:
                        S = self.blk(o, ["uint32_t r_ = %s; %s" % (e, self.putreg(r, bits, "r_"))])
                    else:
                        S = self.blk(o, ["%s;" % e])
            elif form == 4:
                imm = self.u8()
                if aluop != 7:
                    S = ["reg8(0) = (uint8_t)alu(%d, c.ax & 0xFF, 0x%02X, 8);" % (aluop, imm)]
                else:
                    S = ["alu(7, c.ax & 0xFF, 0x%02X, 8);" % imm]
            else:
                imm = self.u16()
                if aluop != 7:
                    S = ["c.ax = (uint16_t)alu(%d, c.ax, 0x%04X, 16);" % (aluop, imm)]
                else:
                    S = ["alu(7, c.ax, 0x%04X, 16);" % imm]
            return done(S)
        if op in (0x06, 0x0E, 0x16, 0x1E):
            return done(["push(c.%s);" % SEGR[(op >> 3) & 3]])
        if op in (0x07, 0x17, 0x1F):
            return done(["c.%s = pop();" % SEGR[(op >> 3) & 3]])
        if 0x40 <= op <= 0x4F:
            r = op & 7
            fn = "doAdd" if op < 0x48 else "doSub"
            return done(["{ bool oc_ = c.cf; c.%s = (uint16_t)%s(c.%s, 1, 0, 16); c.cf = oc_; }" % (REG16[r], fn, REG16[r])])
        if 0x50 <= op <= 0x57:
            return done(["push(c.%s);" % REG16[op & 7]])
        if 0x58 <= op <= 0x5F:
            return done(["c.%s = pop();" % REG16[op & 7]])
        if 0x70 <= op <= 0x7F:
            d = self.s8()
            t = self.pos + d
            return done(["if (cond(%d)) goto L_%05X;" % (op & 15, t)], "jcc", [t])
        if 0xB0 <= op <= 0xB7:
            return done(["reg8(%d) = 0x%02X;" % (op & 7, self.u8())])
        if 0xB8 <= op <= 0xBF:
            return done(["c.%s = 0x%04X;" % (REG16[op & 7], self.u16())])
        if 0x91 <= op <= 0x97:
            r = REG16[op & 7]
            return done(["{ uint16_t t_ = c.ax; c.ax = c.%s; c.%s = t_; }" % (r, r)])
        if 0xD8 <= op <= 0xDF:
            modrm = self.u8()
            self.modrm(modrm, segov)
            return done(["/* fpu escape: not emulated */"])
        if op == 0x60:
            return done(["{ uint16_t sp0_ = c.sp; push(c.ax); push(c.cx); push(c.dx); push(c.bx); push(sp0_); push(c.bp); push(c.si); push(c.di); }"])
        if op == 0x61:
            return done(["c.di = pop(); c.si = pop(); c.bp = pop(); pop(); c.bx = pop(); c.dx = pop(); c.cx = pop(); c.ax = pop();"])
        if op == 0x68:
            return done(["push(0x%04X);" % self.u16()])
        if op == 0x6A:
            return done(["push(0x%04X);" % (self.s8() & 0xFFFF)])
        if op in (0x69, 0x6B):
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            imm = self.s16() if op == 0x69 else self.s8()
            S = self.blk(o, ["{ int32_t r_ = (int16_t)%s * %d; %s c.cf = c.of = r_ != (int16_t)r_; }" % (self.get(o, 16), imm, self.putreg((modrm >> 3) & 7, 16, "(uint32_t)r_"))])
            return done(S)
        if op in (0x6C, 0x6D, 0x6E, 0x6F):
            return done(["g_segOverride = %d; stringOp(0x%02X, %d, %d);" % (segov if segov is not None else -1, op, 2 if rep else 0, 16 if op & 1 else 8)])
        if op in (0x80, 0x81, 0x82, 0x83):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            if op == 0x81:
                imm = self.u16()
            elif op == 0x83:
                imm = self.s8() & 0xFFFF
            else:
                imm = self.u8()
            if bits == 8:
                imm &= 0xFF
            aluop = (modrm >> 3) & 7
            if aluop != 7:
                S = self.blk(o, ["uint32_t r_ = alu(%d, %s, 0x%X, %d); %s" % (aluop, self.get(o, bits), imm, bits, self.put(o, bits, "r_"))])
            else:
                S = self.blk(o, ["alu(7, %s, 0x%X, %d);" % (self.get(o, bits), imm, bits)])
            return done(S)
        if op in (0x84, 0x85):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            S = self.blk(o, ["doLogic(%s & %s, %d);" % (self.get(o, bits), self.getreg((modrm >> 3) & 7, bits), bits)])
            return done(S)
        if op in (0x86, 0x87):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            r = (modrm >> 3) & 7
            S = self.blk(o, ["uint32_t a_ = %s, b_ = %s; %s %s" % (self.get(o, bits), self.getreg(r, bits), self.put(o, bits, "b_"), self.putreg(r, bits, "a_"))])
            return done(S)
        if op in (0x88, 0x89):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            S = self.blk(o, [self.put(o, bits, self.getreg((modrm >> 3) & 7, bits))])
            return done(S)
        if op in (0x8A, 0x8B):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            S = self.blk(o, [self.putreg((modrm >> 3) & 7, bits, self.get(o, bits))])
            return done(S)
        if op == 0x8C:
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            S = self.blk(o, [self.put(o, 16, "c.%s" % SEGR[(modrm >> 3) & 3])])
            return done(S)
        if op == 0x8D:
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            if o.is_reg():
                raise Untranslatable("lea with a register operand")
            r = (modrm >> 3) & 7
            st = "c.%s = %s;" % (REG16[r], o.off)
            if r == 6:
                rm = modrm & 7
                isstack = (modrm >> 6) != 3 and (rm == 2 or rm == 3 or (rm == 6 and (modrm >> 6) != 0))
                st += " g_siIsStack = %s; g_stackSi = c.si;" % ("true" if isstack else "false")
            return done([st])
        if op == 0x8E:
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            S = self.blk(o, ["c.%s = (uint16_t)%s;" % (SEGR[(modrm >> 3) & 3], self.get(o, 16))])
            return done(S)
        if op == 0x8F:
            modrm = self.u8()
            # the interpreter pops first, then decodes the address (which may use sp)
            o = self.modrm(modrm, segov)
            if o.is_reg():
                return done(["{ uint16_t v_ = pop(); %s }" % self.put(o, 16, "v_")])
            return done(["{ uint16_t v_ = pop(); uint16_t o_ = %s; ww(%s, o_, v_); }" % (o.off, o.seg)])
        if op == 0x90 or op == 0x9B:
            return done([])
        if op == 0x98:
            return done(["c.ax = (uint16_t)(int16_t)(int8_t)c.ax;"])
        if op == 0x99:
            return done(["c.dx = (c.ax & 0x8000) ? 0xFFFF : 0;"])
        if op == 0x9A:
            off = self.u16()
            seg = self.u16()
            return done(["callFar(0x%04X, 0x%04X, %s);" % (seg, off, self.ip_of(self.pos))])
        if op == 0x9C:
            return done(["push(packFlags());"])
        if op == 0x9D:
            return done(["unpackFlags(pop());"])
        if op == 0x9E:
            return done(["{ uint8_t f_ = reg8(4); c.cf = f_ & 1; c.pf = f_ & 4; c.af = f_ & 0x10; c.zf = f_ & 0x40; c.sf = f_ & 0x80; }"])
        if op == 0x9F:
            return done(["reg8(4) = (uint8_t)(packFlags() & 0xFF);"])
        if op in (0xA0, 0xA1, 0xA2, 0xA3):
            off = self.u16()
            sg = dseg()
            S = {0xA0: "reg8(0) = rb(%s, 0x%04X);", 0xA1: "c.ax = rw(%s, 0x%04X);", 0xA2: "wb(%s, 0x%04X, (uint8_t)c.ax);", 0xA3: "ww(%s, 0x%04X, c.ax);"}[op] % (sg, off)
            return done([S])
        if op in (0xA4, 0xA5, 0xA6, 0xA7, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF):
            return done(["g_segOverride = %d; stringOp(0x%02X, %d, %d);" % (segov if segov is not None else -1, op, rep, 16 if op & 1 else 8)])
        if op == 0xA8:
            return done(["doLogic((c.ax & 0xFF) & 0x%02X, 8);" % self.u8()])
        if op == 0xA9:
            return done(["doLogic(c.ax & 0x%04X, 16);" % self.u16()])
        if op in (0xC0, 0xC1, 0xD0, 0xD1, 0xD2, 0xD3):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            if op in (0xC0, 0xC1):
                count = "%d" % self.u8()
            else:
                count = "(c.cx & 0xFF)" if op & 2 else "1"
            S = self.blk(o, ["{ uint32_t v_ = %s; uint32_t r_ = shiftOp(%d, v_, %s, %d); %s }" % (self.get(o, bits), (modrm >> 3) & 7, count, bits, self.put(o, bits, "r_"))])
            return done(S)
        if op == 0xC2:
            n = self.u16()
            return done(["c.ip = pop(); c.sp = (uint16_t)(c.sp + %d); return;" % n], "ret")
        if op == 0xC3:
            return done(["c.ip = pop(); return;"], "ret")
        if op in (0xC4, 0xC5):
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            if o.is_reg():
                raise Untranslatable("les/lds with a register operand")
            r = (modrm >> 3) & 7
            S = self.blk(o, ["{ uint16_t off_ = rw(%s, o_), seg_ = rw(%s, (uint16_t)(o_ + 2)); c.%s = off_; c.%s = seg_; }" % (o.seg, o.seg, REG16[r], "es" if op == 0xC4 else "ds")])
            return done(S)
        if op in (0xC6, 0xC7):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            imm = self.u8() if bits == 8 else self.u16()
            S = self.blk(o, [self.put(o, bits, "0x%X" % imm)])
            return done(S)
        if op == 0xC8:
            raise Untranslatable("enter")
        if op == 0xC9:
            return done(["c.sp = c.bp; c.bp = pop();"])
        if op == 0xCA:
            n = self.u16()
            return done(["c.ip = pop(); c.cs = pop(); c.sp = (uint16_t)(c.sp + %d); return;" % n], "ret")
        if op == 0xCB:
            return done(["c.ip = pop(); c.cs = pop(); return;"], "ret")
        if op == 0xCD:
            return done(["softInt(%d);" % self.u8()])
        if op == 0xCC:
            return done(["softInt(3);"])
        if op == 0xCF:
            return done(["c.ip = pop(); c.cs = pop(); unpackFlags(pop()); return;"], "ret")
        if op == 0xD7:
            return done(["reg8(0) = rb(%s, (uint16_t)(c.bx + (c.ax & 0xFF)));" % dseg()])
        if op in (0xE0, 0xE1, 0xE2):
            d = self.s8()
            t = self.pos + d
            take = "c.cx != 0"
            if op == 0xE0:
                take += " && !c.zf"
            elif op == 0xE1:
                take += " && c.zf"
            return done(["c.cx = (uint16_t)(c.cx - 1); if (%s) goto L_%05X;" % (take, t)], "jcc", [t])
        if op == 0xE3:
            d = self.s8()
            t = self.pos + d
            return done(["if (c.cx == 0) goto L_%05X;" % t], "jcc", [t])
        if op == 0xE4:
            return done(["reg8(0) = hwIn(0x%02X);" % self.u8()])
        if op == 0xE5:
            p = self.u8()
            return done(["c.ax = (uint16_t)(hwIn(0x%02X) | (hwIn(0x%02X) << 8));" % (p, (p + 1) & 0xFF)])
        if op == 0xE6:
            return done(["hwOut(0x%02X, (uint8_t)c.ax);" % self.u8()])
        if op == 0xE7:
            p = self.u8()
            return done(["hwOut(0x%02X, (uint8_t)c.ax); hwOut(0x%02X, (uint8_t)(c.ax >> 8));" % (p, (p + 1) & 0xFF)])
        if op == 0xE8:
            d = self.s16()
            nxt = self.pos
            target = self.ip_of(nxt + d)
            # `push cs` before an `E8 rel16` (the interpreter looks at the byte 4 before the end of the instruction)
            csp = img.b(nxt - 4) == 0x0E
            return done(["callNear(%s, %s, %s);" % (target, self.ip_of(nxt), "true" if csp else "false")])
        if op == 0xE9:
            d = self.s16()
            t = self.pos + d
            return done(["goto L_%05X;" % t], "jmp", [t])
        if op == 0xEA:
            off = self.u16()
            seg = self.u16()
            return done(["jumpTo(0x%04X, 0x%04X, spl); return;" % (seg, off)], "tail")
        if op == 0xEB:
            d = self.s8()
            t = self.pos + d
            return done(["goto L_%05X;" % t], "jmp", [t])
        if op == 0xEC:
            return done(["reg8(0) = hwIn(c.dx);"])
        if op == 0xED:
            return done(["c.ax = (uint16_t)(hwIn(c.dx) | (hwIn((uint16_t)(c.dx + 1)) << 8));"])
        if op == 0xEE:
            return done(["hwOut(c.dx, (uint8_t)c.ax);"])
        if op == 0xEF:
            return done(["hwOut(c.dx, (uint8_t)c.ax); hwOut((uint16_t)(c.dx + 1), (uint8_t)(c.ax >> 8));"])
        if op == 0xF5:
            return done(["c.cf = !c.cf;"])
        if op == 0xF8:
            return done(["c.cf = false;"])
        if op == 0xF9:
            return done(["c.cf = true;"])
        if op == 0xFA:
            return done(["c.ifl = false;"])
        if op == 0xFB:
            return done(["c.ifl = true;"])
        if op == 0xFC:
            return done(["c.df = false;"])
        if op == 0xFD:
            return done(["c.df = true;"])
        if op in (0xF6, 0xF7):
            bits = 16 if op & 1 else 8
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            sub = (modrm >> 3) & 7
            if sub in (0, 1):
                imm = self.u8() if bits == 8 else self.u16()
                S = self.blk(o, ["doLogic(%s & 0x%X, %d);" % (self.get(o, bits), imm, bits)])
            elif sub == 2:
                S = self.blk(o, [self.put(o, bits, "~%s" % self.get(o, bits))])
            elif sub == 3:
                S = self.blk(o, ["{ uint32_t v_ = %s; uint32_t r_ = doSub(0, v_, 0, %d); c.cf = v_ != 0; %s }" % (self.get(o, bits), bits, self.put(o, bits, "r_"))])
            else:
                S = self.blk(o, ["if (!mulDiv(%d, %d, %s)) return;" % (sub, bits, self.get(o, bits))])
            return done(S)
        if op == 0xFE:
            modrm = self.u8()
            o = self.modrm(modrm, segov)
            fn = "doAdd" if ((modrm >> 3) & 7) == 0 else "doSub"
            if ((modrm >> 3) & 7) > 1:
                raise Untranslatable("bad FE group")
            S = self.blk(o, ["{ bool oc_ = c.cf; uint32_t v_ = %s(%s, 1, 0, 8); c.cf = oc_; %s }" % (fn, self.get(o, 8), self.put(o, 8, "v_"))])
            return done(S)
        if op == 0xFF:
            modrm = self.u8()
            sub = (modrm >> 3) & 7
            if sub in (0, 1):
                o = self.modrm(modrm, segov)
                fn = "doAdd" if sub == 0 else "doSub"
                S = self.blk(o, ["{ bool oc_ = c.cf; uint32_t v_ = %s(%s, 1, 0, 16); c.cf = oc_; %s }" % (fn, self.get(o, 16), self.put(o, 16, "v_"))])
                return done(S)
            if sub == 2:
                o = self.modrm(modrm, segov)
                S = self.blk(o, ["{ uint16_t t_ = (uint16_t)%s; callNear(t_, %s, false); }" % (self.get(o, 16), self.ip_of(self.pos))])
                return done(S)
            if sub == 3:
                o = self.modrm(modrm, segov)
                if o.is_reg():
                    raise Untranslatable("far call through a register")
                S = self.blk(o, ["{ uint16_t off_ = rw(%s, o_), seg_ = rw(%s, (uint16_t)(o_ + 2)); callFar(seg_, off_, %s); }" % (o.seg, o.seg, self.ip_of(self.pos))])
                return done(S)
            if sub == 4:
                o = self.modrm(modrm, segov)
                ins = done([], "indjmp")
                ins.o = o
                ins.expr = "uint16_t t_ = (uint16_t)%s;" % self.get(o, 16)
                ins.bytes = (modrm, img.b(ea + 2 + (1 if segov is not None else 0)) if False else None)
                mod, rm = modrm >> 6, modrm & 7
                disp = None
                if mod == 2 or (mod == 0 and rm == 6):
                    disp = img.w(self.pos - 2)
                elif mod == 1:
                    disp = img.b(self.pos - 1)
                ins.disp = disp
                ins.segov = segov
                return ins
            if sub == 5:
                o = self.modrm(modrm, segov)
                if o.is_reg():
                    raise Untranslatable("far jump through a register")
                S = self.blk(o, ["{ uint16_t off_ = rw(%s, o_), seg_ = rw(%s, (uint16_t)(o_ + 2)); jumpTo(seg_, off_, spl); return; }" % (o.seg, o.seg)])
                return done(S, "tail")
            if sub == 6:
                o = self.modrm(modrm, segov)
                S = self.blk(o, ["push((uint16_t)%s);" % self.get(o, 16)])
                return done(S)
            raise Untranslatable("bad FF group")
        raise Untranslatable("opcode %02X" % op)


def segment_of(ea, segs):
    """the segment paragraph for a routine: the latest segment start at or below the entry that is within 64 KB (the segments of the image overlap)"""
    best = None
    for para, size in segs:
        if (para << 4) <= ea < ((para + size) << 4) and ea - (para << 4) < 0x10000:
            if best is None or para > best:
                best = para
    return best


def indirect_targets(img, ins, cs, jtargets):
    """the possible targets (linear) of an indirect near jump: the targets seen while running, a jump table in the code segment (jmp cs:[bx+table]) and the
    code addresses that the routine stores into a local (mov [bp+x], offset label)"""
    base = cs << 4          # (the segment value the routine is analysed with: the table offsets of one routine are relative to it)
    here = ins.ea - base
    cand = set()
    for t in jtargets:
        if base <= t < base + 0x10000 and abs((t - base) - here) < 0x800:
            cand.add(t)
    o = ins.o
    if not o.is_reg() and ins.segov == 1 and ins.disp is not None and o.mod == 2:
        a = base + ins.disp
        for i in range(64):
            v = img.w(a + 2 * i)
            if abs(v - here) < 0x800 and v != 0:
                cand.add(base + v)
            else:
                break
    if not o.is_reg() and o.rm == 6 and o.mod == 1 and ins.disp is not None:
        d = ins.disp
        for ea in range(ins.ea - 0x400, ins.ea + 0x400):
            if img.b(ea) == 0xC7 and img.b(ea + 1) == 0x46 and img.b(ea + 2) == d:
                v = img.w(ea + 3)
                if abs(v - here) < 0x800:
                    cand.add(base + v)
    return sorted(cand)


def translate(img, entry, cs, jtargets, maxinsn=6000):
    """returns (list of lines, number of instructions) of the C++ function for the routine at `entry`"""
    dec = Decoder(img, cs)
    insns = {}
    work = [entry]
    labels = set()
    while work:
        ea = work.pop()
        if ea in insns:
            continue
        if len(insns) > maxinsn:
            raise Untranslatable("too large")
        if ea < 0x10000 or ea >= 0xD6000 or abs(ea - entry) >= 0x10000:
            raise Untranslatable("jump out of the code to %05X" % ea)
        ins = dec.decode(ea)
        insns[ea] = ins
        for t in ins.targets:
            labels.add(t)
            work.append(t)
        if ins.kind in ("seq", "jcc"):
            work.append(ins.next_ea)
        elif ins.kind == "indjmp":
            tl = indirect_targets(img, ins, cs, jtargets)
            if not tl:
                raise Untranslatable("indirect near jump at %05X without known targets" % ea)
            cases = " ".join("case 0x%04X: goto L_%05X;" % (t - (cs << 4), t) for t in tl)
            ins.stmts = ["{ %s%s switch (t_) { %s default: fault(%s, 0xFF); return; } }" % (Decoder.pre(ins.o), ins.expr, cases, '"indirect jump to an unknown target"')]
            for t in tl:
                labels.add(t)
                work.append(t)
    # the instructions are emitted in address order; where the next instruction is not the one that follows, a goto continues
    order = sorted(insns)
    nxt_in_order = dict(zip(order, order[1:]))
    for ea in order:
        ins = insns[ea]
        if ins.kind in ("seq", "jcc"):
            if ins.next_ea not in insns:
                raise Untranslatable("falls into unknown code at %05X" % ins.next_ea)
            if nxt_in_order.get(ea) != ins.next_ea:
                labels.add(ins.next_ea)
    lines = []
    if order[0] != entry:
        labels.add(entry)
        lines.append("	goto L_%05X;" % entry)
    for ea in order:
        ins = insns[ea]
        if ea in labels:
            lines.append("L_%05X: ;" % ea)
        for st in ins.stmts:
            lines.append("	" + st)
        if ins.kind in ("seq", "jcc") and nxt_in_order.get(ea) != ins.next_ea:
            lines.append("	goto L_%05X;" % ins.next_ea)
    return lines, insns, labels


def build(img, entries, segs, names, jtargets):
    out = []
    ok = {}
    failed = {}
    for ea in sorted(entries):
        cs = segment_of(ea, segs)
        if cs is None:
            failed[ea] = "no segment"
            continue
        try:
            lines, insns, labels = translate(img, ea, cs, jtargets)
            # second pass: labels added by the fall through jumps
            lines2 = []
            for ln in lines:
                lines2.append(ln)
            body = lines2
            text = "\n".join(body)
            # make sure that every goto has a label
            need = set(int(m, 16) for m in re.findall(r"goto L_([0-9A-F]+);", text))
            have = set(int(m, 16) for m in re.findall(r"^L_([0-9A-F]+): ;", text, re.M))
            for t in sorted(need - have):
                # a label in the middle of nothing: cannot happen for decoded targets
                raise Untranslatable("missing label %05X" % t)
            ok[ea] = (cs, names.get(ea), body, len(insns))
        except Untranslatable as e:
            failed[ea] = str(e)
        except IndexError:
            failed[ea] = "ran off the image"
    return ok, failed


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--image", required=True)
    ap.add_argument("--segments", required=True)
    ap.add_argument("--entries", required=True, nargs="+")
    ap.add_argument("--out", required=True)
    ap.add_argument("--names", help="emutable.inc / functable.inc for names")
    a = ap.parse_args()
    img = Image(a.image)
    segs = []
    for l in open(a.segments):
        f = l.split()
        if len(f) >= 3:
            segs.append((int(f[1], 16), int(f[2], 16)))
    names = {}
    if a.names:
        for l in open(a.names):
            m = re.match(r'\{0x([0-9A-F]+),.*?"(\w+)"', l)
            if m:
                names[int(m.group(1), 16)] = m.group(2)
    entries = set()
    jt = set()
    for fn in a.entries:
        for l in open(fn):
            l = l.strip()
            if not l:
                continue
            kind = "E"
            if l[0] in "EJI":
                kind, l = l[0], l[1:]
            ea = int(l.split()[0], 16)
            if kind == "E":
                entries.add(ea)
            elif kind == "J":
                jt.add(ea)
    ok, failed = build(img, entries, segs, names, jt)
    with open(a.out, "w") as f:
        f.write("/* generated by reversing/asm2cpp.py: the interpreted routines of the original, translated instruction by instruction (see the tool) */\n")
        f.write('#include "gateway/cpu86_ops.h"\n\nnamespace GW {\n\n')
        for ea in sorted(ok):
            cs, nm, body, n = ok[ea]
            f.write("static void t_%05X(uint16_t spl);\n" % ea)
        f.write("\n")
        for ea in sorted(ok):
            cs, nm, body, n = ok[ea]
            f.write("/* %05X %s (%d instructions) */\nstatic void t_%05X(uint16_t spl) {\n" % (ea, nm or "", n, ea))
            f.write("\n".join(body))
            f.write("\n}\n\n")
        f.write("const TransEntry kTransTable[] = {\n")
        for ea in sorted(ok):
            f.write("\t{0x%05X, 0x%04X, t_%05X},\n" % (ea, ok[ea][0], ea))
        f.write("\t{0, 0, 0}};\n\n} // namespace GW\n")
    sys.stderr.write("%d routines translated, %d left to the interpreter\n" % (len(ok), len(failed)))
    for ea in sorted(failed):
        sys.stderr.write("  %05X %s: %s\n" % (ea, names.get(ea, ""), failed[ea]))


if __name__ == "__main__":
    main()
