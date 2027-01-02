#pragma once
// Test scaffolding: the register set of the original program and the table of the routines that wlrctest can compare with the
// 8086 emulator. Each entry of tools/recomp/ports.txt pairs an address with an adapter that moves registers into a C++ call.
#include "wasteland1/host.h"
#include "wasteland1/machine.h"
#include <cstdint>

namespace wl {
namespace rc {

union Reg16 {
	uint16_t x;
	struct { uint8_t l, h; } b;
};

struct Regs {
	Reg16 a, b, c, d;        // AX BX CX DX
	uint16_t si = 0, di = 0, bp = 0, sp = 0;
	uint16_t es = 0, cs = 0x1000, ss = 0, ds = 0;
	bool cf = false, pf = false, af = false, zf = false, sf = false, of = false, df = false, ifl = true, tf = false;
	Regs() { a.x = b.x = c.x = d.x = 0; }

	uint16_t flags() const {
		return uint16_t(0x0002 | (cf ? 1 : 0) | (pf ? 4 : 0) | (af ? 0x10 : 0) | (zf ? 0x40 : 0) | (sf ? 0x80 : 0) | (tf ? 0x100 : 0) | (ifl ? 0x200 : 0) | (df ? 0x400 : 0) | (of ? 0x800 : 0));
	}
	void setFlags(uint16_t f) {
		cf = f & 1; pf = f & 4; af = f & 0x10; zf = f & 0x40; sf = f & 0x80; tf = f & 0x100; ifl = f & 0x200; df = f & 0x400; of = f & 0x800;
	}
};

// ---- memory ---------------------------------------------------------------------------------------------------------
inline uint32_t lin(uint16_t seg, uint16_t off) { return ((uint32_t(seg) << 4) + off) & 0xFFFFF; }

inline uint8_t rb(Machine &m, uint16_t seg, uint16_t off) {
	const uint32_t a = lin(seg, off);
	if (a >= 0xA0000 && a < 0xB0000) return m.ega.read(a);
	return m.mem[a];
}
inline uint16_t rw(Machine &m, uint16_t seg, uint16_t off) { return uint16_t(rb(m, seg, off) | (rb(m, seg, uint16_t(off + 1)) << 8)); }
inline void wb(Machine &m, uint16_t seg, uint16_t off, uint8_t v) {
	const uint32_t a = lin(seg, off);
	if (a >= 0xA0000 && a < 0xB0000) { m.ega.write(a, v); return; }
	m.mem[a] = v;
}
inline void ww(Machine &m, uint16_t seg, uint16_t off, uint16_t v) { wb(m, seg, off, uint8_t(v)); wb(m, seg, uint16_t(off + 1), uint8_t(v >> 8)); }

inline void push(Machine &m, Regs &r, uint16_t v) { r.sp = uint16_t(r.sp - 2); ww(m, r.ss, r.sp, v); }
inline uint16_t pop(Machine &m, Regs &r) { const uint16_t v = rw(m, r.ss, r.sp); r.sp = uint16_t(r.sp + 2); return v; }

// `junk` names the registers and flags the original leaves undefined, wlrctest does not compare them.
enum Junk : uint32_t {
	j_al = 1u << 0, j_ah = 1u << 1, j_bl = 1u << 2, j_bh = 1u << 3, j_cl = 1u << 4, j_ch = 1u << 5, j_dl = 1u << 6, j_dh = 1u << 7,
	j_si = 1u << 8, j_di = 1u << 9, j_bp = 1u << 10, j_cf = 1u << 11, j_zf = 1u << 12, j_sf = 1u << 13, j_pf = 1u << 14, j_of = 1u << 15,
	j_af = 1u << 16, j_df = 1u << 17, j_sp = 1u << 18, j_es = 1u << 19,
	j_ax = j_al | j_ah, j_bx = j_bl | j_bh, j_cx = j_cl | j_ch, j_dx = j_dl | j_dh,
};
struct PortInfo { uint16_t address; const char *name; uint32_t junk; const uint16_t *scratch; };   // scratch: data segment offset ranges (lo, hi pairs, 0xFFFF end) the original uses as temporaries
extern const PortInfo kPortInfo[];                 // generated from ports.txt, terminated by a null name
bool runPort(Machine &m, Regs &r, uint16_t address);   // false: no adapter for this address

} // namespace rc
} // namespace wl
