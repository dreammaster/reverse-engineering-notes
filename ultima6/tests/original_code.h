// Savage Empire's GAME.EXE on the 8086 interpreter, for tests that run a routine of the original and compare it with the engine (see tests/test_se_original.cpp).
// The image is at paragraph 0x1000, so an address of the IDB (the "flat" address) is the linear address here; DS is 0x3FA6, a variable's offset is its flat address less 0x3FA60.

#ifndef ULTIMA6_TESTS_ORIGINAL_CODE_H
#define ULTIMA6_TESTS_ORIGINAL_CODE_H

#include "engine/cpu8086.h"
#include "files/data_file.h"

#include <cstring>
#include <functional>
#include <map>

namespace Ultima6 {

class OriginalSe {
public:
	static constexpr uint16_t IMAGE_SEG = 0x1000, DS_SEG = 0x3FA6, STACK_SEG = 0x8000, RET_SEG = 0x9F00;

	Cpu8086 cpu;

	bool load(const char *path = "se/game/SAVAGE/GAME.EXE") {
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
	static void segOff(uint32_t flat, uint16_t &seg, uint16_t &off) {
		static const uint32_t STARTS[][2] = {{0x10000, 0x1000}, {0x1268B, 0x1268}, {0x13596, 0x1359}, {0x15D00, 0x15D0}, {0x18CB0, 0x18CB}, {0x19DAE, 0x19DA}, {0x1A5D1, 0x1A5D}, {0x1E13A, 0x1E13},
											 {0x1F79E, 0x1F79}, {0x1F8D4, 0x1F8D}, {0x21FF4, 0x21FF}, {0x230F2, 0x230F}, {0x2810D, 0x2810}, {0x2DBD3, 0x2DBD}, {0x36670, 0x3667}};
		uint32_t best = 0;
		for (const auto &s : STARTS)
			if (s[0] <= flat)
				best = s[1];
		seg = (uint16_t)best;
		off = (uint16_t)(flat - (best << 4));
	}
	static uint16_t dsOff(uint32_t flat) {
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
	/** Calls a far routine with its arguments in the order of its own frame (arg_0 first) and runs until it returns. */
	bool call(uint32_t flat, std::initializer_list<uint16_t> argsLastFirst, uint64_t maxSteps = 2000000) {
		cpu.ss = STACK_SEG;
		cpu.ds = DS_SEG;
		cpu.es = DS_SEG;
		cpu.sp = 0xF000;
		cpu.bp = 0;
		for (auto it = argsLastFirst.end(); it != argsLastFirst.begin();)
			cpu.push16(*--it);
		cpu.push16(RET_SEG);
		cpu.push16(0);
		segOff(flat, cpu.cs, cpu.ip);
		return cpu.run(Cpu8086::linear(RET_SEG, 0), maxSteps);
	}

private:
	struct Stub {
		int argBytes;
		std::function<void(Cpu8086 &)> run;
	};
	std::map<uint32_t, Stub> _stubs;
	std::vector<uint8_t> _pristine;
};

} // namespace Ultima6

#endif
