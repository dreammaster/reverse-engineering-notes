#include "x86.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

const uint32_t kReturn = 0xFFFF0000;   // the return address that ends a call()

inline uint32_t maskOf(int size) {
	return size == 4 ? 0xFFFFFFFFu : size == 2 ? 0xFFFFu : 0xFFu;
}

inline uint32_t signOf(int size) {
	return size == 4 ? 0x80000000u : size == 2 ? 0x8000u : 0x80u;
}

inline int32_t signExtend(uint32_t v, int size) {
	return size == 4 ? (int32_t)v : size == 2 ? (int32_t)(int16_t)v : (int32_t)(int8_t)v;
}

} // End of anonymous namespace

X86::X86(Host *host) : eip(0), base(0), memLo(0), memSize(0xFFFFFFFF), codeLo(0), codeHi(0), fsBase(0), maxSteps(50000000), _host(host), _cf(false), _pf(false), _zf(false), _sf(false),
	_of(false), _df(false), _top(0), _status(0), _control(0x027F), _fsOverride(false) {
	memset(reg, 0, sizeof(reg));
	emptyFpu();
}

/// An empty x87 register reads as not-a-number; rooms rely on nothing else about the stack's bounds.
void X86::emptyFpu() {
	for (int i = 0; i < 8; i++)
		_st[i] = NAN;
}

bool X86::valid(uint32_t a, int size) const {
	if (a - memLo < memSize && memSize - (a - memLo) >= (uint32_t)size)
		return true;
	fault("access outside guest memory", a);
	return false;
}

uint8_t X86::read8(uint32_t a) const {
	return valid(a, 1) ? *(const uint8_t *)(base + a) : 0;
}

uint16_t X86::read16(uint32_t a) const {
	uint16_t v = 0;
	if (valid(a, 2))
		memcpy(&v, (const void *)(base + a), 2);
	return v;
}

uint32_t X86::read32(uint32_t a) const {
	uint32_t v = 0;
	if (valid(a, 4))
		memcpy(&v, (const void *)(base + a), 4);
	return v;
}

void X86::write8(uint32_t a, uint8_t v) {
	if (valid(a, 1))
		*(uint8_t *)(base + a) = v;
}

void X86::write16(uint32_t a, uint16_t v) {
	if (valid(a, 2))
		memcpy((void *)(base + a), &v, 2);
}

void X86::write32(uint32_t a, uint32_t v) {
	if (valid(a, 4))
		memcpy((void *)(base + a), &v, 4);
}

uint32_t X86::load(uint32_t a, int size) const {
	return size == 4 ? read32(a) : size == 2 ? read16(a) : read8(a);
}

void X86::store(uint32_t a, int size, uint32_t v) {
	if (size == 4)
		write32(a, v);
	else if (size == 2)
		write16(a, (uint16_t)v);
	else
		write8(a, (uint8_t)v);
}

void X86::push(uint32_t v) {
	reg[kEsp] -= 4;
	write32(reg[kEsp], v);
}

uint32_t X86::pop() {
	const uint32_t v = read32(reg[kEsp]);
	reg[kEsp] += 4;
	return v;
}

void X86::fault(const char *what, uint32_t at) const {
	if (_error.empty()) {
		char text[96];
		snprintf(text, sizeof(text), "%s at %08X", what, (unsigned)at);
		_error = text;
	}
}

uint32_t X86::call(uint32_t fn, const uint32_t *args, int numArgs, uint32_t thisPtr) {
	const uint32_t oldEsp = reg[kEsp], oldEip = eip;
	for (int i = numArgs - 1; i >= 0; i--)
		push(args[i]);
	push(kReturn);
	reg[kEcx] = thisPtr;
	eip = fn;
	uint32_t last = 0;   // the latest instruction of the room, for faults
	for (uint64_t steps = 0; eip != kReturn && ok(); steps++) {
		if (steps >= maxSteps)
			fault("step limit", eip);
		else if (eip >= codeLo && eip < codeHi) {
			last = eip;
			step();
		} else if (!_host || !_host->external(*this))
			fault("jump outside the code", eip);
		if (!ok() && _error.find(" by ") == std::string::npos) {
			char text[48];
			snprintf(text, sizeof(text), " by the instruction at %08X", (unsigned)last);
			_error += text;
		}
	}
	reg[kEsp] = oldEsp;
	eip = oldEip;
	return ok() ? reg[kEax] : 0;
}

uint8_t X86::fetch8() {
	return read8(eip++);
}

uint16_t X86::fetch16() {
	const uint16_t v = read16(eip);
	eip += 2;
	return v;
}

uint32_t X86::fetch32() {
	const uint32_t v = read32(eip);
	eip += 4;
	return v;
}

uint32_t X86::fetchImm(int size) {
	return size == 4 ? fetch32() : size == 2 ? fetch16() : fetch8();
}

X86::Operand X86::modrm() {
	const uint8_t m = fetch8();
	const int mod = m >> 6, rm = m & 7;
	Operand o;
	o.ext = (m >> 3) & 7;
	o.isReg = mod == 3;
	o.reg = rm;
	o.addr = 0;
	if (o.isReg)
		return o;
	if (rm == 4) {   // SIB
		const uint8_t s = fetch8();
		const int index = (s >> 3) & 7, baseReg = s & 7;
		if (index != 4)
			o.addr = reg[index] << (s >> 6);
		if (baseReg == 5 && mod == 0)
			o.addr += fetch32();
		else
			o.addr += reg[baseReg];
	} else if (rm == 5 && mod == 0) {
		o.addr = fetch32();
	} else {
		o.addr = reg[rm];
	}
	if (mod == 1)
		o.addr += (int8_t)fetch8();
	else if (mod == 2)
		o.addr += fetch32();
	if (_fsOverride)   // only the exception chain is addressed through fs
		o.addr += fsBase;
	return o;
}

uint32_t X86::getReg(int r, int size) const {
	if (size == 1)
		return (uint8_t)(r < 4 ? reg[r] : reg[r - 4] >> 8);
	return reg[r] & maskOf(size);
}

void X86::setReg(int r, int size, uint32_t v) {
	if (size == 4)
		reg[r] = v;
	else if (size == 2)
		reg[r] = (reg[r] & 0xFFFF0000u) | (v & 0xFFFFu);
	else if (r < 4)
		reg[r] = (reg[r] & 0xFFFFFF00u) | (v & 0xFFu);
	else
		reg[r - 4] = (reg[r - 4] & 0xFFFF00FFu) | ((v & 0xFFu) << 8);
}

uint32_t X86::get(const Operand &o, int size) const {
	return o.isReg ? getReg(o.reg, size) : load(o.addr, size);
}

void X86::set(const Operand &o, int size, uint32_t v) {
	if (o.isReg)
		setReg(o.reg, size, v);
	else
		store(o.addr, size, v);
}

void X86::setResultFlags(uint32_t r, int size) {
	_zf = (r & maskOf(size)) == 0;
	_sf = (r & signOf(size)) != 0;
	uint8_t p = (uint8_t)r;
	p ^= p >> 4;
	p ^= p >> 2;
	p ^= p >> 1;
	_pf = !(p & 1);
}

/// add or adc sbb and sub xor cmp, in the order of their encoding
uint32_t X86::alu(int op, uint32_t a, uint32_t b, int size) {
	const uint32_t mask = maskOf(size), sign = signOf(size);
	a &= mask;
	b &= mask;
	uint32_t r;
	switch (op) {
	case 0:
	case 2: {
		const uint64_t wide = (uint64_t)a + b + (op == 2 && _cf ? 1 : 0);
		r = (uint32_t)wide & mask;
		_cf = wide > mask;
		_of = (~(a ^ b) & (a ^ r) & sign) != 0;
		break;
	}
	case 3:
	case 5:
	case 7: {
		const uint64_t take = (uint64_t)b + (op == 3 && _cf ? 1 : 0);
		r = (uint32_t)(a - take) & mask;
		_cf = (uint64_t)a < take;
		_of = ((a ^ b) & (a ^ r) & sign) != 0;
		break;
	}
	default:
		r = op == 1 ? a | b : op == 4 ? a & b : a ^ b;
		_cf = _of = false;
		break;
	}
	setResultFlags(r, size);
	return r;
}

uint32_t X86::incDec(uint32_t a, int delta, int size) {
	const bool carry = _cf;
	const uint32_t r = alu(delta > 0 ? 0 : 5, a, 1, size);
	_cf = carry;
	return r;
}

/// rol ror rcl rcr shl shr sal sar
uint32_t X86::shift(int op, uint32_t a, unsigned count, int size) {
	const uint32_t mask = maskOf(size), sign = signOf(size);
	const unsigned bits = size * 8;
	count &= 31;
	a &= mask;
	if (!count)
		return a;
	uint32_t r = a;
	switch (op) {
	case 0:
	case 1:
		for (unsigned i = 0; i < count; i++) {
			if (op == 0) {
				_cf = (r & sign) != 0;
				r = ((r << 1) | (_cf ? 1 : 0)) & mask;
			} else {
				_cf = (r & 1) != 0;
				r = (r >> 1) | (_cf ? sign : 0);
			}
		}
		_of = op == 0 ? _cf != ((r & sign) != 0) : ((r ^ (r << 1)) & sign) != 0;
		return r;
	case 2:
	case 3:
		for (unsigned i = 0; i < count; i++) {
			const bool carry = _cf;
			if (op == 2) {
				_cf = (r & sign) != 0;
				r = ((r << 1) | (carry ? 1 : 0)) & mask;
			} else {
				_cf = (r & 1) != 0;
				r = (r >> 1) | (carry ? sign : 0);
			}
		}
		_of = ((r & sign) != 0) != _cf;
		return r;
	case 5:
		_cf = count <= bits && ((a >> (count - 1)) & 1);
		r = count < bits ? a >> count : 0;
		_of = (a & sign) != 0;
		break;
	case 7: {
		const int32_t s = signExtend(a, size);
		_cf = (s >> (count > bits ? bits - 1 : count - 1)) & 1;
		r = (uint32_t)(s >> (count >= bits ? bits - 1 : count)) & mask;
		_of = false;
		break;
	}
	default:
		_cf = count <= bits && ((a >> (bits - count)) & 1);
		r = count < bits ? (a << count) & mask : 0;
		_of = ((r & sign) != 0) != _cf;
		break;
	}
	setResultFlags(r, size);
	return r;
}

bool X86::condition(int cc) const {
	bool r = false;
	switch (cc >> 1) {
	case 0:
		r = _of;
		break;
	case 1:
		r = _cf;
		break;
	case 2:
		r = _zf;
		break;
	case 3:
		r = _cf || _zf;
		break;
	case 4:
		r = _sf;
		break;
	case 5:
		r = _pf;
		break;
	case 6:
		r = _sf != _of;
		break;
	case 7:
		r = _zf || _sf != _of;
		break;
	}
	return (cc & 1) ? !r : r;
}

uint32_t X86::flags() const {
	return 2 | (_cf ? 1 : 0) | (_pf ? 4 : 0) | (_zf ? 0x40 : 0) | (_sf ? 0x80 : 0) | (_df ? 0x400 : 0) | (_of ? 0x800 : 0);
}

void X86::setFlags(uint32_t f) {
	_cf = f & 1;
	_pf = f & 4;
	_zf = f & 0x40;
	_sf = f & 0x80;
	_df = f & 0x400;
	_of = f & 0x800;
}

/// movs cmps stos lods scas; repeat: 0 none, 0xF3 rep / repe, 0xF2 repne
void X86::stringOp(uint8_t op, int size, int repeat) {
	const uint32_t step = _df ? (uint32_t) - size : (uint32_t)size;
	const int kind = op & 0xFE;
	while (!repeat || reg[kEcx]) {
		switch (kind) {
		case 0xA4:
			store(reg[kEdi], size, load(reg[kEsi], size));
			reg[kEsi] += step;
			reg[kEdi] += step;
			break;
		case 0xA6:
			alu(7, load(reg[kEsi], size), load(reg[kEdi], size), size);
			reg[kEsi] += step;
			reg[kEdi] += step;
			break;
		case 0xAA:
			store(reg[kEdi], size, getReg(kEax, size));
			reg[kEdi] += step;
			break;
		case 0xAC:
			setReg(kEax, size, load(reg[kEsi], size));
			reg[kEsi] += step;
			break;
		default:
			alu(7, getReg(kEax, size), load(reg[kEdi], size), size);
			reg[kEdi] += step;
			break;
		}
		if (!repeat)
			break;
		reg[kEcx]--;
		if ((kind == 0xA6 || kind == 0xAE) && _zf != (repeat == 0xF3))
			break;
	}
}

/// F6 / F7: test not neg mul imul div idiv
void X86::group3(int size) {
	const Operand o = modrm();
	const uint32_t v = get(o, size);
	const unsigned bits = size * 8;
	switch (o.ext) {
	case 0:
	case 1:
		alu(4, v, fetchImm(size), size);
		break;
	case 2:
		set(o, size, ~v);
		break;
	case 3:
		set(o, size, alu(5, 0, v, size));
		break;
	case 4:
	case 5: {
		const uint64_t product = o.ext == 4 ? (uint64_t)getReg(kEax, size) * v
		                         : (uint64_t)((int64_t)signExtend(getReg(kEax, size), size) * signExtend(v, size));
		const uint32_t low = (uint32_t)product & maskOf(size), high = (uint32_t)(product >> bits) & maskOf(size);
		if (size == 1) {
			setReg(kEax, 2, (high << 8) | low);
		} else {
			setReg(kEax, size, low);
			setReg(kEdx, size, high);
		}
		_cf = _of = o.ext == 4 ? high != 0 : (int64_t)product != (int64_t)signExtend(low, size);
		break;
	}
	default: {
		if (!v) {
			fault("division by zero", eip);
			break;
		}
		const uint64_t dividend = size == 1 ? getReg(kEax, 2) : ((uint64_t)getReg(kEdx, size) << bits) | getReg(kEax, size);
		uint32_t quotient, remainder;
		if (o.ext == 6) {
			quotient = (uint32_t)(dividend / v);
			remainder = (uint32_t)(dividend % v);
		} else {
			const int64_t n = size == 4 ? (int64_t)dividend : size == 2 ? (int64_t)(int32_t)dividend : (int64_t)(int16_t)dividend;
			const int64_t d = signExtend(v, size);
			if (d == -1 && n == INT64_MIN) {
				fault("division overflow", eip);
				break;
			}
			quotient = (uint32_t)(n / d);
			remainder = (uint32_t)(n % d);
		}
		if (size == 1) {
			setReg(kEax, 2, ((remainder & 0xFF) << 8) | (quotient & 0xFF));
		} else {
			setReg(kEax, size, quotient);
			setReg(kEdx, size, remainder);
		}
		break;
	}
	}
}

void X86::step() {
	const uint32_t start = eip;
	int size = 4, repeat = 0;
	_fsOverride = false;
	uint8_t op;
	for (;;) {
		op = fetch8();
		if (op == 0x66)
			size = 2;
		else if (op == 0x64)
			_fsOverride = true;
		else if (op == 0xF2 || op == 0xF3)
			repeat = op;
		else if (op != 0xF0 && op != 0x26 && op != 0x2E && op != 0x36 && op != 0x3E)
			break;
	}

	if (op < 0x40 && (op & 7) < 6) {   // the eight arithmetic operations
		const int kind = op >> 3, form = op & 7;
		const int width = (form & 1) ? size : 1;
		uint32_t r;
		if (form < 2) {
			const Operand o = modrm();
			r = alu(kind, get(o, width), getReg(o.ext, width), width);
			if (kind != 7)
				set(o, width, r);
		} else if (form < 4) {
			const Operand o = modrm();
			r = alu(kind, getReg(o.ext, width), get(o, width), width);
			if (kind != 7)
				setReg(o.ext, width, r);
		} else {
			r = alu(kind, getReg(kEax, width), fetchImm(width), width);
			if (kind != 7)
				setReg(kEax, width, r);
		}
		return;
	}
	if (op >= 0x40 && op < 0x50) {
		setReg(op & 7, size, incDec(getReg(op & 7, size), op < 0x48 ? 1 : -1, size));
		return;
	}
	if (op >= 0x50 && op < 0x58) {
		push(reg[op & 7]);
		return;
	}
	if (op >= 0x58 && op < 0x60) {
		const uint32_t v = pop();
		reg[op & 7] = v;
		return;
	}
	if (op >= 0x70 && op < 0x80) {
		const int8_t d = (int8_t)fetch8();
		if (condition(op & 15))
			eip += d;
		return;
	}
	if (op >= 0x91 && op < 0x98) {
		const uint32_t v = getReg(kEax, size);
		setReg(kEax, size, getReg(op & 7, size));
		setReg(op & 7, size, v);
		return;
	}
	if (op >= 0xB0 && op < 0xC0) {
		const int width = op < 0xB8 ? 1 : size;
		setReg(op & 7, width, fetchImm(width));
		return;
	}
	if (op >= 0xD8 && op < 0xE0) {
		stepFpu(op);
		return;
	}

	const int width = (op & 1) ? size : 1;
	switch (op) {
	case 0x0F:
		stepTwoByte(size);
		break;
	case 0x60: {
		const uint32_t esp = reg[kEsp];
		for (int i = 0; i < 8; i++)
			push(i == kEsp ? esp : reg[i]);
		break;
	}
	case 0x61:
		for (int i = 7; i >= 0; i--) {
			const uint32_t v = pop();
			if (i != kEsp)
				reg[i] = v;
		}
		break;
	case 0x68:
		push(fetchImm(size));
		break;
	case 0x6A:
		push((uint32_t)(int32_t)(int8_t)fetch8());
		break;
	case 0x69:
	case 0x6B: {
		const Operand o = modrm();
		const int64_t a = signExtend(get(o, size), size);
		const int64_t b = op == 0x6B ? (int8_t)fetch8() : signExtend(fetchImm(size), size);
		const uint32_t r = (uint32_t)(a * b) & maskOf(size);
		setReg(o.ext, size, r);
		_cf = _of = a * b != signExtend(r, size);
		break;
	}
	case 0x80:
	case 0x81:
	case 0x83: {
		const Operand o = modrm();
		const uint32_t imm = op == 0x83 ? (uint32_t)(int32_t)(int8_t)fetch8() : fetchImm(width);
		const uint32_t r = alu(o.ext, get(o, width), imm, width);
		if (o.ext != 7)
			set(o, width, r);
		break;
	}
	case 0x84:
	case 0x85: {
		const Operand o = modrm();
		alu(4, get(o, width), getReg(o.ext, width), width);
		break;
	}
	case 0x86:
	case 0x87: {
		const Operand o = modrm();
		const uint32_t v = get(o, width);
		set(o, width, getReg(o.ext, width));
		setReg(o.ext, width, v);
		break;
	}
	case 0x88:
	case 0x89: {
		const Operand o = modrm();
		set(o, width, getReg(o.ext, width));
		break;
	}
	case 0x8A:
	case 0x8B: {
		const Operand o = modrm();
		setReg(o.ext, width, get(o, width));
		break;
	}
	case 0x8D: {
		const Operand o = modrm();
		setReg(o.ext, size, o.addr);
		break;
	}
	case 0x8F: {
		const uint32_t v = pop();
		const Operand o = modrm();
		set(o, size, v);
		break;
	}
	case 0x90:
	case 0x9B:
		break;
	case 0x98:
		if (size == 4)
			reg[kEax] = (uint32_t)(int32_t)(int16_t)reg[kEax];
		else
			setReg(kEax, 2, (uint32_t)(int32_t)(int8_t)reg[kEax]);
		break;
	case 0x99:
		setReg(kEdx, size, (getReg(kEax, size) & signOf(size)) ? 0xFFFFFFFFu : 0);
		break;
	case 0x9C:
		push(flags());
		break;
	case 0x9D:
		setFlags(pop());
		break;
	case 0x9E:
		setFlags((flags() & ~0xFFu) | (getReg(4, 1)));
		break;
	case 0x9F:
		setReg(4, 1, flags() & 0xFF);
		break;
	case 0xA0:
	case 0xA1:
	case 0xA2:
	case 0xA3: {
		uint32_t a = fetch32();
		if (_fsOverride)
			a += fsBase;
		if (op < 0xA2)
			setReg(kEax, width, load(a, width));
		else
			store(a, width, getReg(kEax, width));
		break;
	}
	case 0xA4:
	case 0xA5:
	case 0xA6:
	case 0xA7:
	case 0xAA:
	case 0xAB:
	case 0xAC:
	case 0xAD:
	case 0xAE:
	case 0xAF:
		stringOp(op, width, repeat);
		break;
	case 0xA8:
	case 0xA9:
		alu(4, getReg(kEax, width), fetchImm(width), width);
		break;
	case 0xC0:
	case 0xC1:
	case 0xD0:
	case 0xD1:
	case 0xD2:
	case 0xD3: {
		const Operand o = modrm();
		const unsigned count = op < 0xC2 ? fetch8() : op < 0xD2 ? 1 : reg[kEcx] & 0xFF;
		set(o, width, shift(o.ext, get(o, width), count, width));
		break;
	}
	case 0xC2: {
		const uint16_t n = fetch16();
		eip = pop();
		reg[kEsp] += n;
		break;
	}
	case 0xC3:
		eip = pop();
		break;
	case 0xC6:
	case 0xC7: {
		const Operand o = modrm();
		set(o, width, fetchImm(width));
		break;
	}
	case 0xC9:
		reg[kEsp] = reg[kEbp];
		reg[kEbp] = pop();
		break;
	case 0xE0:
	case 0xE1:
	case 0xE2:
	case 0xE3: {
		const int8_t d = (int8_t)fetch8();
		bool jump;
		if (op == 0xE3) {
			jump = reg[kEcx] == 0;
		} else {
			reg[kEcx]--;
			jump = reg[kEcx] != 0 && (op == 0xE2 || _zf == (op == 0xE1));
		}
		if (jump)
			eip += d;
		break;
	}
	case 0xE8: {
		const uint32_t d = fetch32();
		push(eip);
		eip += d;
		break;
	}
	case 0xE9: {
		const uint32_t d = fetch32();
		eip += d;
		break;
	}
	case 0xEB: {
		const int8_t d = (int8_t)fetch8();
		eip += d;
		break;
	}
	case 0xF5:
		_cf = !_cf;
		break;
	case 0xF6:
	case 0xF7:
		group3(width);
		break;
	case 0xF8:
	case 0xF9:
		_cf = op == 0xF9;
		break;
	case 0xFC:
	case 0xFD:
		_df = op == 0xFD;
		break;
	case 0xFE:
	case 0xFF: {
		const Operand o = modrm();
		if (o.ext < 2) {
			set(o, width, incDec(get(o, width), o.ext == 0 ? 1 : -1, width));
		} else if (op == 0xFF && o.ext == 2) {
			const uint32_t target = get(o, 4);
			push(eip);
			eip = target;
		} else if (op == 0xFF && o.ext == 4) {
			eip = get(o, 4);
		} else if (op == 0xFF && o.ext == 6) {
			push(get(o, 4));
		} else {
			fault("unsupported instruction", start);
		}
		break;
	}
	default:
		fault("unsupported instruction", start);
		break;
	}
}

void X86::stepTwoByte(int size) {
	const uint32_t start = eip - 1;
	const uint8_t op = fetch8();
	if (op >= 0x80 && op < 0x90) {
		const uint32_t d = fetch32();
		if (condition(op & 15))
			eip += d;
		return;
	}
	if (op >= 0x90 && op < 0xA0) {
		const Operand o = modrm();
		set(o, 1, condition(op & 15) ? 1 : 0);
		return;
	}
	switch (op) {
	case 0xA3:
	case 0xAB:
	case 0xB3:
	case 0xBB:
	case 0xBA: {   // bt bts btr btc
		const Operand o = modrm();
		int kind = (op >> 3) & 3;
		int32_t bit;
		if (op == 0xBA) {
			kind = o.ext & 3;
			bit = fetch8() & (size * 8 - 1);
		} else {
			bit = signExtend(getReg(o.ext, size), size);
		}
		uint32_t a = o.addr, v;
		const int b = bit & (size * 8 - 1);
		if (o.isReg) {
			v = getReg(o.reg, size);
		} else {
			a += (bit >> (size == 4 ? 5 : 4)) * size;   // a bit string: the word the bit falls in
			v = load(a, size);
		}
		_cf = (v >> b) & 1;
		if (kind != 0) {
			v = kind == 1 ? v | (1u << b) : kind == 2 ? v & ~(1u << b) : v ^ (1u << b);
			if (o.isReg)
				setReg(o.reg, size, v);
			else
				store(a, size, v);
		}
		break;
	}
	case 0xA4:
	case 0xA5:
	case 0xAC:
	case 0xAD: {   // shld shrd
		const Operand o = modrm();
		const unsigned bits = size * 8;
		const unsigned count = ((op & 1) ? reg[kEcx] : fetch8()) & 31;
		if (!count || count > bits)
			break;
		const uint32_t dst = get(o, size), src = getReg(o.ext, size);
		uint32_t r;
		if (op < 0xA8) {
			const uint64_t pair = ((uint64_t)dst << bits) | src;
			r = (uint32_t)(pair >> (bits - count)) & maskOf(size);
			_cf = (dst >> (bits - count)) & 1;
		} else {
			const uint64_t pair = ((uint64_t)src << bits) | dst;
			r = (uint32_t)(pair >> count) & maskOf(size);
			_cf = (dst >> (count - 1)) & 1;
		}
		setResultFlags(r, size);
		set(o, size, r);
		break;
	}
	case 0xAF: {
		const Operand o = modrm();
		const int64_t p = (int64_t)signExtend(getReg(o.ext, size), size) * signExtend(get(o, size), size);
		setReg(o.ext, size, (uint32_t)p);
		_cf = _of = p != signExtend((uint32_t)p & maskOf(size), size);
		break;
	}
	case 0xB6:
	case 0xB7:
	case 0xBE:
	case 0xBF: {
		const Operand o = modrm();
		const int from = (op & 1) ? 2 : 1;
		const uint32_t v = get(o, from);
		setReg(o.ext, size, op >= 0xBE ? (uint32_t)signExtend(v, from) : v);
		break;
	}
	case 0xBC:
	case 0xBD: {
		const Operand o = modrm();
		const uint32_t v = get(o, size);
		_zf = v == 0;
		if (v) {
			int b = op == 0xBC ? 0 : size * 8 - 1;
			while (!((v >> b) & 1))
				b += op == 0xBC ? 1 : -1;
			setReg(o.ext, size, b);
		}
		break;
	}
	default:
		fault("unsupported instruction", start);
		break;
	}
}

/* x87. Registers are doubles: the rooms compute with doubles and never rely on the 80 bit format. */

void X86::fpush(double v) {
	_top = (_top - 1) & 7;
	_st[_top] = v;
}

double X86::fpop() {
	const double v = _st[_top];
	_st[_top] = NAN;
	_top = (_top + 1) & 7;
	return v;
}

void X86::fcompare(double a, double b) {
	_status &= ~0x4500;
	if (a != a || b != b)
		_status |= 0x4500;
	else if (a < b)
		_status |= 0x0100;
	else if (a == b)
		_status |= 0x4000;
}

/// fadd fmul (fcom fcomp) fsub fsubr fdiv fdivr
double X86::farith(int op, double a, double b) const {
	switch (op) {
	case 0:
		return a + b;
	case 1:
		return a * b;
	case 4:
		return a - b;
	case 5:
		return b - a;
	case 6:
		return a / b;
	default:
		return b / a;
	}
}

/// Round as the control word says (the run time's float to int conversion sets it to truncate).
double X86::fround(double v) const {
	switch ((_control >> 10) & 3) {
	case 0:
		return nearbyint(v);
	case 1:
		return floor(v);
	case 2:
		return ceil(v);
	default:
		return trunc(v);
	}
}

double X86::loadFloat(uint32_t a, int size) const {
	if (size == 4) {
		const uint32_t u = read32(a);
		float f;
		memcpy(&f, &u, 4);
		return f;
	}
	const uint64_t u = read32(a) | ((uint64_t)read32(a + 4) << 32);
	double d;
	memcpy(&d, &u, 8);
	return d;
}

void X86::storeFloat(uint32_t a, int size, double v) {
	if (size == 4) {
		const float f = (float)v;
		uint32_t u;
		memcpy(&u, &f, 4);
		write32(a, u);
	} else {
		uint64_t u;
		memcpy(&u, &v, 8);
		write32(a, (uint32_t)u);
		write32(a + 4, (uint32_t)(u >> 32));
	}
}

void X86::stepFpu(uint8_t op) {
	const uint32_t start = eip - 1;
	const uint8_t m = read8(eip);
	if (m < 0xC0) {   // a memory operand
		const Operand o = modrm();
		switch (op) {
		case 0xD8:
		case 0xDC:
		case 0xDA:
		case 0xDE: {
			double v;
			if (op == 0xD8)
				v = loadFloat(o.addr, 4);
			else if (op == 0xDC)
				v = loadFloat(o.addr, 8);
			else if (op == 0xDA)
				v = (int32_t)read32(o.addr);
			else
				v = (int16_t)read16(o.addr);
			if (o.ext == 2 || o.ext == 3) {
				fcompare(st(0), v);
				if (o.ext == 3)
					fpop();
			} else {
				st(0) = farith(o.ext, st(0), v);
			}
			return;
		}
		case 0xD9:
		case 0xDD: {
			const int size = op == 0xD9 ? 4 : 8;
			if (o.ext == 0)
				fpush(loadFloat(o.addr, size));
			else if (o.ext == 2)
				storeFloat(o.addr, size, st(0));
			else if (o.ext == 3)
				storeFloat(o.addr, size, fpop());
			else if (op == 0xD9 && o.ext == 5)
				_control = read16(o.addr);
			else if (op == 0xD9 && o.ext == 7)
				write16(o.addr, _control);
			else if (op == 0xDD && o.ext == 7)
				write16(o.addr, (uint16_t)((_status & ~0x3800) | (_top << 11)));
			else
				break;
			return;
		}
		case 0xDB:
		case 0xDF: {
			if (op == 0xDF && o.ext == 5) {   // fild qword
				fpush((double)(int64_t)(read32(o.addr) | ((uint64_t)read32(o.addr + 4) << 32)));
				return;
			}
			if (op == 0xDF && o.ext == 7) {   // fistp qword
				const int64_t v = (int64_t)fround(fpop());
				write32(o.addr, (uint32_t)v);
				write32(o.addr + 4, (uint32_t)((uint64_t)v >> 32));
				return;
			}
			const int size = op == 0xDB ? 4 : 2;
			if (o.ext == 0) {
				fpush(size == 4 ? (double)(int32_t)read32(o.addr) : (double)(int16_t)read16(o.addr));
				return;
			}
			if (o.ext == 2 || o.ext == 3 || o.ext == 1) {
				const double v = o.ext == 1 ? trunc(st(0)) : fround(st(0));
				store(o.addr, size, (uint32_t)(int32_t)v);
				if (o.ext != 2)
					fpop();
				return;
			}
			break;
		}
		}
		fault("unsupported x87 instruction", start);
		return;
	}

	eip++;
	const int i = m & 7, group = (m >> 3) & 7;
	switch (op) {
	case 0xD8:
		if (group == 2 || group == 3) {
			fcompare(st(0), st(i));
			if (group == 3)
				fpop();
		} else {
			st(0) = farith(group, st(0), st(i));
		}
		return;
	case 0xDC:
	case 0xDE:
		if (op == 0xDE && m == 0xD9) {   // fcompp
			fcompare(st(0), st(1));
			fpop();
			fpop();
			return;
		}
		if (group == 2 || group == 3)
			break;
		// with st(i) as the destination the encodings of sub / subr and div / divr change places
		st(i) = farith(group >= 4 ? group ^ 1 : group, st(i), st(0));
		if (op == 0xDE)
			fpop();
		return;
	case 0xD9:
		if (group == 0) {
			const double v = st(i);
			fpush(v);
			return;
		}
		if (group == 1) {
			const double v = st(0);
			st(0) = st(i);
			st(i) = v;
			return;
		}
		switch (m) {
		case 0xD0:
			return;
		case 0xE0:
			st(0) = -st(0);
			return;
		case 0xE1:
			st(0) = fabs(st(0));
			return;
		case 0xE4:
			fcompare(st(0), 0.0);
			return;
		case 0xE8:
			fpush(1.0);
			return;
		case 0xE9:
			fpush(3.32192809488736234787);
			return;   // log2(10)
		case 0xEA:
			fpush(1.44269504088896340736);
			return;   // log2(e)
		case 0xEB:
			fpush(3.14159265358979323846);
			return;
		case 0xEC:
			fpush(0.30102999566398119521);
			return;   // log10(2)
		case 0xED:
			fpush(0.69314718055994530942);
			return;   // ln(2)
		case 0xEE:
			fpush(0.0);
			return;
		case 0xF0:
			st(0) = pow(2.0, st(0)) - 1.0;
			return;
		case 0xF1: {
			const double x = fpop();
			st(0) = st(0) * (log(x) / log(2.0));
			return;
		}
		case 0xF2:
			st(0) = tan(st(0));
			fpush(1.0);
			return;
		case 0xF3: {
			const double x = fpop();
			st(0) = atan2(st(0), x);
			return;
		}
		case 0xF8:
			st(0) = fmod(st(0), st(1));
			_status &= ~0x0400;
			return;
		case 0xFA:
			st(0) = sqrt(st(0));
			return;
		case 0xFB: {
			const double v = st(0);
			st(0) = sin(v);
			fpush(cos(v));
			_status &= ~0x0400;
			return;
		}
		case 0xFC:
			st(0) = fround(st(0));
			return;
		case 0xFD:
			st(0) = st(0) * pow(2.0, trunc(st(1)));
			return;
		case 0xFE:
			st(0) = sin(st(0));
			_status &= ~0x0400;
			return;
		case 0xFF:
			st(0) = cos(st(0));
			_status &= ~0x0400;
			return;
		}
		break;
	case 0xDA:
		if (m == 0xE9) {   // fucompp
			fcompare(st(0), st(1));
			fpop();
			fpop();
			return;
		}
		break;
	case 0xDB:
		if (m == 0xE2) {
			_status &= 0x7F00;
			return;
		}
		if (m == 0xE3) {
			_control = 0x037F;
			_status = 0;
			_top = 0;
			emptyFpu();
			return;
		}
		break;
	case 0xDD:
		if (group == 0) {   // ffree
			st(i) = NAN;
			return;
		}
		if (group == 2 || group == 3) {
			st(i) = st(0);
			if (group == 3)
				fpop();
			return;
		}
		if (group == 4 || group == 5) {
			fcompare(st(0), st(i));
			if (group == 5)
				fpop();
			return;
		}
		break;
	case 0xDF:
		if (m == 0xE0) {
			setReg(kEax, 2, (_status & ~0x3800) | (_top << 11));
			return;
		}
		break;
	}
	fault("unsupported x87 instruction", start);
}
