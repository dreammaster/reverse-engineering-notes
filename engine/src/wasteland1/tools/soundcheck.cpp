// soundcheck <wl_image.bin> <game dir> <state.bin>: plays every sound effect on the original driver (emulated) and on
// sound.cpp, comparing the driver's segment and the speaker after each timer interrupt.
#include "wasteland1/sound.h"
#include "wasteland1/tools/emu.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>

int main(int argc, char **argv) {
	if (argc < 4) return std::fprintf(stderr, "usage: soundcheck <wl_image.bin> <game dir> <state.bin>\n"), 2;
	std::ifstream in(argv[1], std::ios::binary);
	const std::vector<char> img((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	int failures = 0, played = 0;
	for (uint16_t effect = 0; effect < 9; ++effect) {   // the table has nine entries
		auto o = std::make_unique<emu::Machine>(std::string(argv[2]));

		std::memcpy(&o->cpu.mem[0x10000], img.data(), img.size());
		if (!o->loadState(argv[3])) return std::fprintf(stderr, "cannot load the state\n"), 2;
		const uint8_t *seg = &o->cpu.mem[0x39200];
		bool used = false;
		for (int i = 0; i < 4; ++i) used = used || seg[0x192 + effect * 8 + i * 2] || seg[0x193 + effect * 8 + i * 2];
		if (!used) continue;
		auto n = std::make_unique<wl::Machine>();
		std::memcpy(n->mem.data(), &o->cpu.mem[0], n->mem.size());
		uint16_t divisor = 0;
		uint8_t port61 = 0;
		bool high = false;
		o->cpu.onOut = [&](x86::Cpu &, uint16_t port, uint16_t v, bool) {
			if (port == 0x42) divisor = high ? uint16_t((divisor & 0xFF) | (v << 8)) : uint16_t(v & 0xFF), high = !high;
			if (port == 0x61) port61 = uint8_t(v);
		};
		auto call = [&](uint16_t off, bool far) {
			o->cpu.cs = 0x1000, o->cpu.ds = 0x3920, o->cpu.ss = 0x3900, o->cpu.sp = 0xFF00;
			if (far) o->cpu.push(0x1000);
			o->cpu.push(0x0000);
			o->cpu.ip = off;
			o->breaks.insert(0x10000);
			o->nextTick = ~0ull;
			return o->run(100000);
		};
		o->cpu.ax = effect;
		std::string why = call(0xCBD3, true);
		wl::queueSound(*n, effect);
		int tick = 0, sounding = 0;
		for (; tick < 3000 && why == "bp"; ++tick) {
			why = call(0xCC76, false);
			const wl::SpeakerState s = wl::soundTick(*n);
			sounding += s.gate == 3;
			if (s.divisor != divisor || s.gate != port61 || std::memcmp(&n->mem[0x39200], seg, 0x1000) != 0) break;
		}
		++played;
		if (why != "bp" || tick != 3000) {
			++failures;
			std::printf("effect %u: differs at interrupt %d (%s)\n", unsigned(effect), tick, why.c_str());
		} else
			std::printf("effect %u: same, tone on for %d of %d interrupts\n", unsigned(effect), sounding, tick);
	}
	std::printf("%d effects, %d different\n", played, failures);
	return failures || !played;
}
