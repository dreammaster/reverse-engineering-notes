/* Runtime for the C++ generated from the original program (reversing/gen_cpp.py).
 *
 * The generated code works on the original's memory: one flat image in which a segment:offset address is paragraph * 16 + offset (the address the
 * disassembly shows).  Data symbols are Var<T> objects holding such an address and behave like an lvalue of type T; stack variables are Loc<T>
 * objects in an emulated stack segment; pointers are plain integers: below 0x10000 an offset in the data segment, a stack pointer is tagged
 * (kStackTag | offset in the stack segment), anything else is a far pointer (segment << 16 | offset).
 */
#ifndef GATEWAY_RT_H
#define GATEWAY_RT_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstddef>

namespace GW {

enum {
	kImageSize = 0x110000,           // image of the original program (< 0xD6000); the heap behind it; the emulated stack and a scratch area in the low memory
#ifdef GW_GAME2
	kDataSeg = 0xA510,               // paragraph of the default data segment (dseg) of Gateway II
	// Gateway II's original has its stack inside the data segment (SS == DS), and code run by the interpreter relies on that (a near pointer to a local is used through DS):
	// the stack is at the top of that segment, beyond the end of the image (which is below offset 0xC000 of it)
	kStackBase = kDataSeg * 16,
	kStackTop = 0xFF00
#else
	kDataSeg = 0xC7F2,               // paragraph of the default data segment (dseg) of Gateway
	kStackBase = 0x00100,            // linear address of the emulated stack segment (0x100..0x80FF; the stack starts at offset 0x7E00)
	kStackTop = 0x7E00
#endif
};
static const intptr_t kStackTag = (intptr_t)1 << 40;

extern uint8_t g_mem[kImageSize];
extern uint32_t g_bridgeArgs;     // linear address of the live arguments of a call from the interpreted code (0 = none): the callee's frame then lies directly below them
extern uint32_t g_sp;                // emulated stack pointer (offset in the stack segment)
/** called by every backward jump of generated code: lets the host run the timer interrupt of the sound driver now and then (a loop that waits for it calls no host function) */
void loopTick();

inline uint8_t *at(uint32_t linear) { return &g_mem[linear]; }

/** pointer value -> host address */
inline uint8_t *resolve(intptr_t p) {
	if (((uint64_t)p >> 40) == 1)
		return at(kStackBase + (uint32_t)(p & 0xFFFF));
	if ((uint64_t)p >= 0x10000)
		return at(((uint32_t)(p >> 16) & 0xFFFF) * 16u + (uint32_t)(p & 0xFFFF));
	return at(kDataSeg * 16u + (uint32_t)p);
}
inline intptr_t farPtr(uint16_t seg, intptr_t off) { return (intptr_t)(((uint32_t)seg << 16) | (uint16_t)off); }
/** far pointer to a linear address; above 1 MB the segment stays 0xFFFF and the offset carries the rest (real mode style wrap) */
inline intptr_t farPtrFromLinear(uint32_t ea) {
	if (ea >= 0x100000)
		return farPtr(0xFFFF, (intptr_t)(ea - 0xFFFF0));
	return farPtr((uint16_t)(ea >> 4), (intptr_t)(ea & 15));
}
/** address of a data symbol as a pointer value (offset in the data segment when it lies in it, otherwise a far pointer) */
inline intptr_t pointerTo(uint32_t ea) {
	uint32_t ds = kDataSeg * 16u;
	if (ea >= ds && ea < ds + 0x10000)
		return farPtr(kDataSeg, (intptr_t)(ea - ds));
	return farPtrFromLinear(ea);
}

/** a data symbol: an lvalue of type T at a fixed address of the image; converts to its offset when used as the offset of memNN(seg, off) */
template <class T> struct Var {
	uint32_t ea;
	uint32_t base;          // linear start of the segment the symbol lives in (0 = unknown): &symbol is the offset in that segment
	explicit Var(uint32_t a, uint32_t b = 0) : ea(a), base(b) {}
	operator T &() const { return *reinterpret_cast<T *>(&g_mem[ea]); }
	T &operator=(T v) const { return *reinterpret_cast<T *>(&g_mem[ea]) = v; }
	intptr_t operator&() const { uint32_t ds = kDataSeg * 16u; if (base) return (intptr_t)((ea - base) & 0xFFFF); return (intptr_t)(ea >= ds && ea < ds + 0x10000 ? ea - ds : (ea & 15)); }
	void setHi(uint16_t v) const { *reinterpret_cast<uint16_t *>(&g_mem[ea + 2]) = v; }
	void setLo(uint16_t v) const { *reinterpret_cast<uint16_t *>(&g_mem[ea]) = v; }
};

/** a variable of the current function's stack frame */
template <class T> struct Loc {
	uint32_t ea;
	explicit Loc(uint32_t a) : ea(a) {}
	operator T &() const { return *reinterpret_cast<T *>(&g_mem[ea]); }
	T &operator=(T v) const { return *reinterpret_cast<T *>(&g_mem[ea]) = v; }
	/** assignment between stack variables copies the value (the implicit copy assignment would copy the variable's address) */
	Loc &operator=(const Loc &o) {
		*reinterpret_cast<T *>(&g_mem[ea]) = *reinterpret_cast<const T *>(&g_mem[o.ea]);
		return *this;
	}
	template <class U> Loc &operator=(const Loc<U> &o) {
		*reinterpret_cast<T *>(&g_mem[ea]) = (T) * reinterpret_cast<const U *>(&g_mem[o.ea]);
		return *this;
	}
	/** offset in the stack segment (the generated code passes SEG_SS as the next word), tagged so that a bare `&var` handed to memcpy/strcpy ... (whose segment word was lost) still resolves to the stack */
	intptr_t operator&() const { return kStackTag | (intptr_t)(ea - kStackBase); }
	void setHi(uint16_t v) const { *reinterpret_cast<uint16_t *>(&g_mem[ea + 2]) = v; }
	void setLo(uint16_t v) const { *reinterpret_cast<uint16_t *>(&g_mem[ea]) = v; }
};

/** the 32 bits at a stack variable (a far pointer kept in two words) */
template <class T> inline intptr_t loc32(const Loc<T> &l) { return (intptr_t) * reinterpret_cast<uint32_t *>(&g_mem[l.ea]); }

/** the stack frame of one function call */
struct Frame {
	uint32_t saved, bp;
	/** `bytes` of locals below bp; `above` bytes (return address + arguments) above it */
	explicit Frame(uint32_t bytes, uint32_t above = 0) : saved(g_sp) {
		if (g_bridgeArgs) {          // called from the interpreted code: the arguments (any number of words, by value structures too) are where the caller pushed them
			bp = g_bridgeArgs - 6;
			g_bridgeArgs = 0;
			g_sp = (bp - kStackBase) - bytes;
			memset(&g_mem[bp - bytes], 0, bytes);
			return;
		}
		g_sp -= bytes + above;
		bp = kStackBase + g_sp + bytes;      // locals are at negative offsets from bp, like in the original
		memset(&g_mem[bp - bytes], 0, bytes + above);
	}
	~Frame() { g_sp = saved; }
};

/** linear address of seg:off; a near pointer to a stack variable (tagged by Loc::operator&) addresses the emulated stack segment whatever segment word accompanies it:
 *  in the original the data and stack segments are the same one, so `mem16(DS, &local)` is legal there */
inline uint32_t linearOf(uint32_t seg, intptr_t off) { return (((uint64_t)off >> 40) == 1) ? (uint32_t)(kStackBase + (off & 0xFFFF)) : ((seg & 0xFFFF) << 4) + (uint32_t)(off & 0xFFFF); }
inline uint8_t &mem8(uint32_t seg, intptr_t off) { return g_mem[linearOf(seg, off)]; }
inline uint16_t &mem16(uint32_t seg, intptr_t off) { return *reinterpret_cast<uint16_t *>(&g_mem[linearOf(seg, off)]); }
inline uint32_t &mem32(uint32_t seg, intptr_t off) { return *reinterpret_cast<uint32_t *>(&g_mem[linearOf(seg, off)]); }
template <class T> inline uint8_t &mem8(uint32_t seg, const Var<T> &v) { return mem8(seg, v.ea - ((seg & 0xFFFF) << 4)); }
template <class T> inline uint16_t &mem16(uint32_t seg, const Var<T> &v) { return mem16(seg, v.ea - ((seg & 0xFFFF) << 4)); }
template <class T> inline uint32_t &mem32(uint32_t seg, const Var<T> &v) { return mem32(seg, v.ea - ((seg & 0xFFFF) << 4)); }

typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef uint8_t uint8;
/** the high byte of a word argument (`arg_1` = byte at bp+7 when the word at bp+6 is `arg_0`): reads and writes go to the parameter word */
struct HiByteRef {
	intptr_t &w;
	explicit HiByteRef(intptr_t &word) : w(word) {}
	operator uint8_t() const { return (uint8_t)((w >> 8) & 0xFF); }
	HiByteRef &operator=(int v) {
		w = (w & ~(intptr_t)0xFF00) | (intptr_t)((v & 0xFF) << 8);
		return *this;
	}
};
typedef uint16_t uint16;
typedef uint32_t uint32;
static const uint32_t DS = kDataSeg;
inline int32_t sext(int32_t v) { return (int16_t)v < 0 ? -1 : 0; }
/** the far pointer (a dword, offset then segment) stored at seg:off, e.g. an element of an array of string pointers */
inline intptr_t exeText(intptr_t seg, intptr_t off) { return (intptr_t)*reinterpret_cast<uint32_t *>(&g_mem[((uint32_t)(seg & 0xFFFF) << 4) + (uint32_t)(off & 0xFFFF)]); }
static const uint32_t SEG_SS = kStackBase >> 4;
static const uint32_t SEG_CS = 0;

inline intptr_t DSEG(uint32_t off) { return (intptr_t)(off & 0xFFFF); }
inline intptr_t DSEGFAR(uint32_t off) { return farPtr(kDataSeg, (intptr_t)(off & 0xFFFF)); }
#define SEG(name) SEG_##name
inline intptr_t FAR(uint32_t seg, intptr_t off) { return farPtr((uint16_t)seg, off); }
inline uint32_t hi(intptr_t v) { return (uint32_t)(v >> 16) & 0xFFFF; }
inline uint32_t lo(intptr_t v) { return (uint32_t)v & 0xFFFF; }
/** a message id is a dword 0xF0bb:id (get_message turns it into text); any other dword is a far pointer to the text */
inline uint32_t MSG(int bank, int id) { return (uint32_t)(id & 0xFFFF) | ((0xF000u + (uint32_t)bank) << 16); }
inline intptr_t TextRef_fromWords(intptr_t lo, intptr_t hi) { return (intptr_t)(((uint32_t)(hi & 0xFFFF) << 16) | (uint32_t)(lo & 0xFFFF)); }
inline intptr_t TextRef(intptr_t v) { return v; }
inline intptr_t TextRef(std::nullptr_t) { return 0; }
inline intptr_t TextRef() { return 0; }
inline intptr_t TextRef(intptr_t a, intptr_t b) { return farPtr((uint16_t)b, a); }

inline void *memcpy(intptr_t dst, intptr_t src, intptr_t n) { return ::memcpy(resolve(dst), resolve(src), (size_t)n); }
inline void *memcpy(intptr_t dlo, intptr_t dhi, intptr_t slo, intptr_t shi, intptr_t n) { return ::memcpy(resolve(farPtr((uint16_t)dhi, dlo)), resolve(farPtr((uint16_t)shi, slo)), (size_t)n); }
inline void *memset(intptr_t lo, intptr_t hi, int v, intptr_t n) { return ::memset(resolve(farPtr((uint16_t)hi, lo)), v, (size_t)n); }
inline void *memset(intptr_t dst, int v, intptr_t n) { return ::memset(resolve(dst), v, (size_t)n); }
/* the inlined string routines the decompiler recognises (the older compiler of Gateway II): one value per pointer, unlike the library functions the host provides */
using ::strlen;
using ::strcpy;
using ::strcat;
inline intptr_t strlen(intptr_t p) { return (intptr_t)::strlen((const char *)resolve(p)); }
inline intptr_t strcpy(intptr_t dst, intptr_t src) { ::strcpy((char *)resolve(dst), (const char *)resolve(src)); return dst; }
inline intptr_t strcat(intptr_t dst, intptr_t src) { ::strcat((char *)resolve(dst), (const char *)resolve(src)); return dst; }

/** the BIOS timer tick counter (18.2 Hz) as the generated code reads it: it advances with every few reads, so that delay loops end */
uint16_t biosTicks();

/** > 0 while a cutscene screen is up: its text is not part of the transcript (see gen_cpp.py, MANUAL_FIXES of sub_7179E) */
extern int g_noLog;

/** function entry tracing of the generated code (GW_TRACE_FN=1 in gw_run) */
extern bool g_traceFn;
void traceEnter(const char *name, intptr_t a0, intptr_t a1);

/** functions of the original that are not generated (DOS, BIOS, hardware, the C library ...): implemented by the host */
intptr_t hostCall(const char *name, const intptr_t *args, int nargs);
/** indirect call through a far pointer to a generated function (see functable.inc) */
intptr_t callIndirectImpl(intptr_t fp, const intptr_t *args, int nargs);

template <class... A> inline intptr_t callIndirect(intptr_t fp, A... a) {
	const intptr_t v[] = {(intptr_t)a..., 0};
	return callIndirectImpl(fp, v, (int)sizeof...(A));
}

#define GW_HOSTFN(name) \
	template <class... A> inline intptr_t name(A... a) { \
		const intptr_t v[] = {(intptr_t)a..., 0}; \
		return GW::hostCall(#name, v, (int)sizeof...(A)); \
	}

} // namespace GW

using namespace GW;

#endif
