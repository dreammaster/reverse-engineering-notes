#include "gateway/cpu86.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gateway/rt.h"

namespace GW {

Cpu g_cpu;

namespace {

Cpu &c = g_cpu;

uint16_t *const kRegs[8] = {&c.ax, &c.cx, &c.dx, &c.bx, &c.sp, &c.bp, &c.si, &c.di};
uint16_t *const kSegs[4] = {&c.es, &c.cs, &c.ss, &c.ds};

inline uint32_t lin(uint16_t seg, uint16_t off) { return (((uint32_t)seg << 4) + off) & 0xFFFFF; }

inline uint8_t rb(uint16_t seg, uint16_t off) {
	if (hwIsVideoSegment(seg))
		return hwVideoRead(seg, off);
	return g_mem[lin(seg, off)];
}
inline void wb(uint16_t seg, uint16_t off, uint8_t v) {
	if (hwIsVideoSegment(seg)) {
		hwVideoWrite(seg, off, v);
		return;
	}
	g_mem[lin(seg, off)] = v;
}
inline uint16_t rw(uint16_t seg, uint16_t off) { return (uint16_t)(rb(seg, off) | (rb(seg, (uint16_t)(off + 1)) << 8)); }
inline void ww(uint16_t seg, uint16_t off, uint16_t v) {
	wb(seg, off, (uint8_t)v);
	wb(seg, (uint16_t)(off + 1), (uint8_t)(v >> 8));
}

inline void push(uint16_t v) {
	c.sp = (uint16_t)(c.sp - 2);
	ww(c.ss, c.sp, v);
}
inline uint16_t pop() {
	uint16_t v = rw(c.ss, c.sp);
	c.sp = (uint16_t)(c.sp + 2);
	return v;
}

inline uint8_t fetch8() { return rb(c.cs, c.ip++); }
inline uint16_t fetch16() {
	uint16_t v = rw(c.cs, c.ip);
	c.ip = (uint16_t)(c.ip + 2);
	return v;
}

/* ---------------------------------------------------------------- flags */
inline bool parity(uint8_t v) {
	v ^= v >> 4;
	v ^= v >> 2;
	v ^= v >> 1;
	return !(v & 1);
}
inline void setSZP(uint32_t r, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF;
	r &= mask;
	c.zf = r == 0;
	c.sf = (r >> (bits - 1)) & 1;
	c.pf = parity((uint8_t)r);
}

uint32_t doAdd(uint32_t a, uint32_t b, uint32_t carry, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF, sign = bits == 8 ? 0x80 : 0x8000;
	uint32_t r = a + b + carry;
	c.cf = r > mask;
	c.af = ((a ^ b ^ r) & 0x10) != 0;
	c.of = (~(a ^ b) & (a ^ r) & sign) != 0;
	setSZP(r, bits);
	return r & mask;
}
uint32_t doSub(uint32_t a, uint32_t b, uint32_t borrow, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF, sign = bits == 8 ? 0x80 : 0x8000;
	uint32_t r = a - b - borrow;
	c.cf = (uint64_t)a < (uint64_t)b + borrow;
	c.af = ((a ^ b ^ r) & 0x10) != 0;
	c.of = ((a ^ b) & (a ^ r) & sign) != 0;
	setSZP(r, bits);
	return r & mask;
}
uint32_t doLogic(uint32_t r, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF;
	r &= mask;
	c.cf = c.of = false;
	c.af = false;
	setSZP(r, bits);
	return r;
}

uint32_t alu(int op, uint32_t a, uint32_t b, int bits) {
	switch (op) {
	case 0: return doAdd(a, b, 0, bits);
	case 1: return doLogic(a | b, bits);
	case 2: return doAdd(a, b, c.cf ? 1 : 0, bits);
	case 3: return doSub(a, b, c.cf ? 1 : 0, bits);
	case 4: return doLogic(a & b, bits);
	case 5: return doSub(a, b, 0, bits);
	case 6: return doLogic(a ^ b, bits);
	default: doSub(a, b, 0, bits); return a;       // cmp
	}
}

uint16_t packFlags() {
	return (uint16_t)(0xF002 | (c.cf ? 1 : 0) | (c.pf ? 4 : 0) | (c.af ? 0x10 : 0) | (c.zf ? 0x40 : 0) | (c.sf ? 0x80 : 0) | (c.tf ? 0x100 : 0) | (c.ifl ? 0x200 : 0) |
	                  (c.df ? 0x400 : 0) | (c.of ? 0x800 : 0));
}
void unpackFlags(uint16_t f) {
	c.cf = f & 1;
	c.pf = f & 4;
	c.af = f & 0x10;
	c.zf = f & 0x40;
	c.sf = f & 0x80;
	c.tf = f & 0x100;
	c.ifl = f & 0x200;
	c.df = f & 0x400;
	c.of = f & 0x800;
}

bool cond(int cc) {
	bool r;
	switch (cc >> 1) {
	case 0: r = c.of; break;
	case 1: r = c.cf; break;
	case 2: r = c.zf; break;
	case 3: r = c.cf || c.zf; break;
	case 4: r = c.sf; break;
	case 5: r = c.pf; break;
	case 6: r = c.sf != c.of; break;
	default: r = c.zf || (c.sf != c.of); break;
	}
	return (cc & 1) ? !r : r;
}

/* ---------------------------------------------------------------- operands */
struct Operand {
	bool reg;
	int idx;
	uint16_t seg, off;
};

int g_segOverride = -1;       // 0 es, 1 cs, 2 ss, 3 ds

Operand decodeModRM(uint8_t modrm) {
	Operand o;
	int mod = modrm >> 6, rm = modrm & 7;
	o.reg = false;
	o.idx = rm;
	if (mod == 3) {
		o.reg = true;
		return o;
	}
	uint16_t off = 0;
	int defSeg = 3;
	switch (rm) {
	case 0: off = (uint16_t)(c.bx + c.si); break;
	case 1: off = (uint16_t)(c.bx + c.di); break;
	case 2: off = (uint16_t)(c.bp + c.si); defSeg = 2; break;
	case 3: off = (uint16_t)(c.bp + c.di); defSeg = 2; break;
	case 4: off = c.si; break;
	case 5: off = c.di; break;
	case 6:
		if (mod == 0) {
			off = fetch16();
		} else {
			off = c.bp;
			defSeg = 2;
		}
		break;
	default: off = c.bx; break;
	}
	if (mod == 1)
		off = (uint16_t)(off + (int16_t)(int8_t)fetch8());
	else if (mod == 2)
		off = (uint16_t)(off + fetch16());
	o.seg = *kSegs[g_segOverride >= 0 ? g_segOverride : defSeg];
	o.off = off;
	return o;
}

inline uint8_t &reg8(int i) {
	static uint8_t dummy;
	(void)dummy;
	uint16_t *r = kRegs[i & 3];
	return i < 4 ? *reinterpret_cast<uint8_t *>(r) : *(reinterpret_cast<uint8_t *>(r) + 1);       // little endian host
}
inline uint32_t getReg(int i, int bits) { return bits == 8 ? reg8(i) : *kRegs[i]; }
inline void setReg(int i, int bits, uint32_t v) {
	if (bits == 8)
		reg8(i) = (uint8_t)v;
	else
		*kRegs[i] = (uint16_t)v;
}
inline uint32_t getOp(const Operand &o, int bits) {
	if (o.reg)
		return getReg(o.idx, bits);
	return bits == 8 ? rb(o.seg, o.off) : rw(o.seg, o.off);
}
inline void setOp(const Operand &o, int bits, uint32_t v) {
	if (o.reg) {
		setReg(o.idx, bits, v);
		return;
	}
	if (bits == 8)
		wb(o.seg, o.off, (uint8_t)v);
	else
		ww(o.seg, o.off, (uint16_t)v);
}

uint32_t shiftOp(int op, uint32_t v, int count, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF, sign = bits == 8 ? 0x80 : 0x8000;
	count &= 31;
	if (count == 0)
		return v;
	v &= mask;
	switch (op) {
	case 0: {      // rol
		int n = count % bits;
		uint32_t r = n ? ((v << n) | (v >> (bits - n))) & mask : v;
		c.cf = r & 1;
		if (count == 1)
			c.of = ((r & sign) != 0) != c.cf;
		return r;
	}
	case 1: {      // ror
		int n = count % bits;
		uint32_t r = n ? ((v >> n) | (v << (bits - n))) & mask : v;
		c.cf = (r & sign) != 0;
		if (count == 1)
			c.of = ((r ^ (r << 1)) & sign) != 0;
		return r;
	}
	case 2: {      // rcl
		uint32_t r = v;
		for (int i = 0; i < count; i++) {
			bool out = (r & sign) != 0;
			r = ((r << 1) | (c.cf ? 1 : 0)) & mask;
			c.cf = out;
		}
		if (count == 1)
			c.of = ((r & sign) != 0) != c.cf;
		return r;
	}
	case 3: {      // rcr
		uint32_t r = v;
		if (count == 1)
			c.of = ((v & sign) != 0) != c.cf;
		for (int i = 0; i < count; i++) {
			bool out = r & 1;
			r = (r >> 1) | (c.cf ? sign : 0);
			c.cf = out;
		}
		return r & mask;
	}
	case 4:
	case 6: {      // shl
		uint32_t r = count >= bits + 1 ? 0 : (v << count);
		c.cf = count > bits ? false : ((v << (count - 1)) & sign) != 0;
		r &= mask;
		if (count == 1)
			c.of = ((r & sign) != 0) != c.cf;
		c.af = false;
		setSZP(r, bits);
		return r;
	}
	case 5: {      // shr
		uint32_t r = count >= bits ? 0 : v >> count;
		c.cf = count > bits ? false : ((v >> (count - 1)) & 1) != 0;
		if (count == 1)
			c.of = (v & sign) != 0;
		c.af = false;
		setSZP(r, bits);
		return r;
	}
	default: {     // sar
		int32_t sv = bits == 8 ? (int8_t)v : (int16_t)v;
		int n = count >= bits ? bits - 1 : count;
		int32_t r = sv >> n;
		c.cf = count >= bits ? (sv < 0) : (((sv >> (count - 1)) & 1) != 0);
		if (count == 1)
			c.of = false;
		c.af = false;
		setSZP((uint32_t)r, bits);
		return (uint32_t)r & mask;
	}
	}
}

/* ---------------------------------------------------------------- calls */
bool g_siIsStack = false;          // the last `lea si, [bp+x]` (cleared by the next string operation)
uint16_t g_stackSi = 0;
bool g_halt = false;
unsigned long g_steps = 0;
int g_fault = 0;

void fault(const char *what, uint8_t op) {
	fprintf(stderr, "[emu] %s: opcode %02X at %04X:%04X (linear %05X)\n", what, op, c.cs, (uint16_t)(c.ip - 1), lin(c.cs, (uint16_t)(c.ip - 1)));
	g_fault = 1;
	g_halt = true;
}

/** the arguments of a call that is about to be made: the words at the top of the stack */
bool tryBridge(uint32_t target, bool farCall, uint16_t retIp, bool csPushed = false) {
	uint16_t args[20];
	const uint16_t skip = csPushed ? 2 : 0;          // `push cs / call near` into a far procedure: the code segment word on top of the stack belongs to the call, not to the arguments
	for (int i = 0; i < 20; i++)
		args[i] = rw(c.ss, (uint16_t)(c.sp + skip + 2 * i));
	static const EmuFn *chk = emuFindName("_chkstk");
	if (chk && target == chk->ea) {          // the stack probe also reserves the locals: sp -= ax (the overflow test is left out)
		c.sp = (uint16_t)(c.sp + skip - c.ax);
		return true;
	}
	if (emuRegisterHelper(target, c.ax, c.dx, c.cx)) {          // the compiler's helpers that take their operands in registers
		if (csPushed)
			c.sp = (uint16_t)(c.sp + 2);
		return true;
	}
	intptr_t result = 0;
	g_sp = c.sp;          // frames of the generated code go below the live stack of the interpreted code
	g_bridgeArgs = kStackBase + (uint32_t)c.sp + skip;
	(void)farCall;
	(void)retIp;
	bool bridged = emuBridge(target, args, &result);
	g_bridgeArgs = 0;
	if (!bridged)
		return false;
	c.ax = (uint16_t)result;
	if (result > 0xFFFF || result < -0x8000)          // a dword result (dx:ax); a word result leaves dx alone
		c.dx = (uint16_t)((uint32_t)result >> 16);
	if (csPushed)
		c.sp = (uint16_t)(c.sp + 2);
	if (farCall)
		c.sp = (uint16_t)(c.sp + emuPopBytes(target));       // `retf N` of the callee
	else
		c.sp = (uint16_t)(c.sp + emuPopBytes(target));
	return true;
}

void doCallNear(uint16_t target, bool direct = false) {
	uint32_t t = lin(c.cs, target);
	bool csPushed = direct && g_mem[lin(c.cs, (uint16_t)(c.ip - 4))] == 0x0E;          // push cs before an `E8 rel16`
	if (tryBridge(t, false, c.ip, csPushed))
		return;
	push(c.ip);
	c.ip = target;
}
void doCallFar(uint16_t seg, uint16_t off) {
	uint32_t t = lin(seg, off);
	if (tryBridge(t, true, c.ip))
		return;
	push(c.cs);
	push(c.ip);
	c.cs = seg;
	c.ip = off;
}

uint16_t g_entrySp = 0;

void softInt(int n) {
	hwInterrupt(c, n);
}

void stringOp(uint8_t op, int rep, int bits) {
	int step = (bits == 8 ? 1 : 2) * (c.df ? -1 : 1);
	int srcSeg = g_segOverride >= 0 ? g_segOverride : 3;
	if (g_segOverride < 0 && g_siIsStack && c.si == g_stackSi)          // movs from a stack variable whose address came from `lea si, [bp+x]`
		srcSeg = 2;
	g_siIsStack = false;
	for (;;) {
		if (rep && c.cx == 0)
			return;
		switch (op) {
		case 0xA4: case 0xA5:       // movs
			if (bits == 8)
				wb(c.es, c.di, rb(*kSegs[srcSeg], c.si));
			else
				ww(c.es, c.di, rw(*kSegs[srcSeg], c.si));
			c.si = (uint16_t)(c.si + step);
			c.di = (uint16_t)(c.di + step);
			break;
		case 0xA6: case 0xA7: {     // cmps
			uint32_t a = bits == 8 ? rb(*kSegs[srcSeg], c.si) : rw(*kSegs[srcSeg], c.si);
			uint32_t b = bits == 8 ? rb(c.es, c.di) : rw(c.es, c.di);
			doSub(a, b, 0, bits);
			c.si = (uint16_t)(c.si + step);
			c.di = (uint16_t)(c.di + step);
			break;
		}
		case 0xAA: case 0xAB:       // stos
			if (bits == 8)
				wb(c.es, c.di, (uint8_t)c.ax);
			else
				ww(c.es, c.di, c.ax);
			c.di = (uint16_t)(c.di + step);
			break;
		case 0xAC: case 0xAD:       // lods
			if (bits == 8)
				reg8(0) = rb(*kSegs[srcSeg], c.si);
			else
				c.ax = rw(*kSegs[srcSeg], c.si);
			c.si = (uint16_t)(c.si + step);
			break;
		case 0xAE: case 0xAF: {     // scas
			uint32_t a = bits == 8 ? (c.ax & 0xFF) : c.ax;
			uint32_t b = bits == 8 ? rb(c.es, c.di) : rw(c.es, c.di);
			doSub(a, b, 0, bits);
			c.di = (uint16_t)(c.di + step);
			break;
		}
		case 0x6C: case 0x6D: {     // ins
			uint8_t lo = hwIn(c.dx);
			if (bits == 8) {
				wb(c.es, c.di, lo);
			} else {
				ww(c.es, c.di, (uint16_t)(lo | (hwIn((uint16_t)(c.dx + 1)) << 8)));
			}
			c.di = (uint16_t)(c.di + step);
			break;
		}
		case 0x6E: case 0x6F: {     // outs
			uint16_t v = bits == 8 ? rb(*kSegs[srcSeg], c.si) : rw(*kSegs[srcSeg], c.si);
			hwOut(c.dx, (uint8_t)v);
			if (bits == 16)
				hwOut((uint16_t)(c.dx + 1), (uint8_t)(v >> 8));
			c.si = (uint16_t)(c.si + step);
			break;
		}
		}
		if (!rep)
			return;
		c.cx = (uint16_t)(c.cx - 1);
		if (op == 0xA6 || op == 0xA7 || op == 0xAE || op == 0xAF) {
			if (rep == 1 && c.zf)       // repne: stop when equal
				return;
			if (rep == 2 && !c.zf)      // repe: stop when different
				return;
		}
	}
}

/** executes one instruction */
void step() {
	g_segOverride = -1;
	int rep = 0;       // 1 = repne (F2), 2 = repe (F3)
	uint8_t op;
	for (;;) {
		op = fetch8();
		if (op == 0x26) g_segOverride = 0;
		else if (op == 0x2E) g_segOverride = 1;
		else if (op == 0x36) g_segOverride = 2;
		else if (op == 0x3E) g_segOverride = 3;
		else if (op == 0xF2) rep = 1;
		else if (op == 0xF3) rep = 2;
		else if (op == 0xF0) {}
		else break;
	}
	if (op < 0x40 && (op & 7) < 6) {
		int aluOp = op >> 3, form = op & 7;
		int bits = (form & 1) ? 16 : 8;
		if (form < 4) {
			uint8_t modrm = fetch8();
			Operand o = decodeModRM(modrm);
			int r = (modrm >> 3) & 7;
			if (form < 2) {
				uint32_t res = alu(aluOp, getOp(o, bits), getReg(r, bits), bits);
				if (aluOp != 7)
					setOp(o, bits, res);
			} else {
				uint32_t res = alu(aluOp, getReg(r, bits), getOp(o, bits), bits);
				if (aluOp != 7)
					setReg(r, bits, res);
			}
		} else if (form == 4) {
			uint32_t res = alu(aluOp, c.ax & 0xFF, fetch8(), 8);
			if (aluOp != 7)
				reg8(0) = (uint8_t)res;
		} else {
			uint32_t res = alu(aluOp, c.ax, fetch16(), 16);
			if (aluOp != 7)
				c.ax = (uint16_t)res;
		}
		return;
	}
	switch (op) {
	case 0x06: push(c.es); return;
	case 0x07: c.es = pop(); return;
	case 0x0E: push(c.cs); return;
	case 0x16: push(c.ss); return;
	case 0x17: c.ss = pop(); return;
	case 0x1E: push(c.ds); return;
	case 0x1F: c.ds = pop(); return;
	case 0x27: {       // daa
		uint8_t al = (uint8_t)c.ax, old = al;
		bool oc = c.cf;
		c.cf = false;
		if ((al & 0xF) > 9 || c.af) {
			al = (uint8_t)(al + 6);
			c.cf = oc || (old > 0xF9);
			c.af = true;
		} else
			c.af = false;
		if (old > 0x99 || oc) {
			al = (uint8_t)(al + 0x60);
			c.cf = true;
		}
		reg8(0) = al;
		setSZP(al, 8);
		return;
	}
	case 0x2F: {       // das
		uint8_t al = (uint8_t)c.ax, old = al;
		bool oc = c.cf;
		c.cf = false;
		if ((al & 0xF) > 9 || c.af) {
			al = (uint8_t)(al - 6);
			c.cf = oc || (old < 6);
			c.af = true;
		} else
			c.af = false;
		if (old > 0x99 || oc) {
			al = (uint8_t)(al - 0x60);
			c.cf = true;
		}
		reg8(0) = al;
		setSZP(al, 8);
		return;
	}
	case 0x37:         // aaa
		if ((c.ax & 0xF) > 9 || c.af) {
			c.ax = (uint16_t)(c.ax + 0x106);
			c.af = c.cf = true;
		} else
			c.af = c.cf = false;
		c.ax &= 0xFF0F;
		return;
	case 0x3F:         // aas
		if ((c.ax & 0xF) > 9 || c.af) {
			c.ax = (uint16_t)(c.ax - 6);
			reg8(4) = (uint8_t)(reg8(4) - 1);
			c.af = c.cf = true;
		} else
			c.af = c.cf = false;
		c.ax &= 0xFF0F;
		return;
	default: break;
	}
	if (op >= 0x40 && op <= 0x4F) {
		int r = op & 7;
		bool oc = c.cf;
		if (op < 0x48)
			*kRegs[r] = (uint16_t)doAdd(*kRegs[r], 1, 0, 16);
		else
			*kRegs[r] = (uint16_t)doSub(*kRegs[r], 1, 0, 16);
		c.cf = oc;
		return;
	}
	if (op >= 0x50 && op <= 0x57) {
		uint16_t v = *kRegs[op & 7];       // push sp pushes the value it had before the instruction (80286 and later)
		push(v);
		return;
	}
	if (op >= 0x58 && op <= 0x5F) {
		uint16_t v = pop();
		*kRegs[op & 7] = v;
		return;
	}
	if (op >= 0x70 && op <= 0x7F) {
		int8_t d = (int8_t)fetch8();
		if (cond(op & 15))
			c.ip = (uint16_t)(c.ip + d);
		return;
	}
	if (op >= 0xB0 && op <= 0xB7) {
		reg8(op & 7) = fetch8();
		return;
	}
	if (op >= 0xB8 && op <= 0xBF) {
		*kRegs[op & 7] = fetch16();
		return;
	}
	if (op >= 0x91 && op <= 0x97) {
		uint16_t t = c.ax;
		c.ax = *kRegs[op & 7];
		*kRegs[op & 7] = t;
		return;
	}
	if (op >= 0xD8 && op <= 0xDF) {       // fpu escape: not emulated
		uint8_t modrm = fetch8();
		decodeModRM(modrm);
		return;
	}
	switch (op) {
	case 0x60: {       // pusha
		uint16_t sp0 = c.sp;
		push(c.ax); push(c.cx); push(c.dx); push(c.bx); push(sp0); push(c.bp); push(c.si); push(c.di);
		return;
	}
	case 0x61:         // popa
		c.di = pop(); c.si = pop(); c.bp = pop(); pop(); c.bx = pop(); c.dx = pop(); c.cx = pop(); c.ax = pop();
		return;
	case 0x68: push(fetch16()); return;
	case 0x6A: push((uint16_t)(int16_t)(int8_t)fetch8()); return;
	case 0x69: case 0x6B: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		int32_t imm = op == 0x69 ? (int16_t)fetch16() : (int8_t)fetch8();
		int32_t r = (int16_t)getOp(o, 16) * imm;
		setReg((modrm >> 3) & 7, 16, (uint32_t)r);
		c.cf = c.of = r != (int16_t)r;
		return;
	}
	case 0x6C: case 0x6D: case 0x6E: case 0x6F:
		stringOp(op, rep ? 2 : 0, (op & 1) ? 16 : 8);
		return;
	case 0x80: case 0x81: case 0x82: case 0x83: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		uint32_t imm = op == 0x81 ? fetch16() : (op == 0x83 ? (uint32_t)(uint16_t)(int16_t)(int8_t)fetch8() : fetch8());
		int aluOp = (modrm >> 3) & 7;
		uint32_t res = alu(aluOp, getOp(o, bits), bits == 8 ? (imm & 0xFF) : (imm & 0xFFFF), bits);
		if (aluOp != 7)
			setOp(o, bits, res);
		return;
	}
	case 0x84: case 0x85: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		doLogic(getOp(o, bits) & getReg((modrm >> 3) & 7, bits), bits);
		return;
	}
	case 0x86: case 0x87: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		int r = (modrm >> 3) & 7;
		uint32_t a = getOp(o, bits), b = getReg(r, bits);
		setOp(o, bits, b);
		setReg(r, bits, a);
		return;
	}
	case 0x88: case 0x89: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		setOp(o, bits, getReg((modrm >> 3) & 7, bits));
		return;
	}
	case 0x8A: case 0x8B: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		setReg((modrm >> 3) & 7, bits, getOp(o, bits));
		return;
	}
	case 0x8C: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		setOp(o, 16, *kSegs[(modrm >> 3) & 3]);
		return;
	}
	case 0x8D: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		*kRegs[(modrm >> 3) & 7] = o.off;
		if (((modrm >> 3) & 7) == 6) {          // lea si, [bp + ...]: the address of a stack variable, which the original reached through DS too (DS = SS there)
			uint8_t rm = modrm & 7;
			g_siIsStack = (modrm >> 6) != 3 && (rm == 2 || rm == 3 || (rm == 6 && (modrm >> 6) != 0));
			g_stackSi = c.si;
		}
		return;
	}
	case 0x8E: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		*kSegs[(modrm >> 3) & 3] = (uint16_t)getOp(o, 16);
		return;
	}
	case 0x8F: {
		uint8_t modrm = fetch8();
		uint16_t v = pop();
		Operand o = decodeModRM(modrm);
		setOp(o, 16, v);
		return;
	}
	case 0x90: return;
	case 0x98: c.ax = (uint16_t)(int16_t)(int8_t)c.ax; return;
	case 0x99: c.dx = (c.ax & 0x8000) ? 0xFFFF : 0; return;
	case 0x9A: {
		uint16_t off = fetch16(), seg = fetch16();
		doCallFar(seg, off);
		return;
	}
	case 0x9B: return;
	case 0x9C: push(packFlags()); return;
	case 0x9D: unpackFlags(pop()); return;
	case 0x9E: {
		uint8_t f = reg8(4);
		c.cf = f & 1; c.pf = f & 4; c.af = f & 0x10; c.zf = f & 0x40; c.sf = f & 0x80;
		return;
	}
	case 0x9F: reg8(4) = (uint8_t)(packFlags() & 0xFF); return;
	case 0xA0: { uint16_t off = fetch16(); reg8(0) = rb(*kSegs[g_segOverride >= 0 ? g_segOverride : 3], off); return; }
	case 0xA1: { uint16_t off = fetch16(); c.ax = rw(*kSegs[g_segOverride >= 0 ? g_segOverride : 3], off); return; }
	case 0xA2: { uint16_t off = fetch16(); wb(*kSegs[g_segOverride >= 0 ? g_segOverride : 3], off, (uint8_t)c.ax); return; }
	case 0xA3: { uint16_t off = fetch16(); ww(*kSegs[g_segOverride >= 0 ? g_segOverride : 3], off, c.ax); return; }
	case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
		stringOp(op, rep, (op & 1) ? 16 : 8);
		return;
	case 0xA8: doLogic((c.ax & 0xFF) & fetch8(), 8); return;
	case 0xA9: doLogic(c.ax & fetch16(), 16); return;
	case 0xC0: case 0xC1: case 0xD0: case 0xD1: case 0xD2: case 0xD3: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		int count = (op == 0xC0 || op == 0xC1) ? fetch8() : ((op & 2) ? (c.cx & 0xFF) : 1);
		setOp(o, bits, shiftOp((modrm >> 3) & 7, getOp(o, bits), count, bits));
		return;
	}
	case 0xC2: { uint16_t n = fetch16(); c.ip = pop(); c.sp = (uint16_t)(c.sp + n); return; }
	case 0xC3: c.ip = pop(); return;
	case 0xC4: case 0xC5: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		uint16_t off = rw(o.seg, o.off), seg = rw(o.seg, (uint16_t)(o.off + 2));
		*kRegs[(modrm >> 3) & 7] = off;
		if (op == 0xC4) c.es = seg; else c.ds = seg;
		return;
	}
	case 0xC6: case 0xC7: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		uint32_t imm = bits == 8 ? fetch8() : fetch16();
		setOp(o, bits, imm);
		return;
	}
	case 0xC8: {       // enter
		uint16_t size = fetch16();
		uint8_t level = fetch8();
		push(c.bp);
		uint16_t frame = c.sp;
		if (level) {
			uint16_t bp = c.bp;
			for (int i = 1; i < level; i++) {
				bp = (uint16_t)(bp - 2);
				push(rw(c.ss, bp));
			}
			push(frame);
		}
		c.bp = frame;
		c.sp = (uint16_t)(c.sp - size);
		return;
	}
	case 0xC9: c.sp = c.bp; c.bp = pop(); return;
	case 0xCA: { uint16_t n = fetch16(); c.ip = pop(); c.cs = pop(); c.sp = (uint16_t)(c.sp + n); return; }
	case 0xCB: c.ip = pop(); c.cs = pop(); return;
	case 0xCC: softInt(3); return;
	case 0xCD: softInt(fetch8()); return;
	case 0xCE: if (c.of) softInt(4); return;
	case 0xCF: c.ip = pop(); c.cs = pop(); unpackFlags(pop()); return;
	case 0xD4: {       // aam
		uint8_t base = fetch8();
		if (base == 0) { fault("aam by 0", op); return; }
		uint8_t al = (uint8_t)c.ax;
		reg8(4) = al / base;
		reg8(0) = al % base;
		setSZP(c.ax & 0xFF, 8);
		return;
	}
	case 0xD5: {       // aad
		uint8_t base = fetch8();
		reg8(0) = (uint8_t)((c.ax & 0xFF) + (c.ax >> 8) * base);
		reg8(4) = 0;
		setSZP(c.ax & 0xFF, 8);
		return;
	}
	case 0xD7: reg8(0) = rb(*kSegs[g_segOverride >= 0 ? g_segOverride : 3], (uint16_t)(c.bx + (c.ax & 0xFF))); return;
	case 0xE0: case 0xE1: case 0xE2: {
		int8_t d = (int8_t)fetch8();
		c.cx = (uint16_t)(c.cx - 1);
		bool take = c.cx != 0;
		if (op == 0xE0) take = take && !c.zf;
		else if (op == 0xE1) take = take && c.zf;
		if (take)
			c.ip = (uint16_t)(c.ip + d);
		return;
	}
	case 0xE3: { int8_t d = (int8_t)fetch8(); if (c.cx == 0) c.ip = (uint16_t)(c.ip + d); return; }
	case 0xE4: reg8(0) = hwIn(fetch8()); return;
	case 0xE5: { uint8_t p = fetch8(); c.ax = (uint16_t)(hwIn(p) | (hwIn((uint8_t)(p + 1)) << 8)); return; }
	case 0xE6: hwOut(fetch8(), (uint8_t)c.ax); return;
	case 0xE7: { uint8_t p = fetch8(); hwOut(p, (uint8_t)c.ax); hwOut((uint8_t)(p + 1), (uint8_t)(c.ax >> 8)); return; }
	case 0xE8: { int16_t d = (int16_t)fetch16(); doCallNear((uint16_t)(c.ip + d), true); return; }
	case 0xE9: { int16_t d = (int16_t)fetch16(); c.ip = (uint16_t)(c.ip + d); return; }
	case 0xEA: { uint16_t off = fetch16(), seg = fetch16(); c.cs = seg; c.ip = off; return; }
	case 0xEB: { int8_t d = (int8_t)fetch8(); c.ip = (uint16_t)(c.ip + d); return; }
	case 0xEC: reg8(0) = hwIn(c.dx); return;
	case 0xED: c.ax = (uint16_t)(hwIn(c.dx) | (hwIn((uint16_t)(c.dx + 1)) << 8)); return;
	case 0xEE: hwOut(c.dx, (uint8_t)c.ax); return;
	case 0xEF: hwOut(c.dx, (uint8_t)c.ax); hwOut((uint16_t)(c.dx + 1), (uint8_t)(c.ax >> 8)); return;
	case 0xF4: g_halt = true; return;
	case 0xF5: c.cf = !c.cf; return;
	case 0xF6: case 0xF7: {
		int bits = (op & 1) ? 16 : 8;
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		int sub = (modrm >> 3) & 7;
		switch (sub) {
		case 0: case 1: {
			uint32_t imm = bits == 8 ? fetch8() : fetch16();
			doLogic(getOp(o, bits) & imm, bits);
			return;
		}
		case 2: setOp(o, bits, ~getOp(o, bits)); return;
		case 3: {
			uint32_t v = getOp(o, bits);
			uint32_t r = doSub(0, v, 0, bits);
			c.cf = v != 0;
			setOp(o, bits, r);
			return;
		}
		case 4: case 5: {       // mul / imul
			if (bits == 8) {
				uint32_t r = sub == 4 ? (uint32_t)(c.ax & 0xFF) * getOp(o, 8) : (uint32_t)((int32_t)(int8_t)c.ax * (int8_t)getOp(o, 8));
				c.ax = (uint16_t)r;
				c.cf = c.of = sub == 4 ? (r >> 8) != 0 : (int16_t)r != (int8_t)r;
			} else {
				uint32_t r = sub == 4 ? (uint32_t)c.ax * getOp(o, 16) : (uint32_t)((int32_t)(int16_t)c.ax * (int16_t)getOp(o, 16));
				c.ax = (uint16_t)r;
				c.dx = (uint16_t)(r >> 16);
				c.cf = c.of = sub == 4 ? c.dx != 0 : (int32_t)r != (int16_t)r;
			}
			return;
		}
		default: {              // div / idiv
			uint32_t d = getOp(o, bits);
			if (d == 0) { fault("division by zero", op); return; }
			if (bits == 8) {
				if (sub == 6) {
					uint32_t q = c.ax / d, r = c.ax % d;
					if (q > 0xFF) { fault("divide overflow", op); return; }
					reg8(0) = (uint8_t)q; reg8(4) = (uint8_t)r;
				} else {
					int32_t n = (int16_t)c.ax, dv = (int8_t)d;
					int32_t q = n / dv, r = n % dv;
					if (q > 127 || q < -128) { fault("divide overflow", op); return; }
					reg8(0) = (uint8_t)q; reg8(4) = (uint8_t)r;
				}
			} else {
				if (sub == 6) {
					uint32_t n = ((uint32_t)c.dx << 16) | c.ax;
					uint32_t q = n / d, r = n % d;
					if (q > 0xFFFF) { fault("divide overflow", op); return; }
					c.ax = (uint16_t)q; c.dx = (uint16_t)r;
				} else {
					int32_t n = (int32_t)(((uint32_t)c.dx << 16) | c.ax), dv = (int16_t)d;
					int32_t q = n / dv, r = n % dv;
					if (q > 32767 || q < -32768) { fault("divide overflow", op); return; }
					c.ax = (uint16_t)q; c.dx = (uint16_t)r;
				}
			}
			return;
		}
		}
	}
	case 0xF8: c.cf = false; return;
	case 0xF9: c.cf = true; return;
	case 0xFA: c.ifl = false; return;
	case 0xFB: c.ifl = true; return;
	case 0xFC: c.df = false; return;
	case 0xFD: c.df = true; return;
	case 0xFE: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		bool oc = c.cf;
		uint32_t v = getOp(o, 8);
		v = ((modrm >> 3) & 7) == 0 ? doAdd(v, 1, 0, 8) : doSub(v, 1, 0, 8);
		c.cf = oc;
		setOp(o, 8, v);
		return;
	}
	case 0xFF: {
		uint8_t modrm = fetch8();
		Operand o = decodeModRM(modrm);
		switch ((modrm >> 3) & 7) {
		case 0: case 1: {
			bool oc = c.cf;
			uint32_t v = getOp(o, 16);
			v = ((modrm >> 3) & 7) == 0 ? doAdd(v, 1, 0, 16) : doSub(v, 1, 0, 16);
			c.cf = oc;
			setOp(o, 16, v);
			return;
		}
		case 2: doCallNear((uint16_t)getOp(o, 16)); return;
		case 3: { uint16_t off = rw(o.seg, o.off), seg = rw(o.seg, (uint16_t)(o.off + 2)); doCallFar(seg, off); return; }
		case 4: c.ip = (uint16_t)getOp(o, 16); return;
		case 5: { uint16_t off = rw(o.seg, o.off), seg = rw(o.seg, (uint16_t)(o.off + 2)); c.cs = seg; c.ip = off; return; }
		case 6: push((uint16_t)getOp(o, 16)); return;
		default: fault("bad FF group", op); return;
		}
	}
	default:
		fault("unsupported opcode", op);
		return;
	}
}

} // namespace

static unsigned long g_traceLeft = getenv("GW_EMUTRACE") ? strtoul(getenv("GW_EMUTRACE"), 0, 10) : 0;

intptr_t emuCall(uint16_t entryCs, uint16_t entryIp, bool farCall, bool dwordRet, const intptr_t *args, int nargs) {
	Cpu saved = c;
	uint32_t savedSp = g_sp;
	const uint32_t entry = lin(entryCs, entryIp);
	c.ss = (uint16_t)SEG_SS;
	c.sp = (uint16_t)g_sp;
	c.ds = (uint16_t)kDataSeg;
	c.df = false;
	for (int i = nargs - 1; i >= 0; i--)
		push((uint16_t)args[i]);
	uint16_t base = c.sp;
	c.cs = entryCs;
	c.ip = entryIp;
	if (farCall)
		push(c.cs);
	push(0xFFF0);                // return address: never executed, a return below `base` ends the run
	uint16_t retSp = c.sp;
	(void)retSp;
	g_halt = false;
	g_fault = 0;
	g_sp = c.sp;
	unsigned long callSteps = 0;
	while (!g_halt) {
		if (g_traceLeft) {
			g_traceLeft--;
			fprintf(stderr, "[emu] %04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X si=%04X di=%04X bp=%04X sp=%04X ds=%04X es=%04X op=%02X\n", c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.si, c.di,
			        c.bp, c.sp, c.ds, c.es, g_mem[lin(c.cs, c.ip)]);
		}
		uint16_t spBefore = c.sp;
		uint8_t op0 = g_mem[lin(c.cs, c.ip)];
		step();
		if ((op0 == 0xC3 || op0 == 0xCB || op0 == 0xC2 || op0 == 0xCA) && c.sp >= base && spBefore < base)
			break;
		if (++callSteps == 50000000UL) {
			fprintf(stderr, "[emu] running long in %05X: %04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X si=%04X di=%04X bp=%04X sp=%04X ds=%04X es=%04X\n", entry, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp, c.sp, c.ds, c.es);
			break;
		}
		if (++g_steps > 2000000000UL) {
			fprintf(stderr, "[emu] step limit\n");
			break;
		}
	}
	intptr_t result = dwordRet ? (intptr_t)(((uint32_t)c.dx << 16) | c.ax) : (intptr_t)c.ax;
	static const bool stepDbg = getenv("GW_EMUNAMES") != 0;
	if (stepDbg)
		fprintf(stderr, "[emu] %05X ran %lu instructions%c", entry, callSteps, 10);
	if (g_fault)
		fprintf(stderr, "[emu] fault while running %05X\n", entry);
	c = saved;
	g_sp = savedSp;
	return result;
}

} // namespace GW
