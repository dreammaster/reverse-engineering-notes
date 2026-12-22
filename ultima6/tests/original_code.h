// Savage Empire's GAME.EXE on the 8086 interpreter, for tests that run a routine of the original and compare it with the engine (see tests/test_se_original.cpp).
// The image is at paragraph 0x1000, so an address of the IDB (the "flat" address) is the linear address here; DS is 0x3FA6, a variable's offset is its flat address less 0x3FA60.

#ifndef ULTIMA6_TESTS_ORIGINAL_CODE_H
#define ULTIMA6_TESTS_ORIGINAL_CODE_H

#include "engine/cpu8086.h"
#include "files/data_file.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>

namespace Ultima6 {

class OriginalExe {
public:
	static constexpr uint16_t IMAGE_SEG = 0x1000, STACK_SEG = 0x8000, RET_SEG = 0x9F00;
	uint16_t DS_SEG = 0x3FA6;

	Cpu8086 cpu;
	bool tracing = false;
	std::vector<uint32_t> executed; // the addresses run while `tracing` (for finding out where a routine went)

	/** The executable (unpacked) and the IDB's idc: the segments are read from its add_segm_ex lines and DS is the one it makes a DATA segment. */
	bool load(const char *path, const char *idc) {
		if (!readSegments(idc))
			return false;
		Bytes exe;
		if (!readFile(path, exe) || exe.size() < 0x40 || exe[0] != 'M')
			return false;
		auto w = [&](size_t o) { return (uint32_t)(exe[o] | (exe[o + 1] << 8)); };
		size_t header = w(8) * 16, relocs = w(6), table = w(0x18);
		size_t total = (w(4) - 1) * 512 + w(2);
		_pristine.assign(&exe[header], &exe[0] + total);
		std::memcpy(cpu.memory() + Cpu8086::linear(IMAGE_SEG, 0), &exe[header], total - header);
		for (size_t i = 0; i < relocs; ++i) {
			size_t at = table + 4 * i;
			uint16_t off = (uint16_t)w(at), seg = (uint16_t)w(at + 2);
			uint16_t v = cpu.read16((uint16_t)(seg + IMAGE_SEG), off);
			cpu.write16((uint16_t)(seg + IMAGE_SEG), off, (uint16_t)(v + IMAGE_SEG));
		}
		cpu.onStep = [this](const Cpu8086 &cc) {
			Cpu8086 &c = const_cast<Cpu8086 &>(cc);
			if (tracing)
				executed.push_back(Cpu8086::linear(c.cs, c.ip));
			auto wt = _watch.find(Cpu8086::linear(c.cs, c.ip));
			if (wt != _watch.end())
				wt->second(c);
			auto it = _stubs.find(Cpu8086::linear(c.cs, c.ip));
			if (it == _stubs.end())
				return;
			it->second.run(c);
			c.ip = c.pop16();
			c.cs = c.pop16();
			c.sp = (uint16_t)(c.sp + it->second.argBytes);
		};
		return true;
	}

	/** The segment and offset of a flat address (the segments of the IDB). */
	void segOff(uint32_t flat, uint16_t &seg, uint16_t &off) const {
		uint32_t best = 0;
		for (const auto &s : _segs)
			if (s.first <= flat)
				best = s.second;
		seg = (uint16_t)best;
		off = (uint16_t)(flat - (best << 4));
	}
	uint16_t dsOff(uint32_t flat) const {
		return (uint16_t)(flat - ((uint32_t)DS_SEG << 4));
	}
	uint8_t b(uint32_t flat) const {
		return cpu.read8(DS_SEG, dsOff(flat));
	}
	uint16_t w(uint32_t flat) const {
		return cpu.read16(DS_SEG, dsOff(flat));
	}
	void setB(uint32_t flat, uint8_t v) {
		cpu.write8(DS_SEG, dsOff(flat), v);
	}
	void setW(uint32_t flat, uint16_t v) {
		cpu.write16(DS_SEG, dsOff(flat), v);
	}
	/** The routine at `flat` is replaced: `f` runs in its place (ax / dx are the result), then the caller gets control back with `argBytes` of arguments taken off. */
	void stub(uint32_t flat, int argBytes, std::function<void(Cpu8086 &)> f) {
		uint16_t seg, off;
		segOff(flat, seg, off);
		_stubs[Cpu8086::linear(seg, off)] = {argBytes, std::move(f)};
	}
	/** The same for code put outside the executable (a driver): `linear` = segment * 16 + offset. */
	void stubAt(uint32_t linear, int argBytes, std::function<void(Cpu8086 &)> f) {
		_stubs[linear] = {argBytes, std::move(f)};
	}
	/** Where the stack of a call is: a segment of its own by default; with stackSeg = DS_SEG the pointers to a routine's locals (lea ax,[bp+x]; mov bx,ax; mov ax,[bx]) work as they do in the game (SS = DS). */
	uint16_t stackSeg = 0, stackTop = 0xF000;
	/** `f` is run each time the routine at `flat` is entered (it does not replace it). */
	void watch(uint32_t flat, std::function<void(Cpu8086 &)> f) {
		uint16_t seg, off;
		segOff(flat, seg, off);
		_watch[Cpu8086::linear(seg, off)] = std::move(f);
	}
	/** Calls a far routine with its arguments in the order of its own frame (arg_0 first) and runs until it returns. */
	bool call(uint32_t flat, std::initializer_list<uint16_t> argsLastFirst, uint64_t maxSteps = 2000000) {
		cpu.ss = stackSeg ? stackSeg : STACK_SEG;
		cpu.ds = DS_SEG;
		cpu.es = DS_SEG;
		cpu.sp = stackTop;
		cpu.bp = 0;
		for (auto it = argsLastFirst.end(); it != argsLastFirst.begin();)
			cpu.push16(*--it);
		cpu.push16(RET_SEG);
		cpu.push16(0);
		segOff(flat, cpu.cs, cpu.ip);
		return cpu.run(Cpu8086::linear(RET_SEG, 0), maxSteps);
	}

private:
	bool readSegments(const char *idc) {
		FILE *f = std::fopen(idc, "rb");
		if (!f)
			return false;
		char line[512];
		uint32_t dataStart = 0;
		while (std::fgets(line, sizeof line, f)) {
			unsigned a, b, base;
			if (std::sscanf(line, " add_segm_ex(0X%x,0X%x,0X%x", &a, &b, &base) == 3)
				_segs.push_back({a, base});
			else if (!dataStart && std::strstr(line, "\"DATA\"") && std::sscanf(line, " SegClass (0X%x", &a) == 1)
				dataStart = a;
		}
		std::fclose(f);
		for (const auto &s : _segs)
			if (s.first == dataStart)
				DS_SEG = (uint16_t)s.second;
		return !_segs.empty() && dataStart;
	}
	std::vector<std::pair<uint32_t, uint32_t>> _segs;
	struct Stub {
		int argBytes;
		std::function<void(Cpu8086 &)> run;
	};
	std::map<uint32_t, Stub> _stubs;
	std::map<uint32_t, std::function<void(Cpu8086 &)>> _watch;
	std::vector<uint8_t> _pristine;
};

/** Savage Empire's GAME.EXE. */
class OriginalSe : public OriginalExe {
public:
	bool load() {
		return OriginalExe::load("se/game/SAVAGE/GAME.EXE", "se/se_game.idc");
	}
};

} // namespace Ultima6

#endif
