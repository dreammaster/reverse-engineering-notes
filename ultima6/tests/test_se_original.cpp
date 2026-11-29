// Runs routines of Savage Empire's own GAME.EXE on the 8086 interpreter, with the routines they call that are not the point replaced by stubs, to settle what the code does
// (here: whether a blow that the hit test says missed still strikes). Skipped without the game.

#include "engine/cpu8086.h"
#include "files/data_file.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <functional>

using namespace Ultima6;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static const uint16_t IMAGE_SEG = 0x1000, DS_SEG = 0x3FA6, STACK_SEG = 0x8000, RET_SEG = 0x9F00;

// the code segments of the IDB: (start, base paragraph)
static const struct {
	uint32_t start, base;
} SEGS[] = {{0x10000, 0x1000}, {0x1268B, 0x1268}, {0x13596, 0x1359}, {0x15D00, 0x15D0}, {0x18CB0, 0x18CB}, {0x19DAE, 0x19DA}, {0x1A5D1, 0x1A5D}, {0x1E13A, 0x1E13}, {0x1F79E, 0x1F79}, {0x1F8D4, 0x1F8D},
			{0x21FF4, 0x21FF}, {0x230F2, 0x230F}, {0x2810D, 0x2810}, {0x2DBD3, 0x2DBD}, {0x36670, 0x3667}};

static void segOff(uint32_t flat, uint16_t &seg, uint16_t &off) {
	uint32_t best = 0;
	for (auto &s : SEGS)
		if (s.start <= flat)
			best = s.base;
	seg = (uint16_t)best;
	off = (uint16_t)(flat - ((uint32_t)best << 4));
}

struct Stub {
	int argBytes;
	std::function<void(Cpu8086 &)> run;
};

int main() {
	Bytes exe;
	if (!readFile("se/game/SAVAGE/GAME.EXE", exe) || exe.size() < 0x40 || exe[0] != 'M') {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	auto w = [&](size_t o) { return (uint32_t)(exe[o] | (exe[o + 1] << 8)); };
	size_t header = w(8) * 16, relocs = w(6), table = w(0x18);
	size_t total = (w(4) - 1) * 512 + w(2);
	size_t size = total - header;
	Cpu8086 cpu;
	std::memcpy(cpu.memory() + Cpu8086::linear(IMAGE_SEG, 0), &exe[header], size);
	for (size_t i = 0; i < relocs; ++i) {
		size_t at = table + 4 * i;
		uint16_t off = (uint16_t)w(at), seg = (uint16_t)w(at + 2);
		uint16_t v = cpu.read16((uint16_t)(seg + IMAGE_SEG), off);
		cpu.write16((uint16_t)(seg + IMAGE_SEG), off, (uint16_t)(v + IMAGE_SEG));
	}
	auto dsw = [&](uint32_t flat) { return (uint16_t)(flat - ((uint32_t)DS_SEG << 4)); };
	auto setW = [&](uint16_t off, uint16_t v) { cpu.write16(DS_SEG, off, v); };

	// the objects: indexes 1 (the attacker), 2 (its target), 3 (the weapon in the attacker's hand)
	auto setType = [&](int idx, int type) { cpu.write16(DS_SEG, (uint16_t)(0x9CFA + 2 * idx), (uint16_t)type); };
	auto setPos = [&](int idx, int x, int y) {
		uint16_t off = (uint16_t)(0x78E4 + 3 * idx);
		cpu.write16(DS_SEG, off, (uint16_t)(x & 0x3FF));
		cpu.write16(DS_SEG, (uint16_t)(off + 1), (uint16_t)(((x & 0x3FF) >> 8) | ((y & 0x3FF) << 2) | 0)); // (y at bits 2-11 of the word at +1)
		cpu.write8(DS_SEG, (uint16_t)(off + 2), 0);
	};
	(void)setPos;
	setType(1, 0x136);
	setType(2, 0x13C);
	setType(3, 0x22); // a swung weapon (not the spear of Shamap 1, the blowgun 0x20 or the torch 0xD1)
	for (int i = 0; i < 4; ++i) {
		cpu.write16(DS_SEG, (uint16_t)(0x78E4 + 3 * i), 100);
		cpu.write16(DS_SEG, (uint16_t)(0x78E5 + 3 * i), (uint16_t)(100 << 2));
		cpu.write8(DS_SEG, (uint16_t)(0x78E6 + 3 * i), 1);
	}
	cpu.write16(DS_SEG, dsw(0x4B0A2), 2); // target_object

	int strikes = 0, hitRoll = 0, rolls = 0;
	std::map<uint32_t, Stub> stubs;
	auto stub = [&](uint32_t flat, int args, std::function<void(Cpu8086 &)> f) {
		uint16_t seg, off;
		segOff(flat, seg, off);
		stubs[Cpu8086::linear(seg, off)] = {args, f};
	};
	stub(0x2BE13, 6, [&](Cpu8086 &c) { c.ax = 1; });                               // distance_to_actor
	stub(0x28FC7, 2, [&](Cpu8086 &c) { c.ax = 1; });                               // weapon_range
	stub(0x2B429, 2, [&](Cpu8086 &c) { c.ax = c.read16(c.ss, (uint16_t)(c.sp + 4)); }); // owner_of_object: the thing itself
	stub(0x2AF13, 6, [&](Cpu8086 &c) { ++rolls; c.ax = (uint16_t)hitRoll; });               // hit_roll
	stub(0x2A03D, 2, [&](Cpu8086 &c) { c.ax = 5; });                               // weapon_attack_value
	stub(0x37658, 2, [&](Cpu8086 &c) { (void)c; });                                // play_sound_effect
	stub(0x2B234, 6, [&](Cpu8086 &c) { ++strikes; c.ax = 0; });                    // strike
	stub(0x2A181, 2, [&](Cpu8086 &c) { (void)c; });                                // hit_flash
	stub(0x28764, 2, [&](Cpu8086 &c) { (void)c; });                                // become_corpse
	stub(0x2810D, 2, [&](Cpu8086 &c) { c.ax = 0; });                               // is_invulnerable
	stub(0x1E046, 2, [&](Cpu8086 &c) { c.ax = 0; });                               // object_name
	stub(0x18AB9, 0, [&](Cpu8086 &c) { (void)c; });                                // print_string (the caller cleans)
	stub(0x3B58F, 4, [&](Cpu8086 &c) { c.ax = 0; });                               // random_range
	stub(0x2A99B, 4, [&](Cpu8086 &c) { c.ax = 0; });                               // hurt_target
	stub(0x37A40, 16, [&](Cpu8086 &c) { c.ax = 1; });                              // fly_missile
	cpu.onStep = [&](const Cpu8086 &cc) {
		Cpu8086 &c = const_cast<Cpu8086 &>(cc);
		auto it = stubs.find(Cpu8086::linear(c.cs, c.ip));
		if (it == stubs.end())
			return;
		it->second.run(c);
		c.ip = c.pop16();
		c.cs = c.pop16();
		c.sp = (uint16_t)(c.sp + it->second.argBytes);
	};

	auto attack = [&](int hr) {
		strikes = 0;
		hitRoll = hr;
		cpu.ss = STACK_SEG;
		cpu.ds = DS_SEG;
		cpu.es = DS_SEG;
		cpu.sp = 0xF000;
		cpu.bp = 0;
		cpu.push16(1);  // arg_6: the attacker
		cpu.push16(100); // arg_4: y
		cpu.push16(100); // arg_2: x
		cpu.push16(3);  // arg_0: the weapon
		cpu.push16(RET_SEG);
		cpu.push16(0);
		uint16_t seg, off;
		segOff(0x2B47D, seg, off);
		cpu.cs = seg;
		cpu.ip = off;
		bool ok = cpu.run(Cpu8086::linear(RET_SEG, 0), 200000);
		if (!ok)
			std::printf("run stopped: %s at %04X:%04X%c", cpu.error() ? cpu.error() : "?", cpu.cs, cpu.ip, 10);
		return ok;
	};
	CHECK(attack(1));
	std::printf("hit_roll 1: strikes %d%c", strikes, 10);
	CHECK(attack(0));
	std::printf("hit_roll 0: strikes %d (hit_roll asked %d times in all)%c", strikes, rolls, 10);
	CHECK(rolls >= 2);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
