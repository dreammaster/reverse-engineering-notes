/* The state and the instruction semantics of the 8086 interpreter (cpu86.cpp) and of the C++ translation of the interpreted routines (asm2cpp.py output):
 * both run on the same registers, flags and memory helpers so that the translated code behaves exactly like the interpreter. */
#ifndef GATEWAY_CPU86_OPS_H
#define GATEWAY_CPU86_OPS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gateway/cpu86.h"
#include "gateway/rt.h"

namespace GW {

void fault(const char *what, uint8_t op);

static Cpu &c = g_cpu;

uint16_t *const kRegs[8] = {&c.ax, &c.cx, &c.dx, &c.bx, &c.sp, &c.bp, &c.si, &c.di};
uint16_t *const kSegs[4] = {&c.es, &c.cs, &c.ss, &c.ds};

inline uint32_t lin(uint16_t seg, uint16_t off) { return (((uint32_t)seg << 4) + off) & 0xFFFFF; }

inline uint8_t rb(uint16_t seg, uint16_t off) {
	if (hwIsVideoSegment(seg))
		return hwVideoRead(seg, off);
	return g_mem[lin(seg, off)];
}
extern bool g_hashOn;                 // GW_EMUHASH: a running hash of every memory write and port write of the interpreted/translated code
extern uint64_t g_hashVal;
extern uint64_t g_oplTraffic;          // (hash of the ports of the sound chip: writes and the number of status reads; for the self tests)
extern uint32_t g_hashSkipLo, g_hashSkipLen, g_hashStateLo, g_hashStateLen;
extern bool g_hashVideo;               // GW_EMUHASHVIDEO: video memory and graphics controller are compared as a whole at the end of every call, not write by write
extern FILE *g_wlog;                  // GW_EMUWLOG: the writes themselves (to find where two runs diverge)
inline void hashMix(uint32_t a, uint32_t b) {
	if (g_wlog)
		fprintf(g_wlog, "%05X %02X%c", a, b, 10);
	g_hashVal = (g_hashVal ^ (((uint64_t)a << 20) + b)) * 0x100000001B3ULL;
}
inline void wb(uint16_t seg, uint16_t off, uint8_t v) {
	if (g_hashOn && !(g_hashVideo && hwIsVideoSegment(seg)) && (lin(seg, off) - kStackBase) >= 0x10000 && (lin(seg, off) - g_hashSkipLo) >= g_hashSkipLen && (lin(seg, off) - g_hashStateLo) >= g_hashStateLen)          // (not the stack: it holds uninitialised words that differ from run to run)
		hashMix(lin(seg, off), v);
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

inline uint32_t doAdd(uint32_t a, uint32_t b, uint32_t carry, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF, sign = bits == 8 ? 0x80 : 0x8000;
	uint32_t r = a + b + carry;
	c.cf = r > mask;
	c.af = ((a ^ b ^ r) & 0x10) != 0;
	c.of = (~(a ^ b) & (a ^ r) & sign) != 0;
	setSZP(r, bits);
	return r & mask;
}
inline uint32_t doSub(uint32_t a, uint32_t b, uint32_t borrow, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF, sign = bits == 8 ? 0x80 : 0x8000;
	uint32_t r = a - b - borrow;
	c.cf = (uint64_t)a < (uint64_t)b + borrow;
	c.af = ((a ^ b ^ r) & 0x10) != 0;
	c.of = ((a ^ b) & (a ^ r) & sign) != 0;
	setSZP(r, bits);
	return r & mask;
}
inline uint32_t doLogic(uint32_t r, int bits) {
	uint32_t mask = bits == 8 ? 0xFF : 0xFFFF;
	r &= mask;
	c.cf = c.of = false;
	c.af = false;
	setSZP(r, bits);
	return r;
}

inline uint32_t alu(int op, uint32_t a, uint32_t b, int bits) {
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

inline uint16_t packFlags() {
	return (uint16_t)(0xF002 | (c.cf ? 1 : 0) | (c.pf ? 4 : 0) | (c.af ? 0x10 : 0) | (c.zf ? 0x40 : 0) | (c.sf ? 0x80 : 0) | (c.tf ? 0x100 : 0) | (c.ifl ? 0x200 : 0) |
	                  (c.df ? 0x400 : 0) | (c.of ? 0x800 : 0));
}
inline void unpackFlags(uint16_t f) {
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

inline bool cond(int cc) {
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

inline uint32_t shiftOp(int op, uint32_t v, int count, int bits) {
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

extern int g_segOverride;          // 0 es, 1 cs, 2 ss, 3 ds (-1: none)
extern bool g_siIsStack;           // the last `lea si, [bp+x]` (cleared by the next string operation)
extern uint16_t g_stackSi;
extern bool g_halt;
extern unsigned long g_steps;
extern int g_fault;

/** a routine that was translated to C++ (asm2cpp.py): runs from its entry until its `ret`; spl = the stack pointer value at which its return address is (for a tail jump to the interpreter) */
typedef void (*TransFn)(uint16_t spl);
struct TransEntry {
	uint32_t ea;        // linear address of the entry
	uint16_t cs;        // the code segment value the routine was translated for (its offsets are relative to it)
	TransFn fn;
};
extern const TransEntry kTransTable[];          // ends with ea 0 (emu_trans.cpp)

/** a routine that was rewritten as readable C++ (rewrite.cpp) instead of being translated: entered and left like a translated one.  The comparison of a run with
 *  the rewrite and one without (GW_NOREWRITE=1) in the GW_EMUHASH traces looks only at the registers in logMask and ignores the writes to the scratch memory of the
 *  routine (its work area, which the readable code does not keep) */
enum {
	kLogAx = 1, kLogBx = 2, kLogCx = 4, kLogDx = 8, kLogSi = 16, kLogDi = 32, kLogBp = 64, kLogSp = 128, kLogDs = 256, kLogEs = 512, kLogFlags = 1024,
	kLogAll = 0x7FF
};
typedef void (*ScratchFn)(uint16_t retSp, uint32_t *lo, uint32_t *hi);          // retSp: the stack pointer at which the return address is
struct RewriteEntry {
	uint32_t ea;
	TransFn fn;
	uint16_t logMask;
	ScratchFn scratch;      // the memory range [lo, hi) the routine uses as scratch, 0 = none
	const char *name;
};
extern const RewriteEntry kRewriteTable[];      // ends with ea 0 (rewrite.cpp)
extern uint32_t g_hashSkipLo, g_hashSkipLen;    // writes into this range are not hashed (set around a call of a routine with a scratch range)
extern uint32_t g_hashStateLo, g_hashStateLen;  // the state that rewritten routines keep in memory (rewrite.cpp): its writes are not hashed one by one, its contents are at the end of every call
void rewriteStateRange(uint32_t *lo, uint32_t *len);
/** the translation of the routine at ea even where a rewrite replaces it (a rewrite can hand a case it does not handle to the original routine); 0 when there is none */
TransFn translatedOnly(uint32_t ea);
extern unsigned long g_emuCalls;               // the number of calls from the generated code into the original's routines so far
extern bool g_rewriteSuspended;                 // true while a test runs the translated routines instead of the rewrites (transLookup)

/** F6/F7 /4../7 (mul, imul, div, idiv) with the operand value d; false after a divide fault */
inline bool mulDiv(int sub, int bits, uint32_t d) {
	if (sub == 4 || sub == 5) {
		if (bits == 8) {
			uint32_t r = sub == 4 ? (uint32_t)(c.ax & 0xFF) * d : (uint32_t)((int32_t)(int8_t)c.ax * (int8_t)d);
			c.ax = (uint16_t)r;
			c.cf = c.of = sub == 4 ? (r >> 8) != 0 : (int16_t)r != (int8_t)r;
		} else {
			uint32_t r = sub == 4 ? (uint32_t)c.ax * d : (uint32_t)((int32_t)(int16_t)c.ax * (int16_t)d);
			c.ax = (uint16_t)r;
			c.dx = (uint16_t)(r >> 16);
			c.cf = c.of = sub == 4 ? c.dx != 0 : (int32_t)r != (int16_t)r;
		}
		return true;
	}
	if (d == 0) {
		fault("division by zero", 0xF7);
		return false;
	}
	if (bits == 8) {
		if (sub == 6) {
			uint32_t q = c.ax / d, r = c.ax % d;
			if (q > 0xFF) { fault("divide overflow", 0xF6); return false; }
			reg8(0) = (uint8_t)q; reg8(4) = (uint8_t)r;
		} else {
			int32_t n = (int16_t)c.ax, dv = (int8_t)d;
			int32_t q = n / dv, r = n % dv;
			if (q > 127 || q < -128) { fault("divide overflow", 0xF6); return false; }
			reg8(0) = (uint8_t)q; reg8(4) = (uint8_t)r;
		}
	} else {
		if (sub == 6) {
			uint32_t n = ((uint32_t)c.dx << 16) | c.ax;
			uint32_t q = n / d, r = n % d;
			if (q > 0xFFFF) { fault("divide overflow", 0xF7); return false; }
			c.ax = (uint16_t)q; c.dx = (uint16_t)r;
		} else {
			int32_t n = (int32_t)(((uint32_t)c.dx << 16) | c.ax), dv = (int16_t)d;
			int32_t q = n / dv, r = n % dv;
			if (q > 32767 || q < -32768) { fault("divide overflow", 0xF7); return false; }
			c.ax = (uint16_t)q; c.dx = (uint16_t)r;
		}
	}
	return true;
}

/** the string instructions (movs, cmps, stos, lods, scas, ins, outs) with their rep prefix (0 none, 1 repne, 2 repe) */
void stringOp(uint8_t op, int rep, int bits);
/** software interrupt */
void softInt(int n);
void fault(const char *what, uint8_t op);
/** a `call` from translated code: bridges to generated and host functions, else runs the target (translated or interpreted); retIp is the return address pushed.
 *  csPushed: `push cs / call near` into a far procedure (the code segment word is already on the stack). */
void callNear(uint16_t target, uint16_t retIp, bool csPushed);
void callFar(uint16_t seg, uint16_t off, uint16_t retIp);
/** `jmp far` / tail jump out of a translated function into the code at seg:off (runs until the frame of the translated function, whose return address is at spLimit, is left) */
void jumpTo(uint16_t seg, uint16_t off, uint16_t spLimit);

} // namespace GW

#endif
