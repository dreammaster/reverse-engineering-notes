// Missiles in flight: fly_missile (37CBD) of the unpacked GAME.EXE and the sprite turning of U6MCGA.DRV (entry 0x33, sub_2779) on the 8086 interpreter against flight.cpp: every frame's sprites
// (place and direction) and sounds, for every shape that has a way of its own, in all directions, with a wall in the way, three bolts at once, a boomerang's return, the pieces of an
// explosion and a web.
// Needs build/u6_game_unpacked.exe (python tools/unexepack.py u6/game/GAME.EXE build/u6_game_unpacked.exe) and the game's data (skipped without them).

#include "files/data_file.h"
#include "files/lzw.h"
#include "original_code.h"
#include "ultima6/flight.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace Ultima6;
using ::Ultima6::Ultima6::Missile;
using ::Ultima6::Ultima6::MissileFrame;
using ::Ultima6::Ultima6::MissileSprite;

static std::string show(const std::vector<MissileFrame> &frames) {
	std::string s;
	for (const MissileFrame &f : frames) {
		char b[96];
		std::snprintf(b, sizeof b, "[%d:%d", f.sound, f.sound < 0 ? 0 : f.param);
		s += b;
		for (const MissileSprite &p : f.sprites) {
			std::snprintf(b, sizeof b, " %X@%d,%d/%d(%d,%d)", p.tile, p.x, p.y, p.angle & 0x7F, p.cx, p.cy);
			s += b;
		}
		s += "]";
	}
	return s;
}

int main() {
	OriginalExe o;
	Bytes packed, driver;
	if (!o.load("build/u6_game_unpacked.exe", "u6/u6_game.idc") || !readFile("u6/game/U6MCGA.DRV", packed) || !lzwDecompress(packed, 0, driver)) {
		std::printf("skip (no unpacked U6 GAME.EXE or driver)\n");
		return 0;
	}
	o.stackSeg = o.DS_SEG;
	o.stackTop = 0xC000;
	const uint16_t DRIVER = 0x7000, TILES = 0x7800, FLAGS = 0x7900, SLOTS = 0x7A00;
	Cpu8086 &cpu = o.cpu;
	auto arg = [](Cpu8086 &c, int i) { return (int)(int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4 + 2 * i)); }; // 0 is the last one pushed
	o.setW(0x4C50A, DRIVER); // the driver's far pointer: the game writes the entry into its offset
	o.setW(0x46496, 0);
	o.setW(0x46498, FLAGS);
	o.setB(0x3DA20, 0);

	// what the driver keeps: the picture prepared in each of its slots, the background saved in slots 0 to 7 and the sprites drawn since the last copy to the screen
	std::map<int, MissileSprite> prepared;
	std::vector<MissileSprite> onBuffer;
	std::vector<MissileFrame> seen;
	int sound = -1, param = 0;
	bool burst = false;
	o.stubAt(Cpu8086::linear(DRIVER, 0x33), 10, [&](Cpu8086 &c) { prepared[arg(c, 4)] = {arg(c, 3), arg(c, 2), arg(c, 1), arg(c, 0), 0, 0}; });
	o.stubAt(Cpu8086::linear(DRIVER, 0x36), 6, [&](Cpu8086 &c) {
		const int slot = arg(c, 2);
		if (!burst && slot < 8)
			return; // the background put back
		MissileSprite s = prepared[slot];
		s.x = arg(c, 1);
		s.y = arg(c, 0);
		onBuffer.push_back(s);
	});
	o.stubAt(Cpu8086::linear(DRIVER, 0x39), 6, [](Cpu8086 &) {});
	o.stubAt(Cpu8086::linear(DRIVER, 0x42), 6, [](Cpu8086 &) {});
	o.stubAt(Cpu8086::linear(DRIVER, 0x45), 12, [&](Cpu8086 &) { // copied to the screen: a frame
		MissileFrame f;
		f.sprites = onBuffer;
		f.sound = sound;
		f.param = param;
		seen.push_back(f);
		sound = -1;
		if (!burst)
			onBuffer.clear();
	});
	o.stub(0x1297E, 2, [](Cpu8086 &) {}); // redraw_screen
	o.stub(0x114D0, 0, [](Cpu8086 &) {}); // animate_palette
	o.stub(0x12C6C, 0, [](Cpu8086 &) {}); // idle_redraw
	o.stub(0x37BBB, 8, [](Cpu8086 &) {}); // what stands above is drawn again
	o.stub(0x36E85, 4, [&](Cpu8086 &c) {
		if (arg(c, 1)) {
			sound = arg(c, 1);
			param = arg(c, 0);
		}
	});
	int wallX = -1, wallY = -1;
	o.stub(0x18C09, 6, [&](Cpu8086 &c) { c.ax = (uint16_t)(arg(c, 2) == wallX && arg(c, 1) == wallY ? 7 : 5); });
	o.stub(0x19C1A, 6, [](Cpu8086 &c) { c.ax = 0xFFFF; }); // top_object_at: nothing
	o.stub(0x2B8E1, 6, [](Cpu8086 &c) { c.ax = 0xFFFF; }); // attackable_actor_at
	cpu.write8(FLAGS, 7, 0x20); // tile 7 stops missiles

	int failures = 0, cases = 0;
	const int VIEW = 500;
	const uint16_t GY = 0xE000, GX = 0xE010;
	auto run = [&](int flags, int shape, int fx, int fy, const std::vector<std::pair<int, int>> &goals) {
		prepared.clear();
		onBuffer.clear();
		seen.clear();
		sound = -1;
		burst = (flags & 2) != 0;
		o.setW(0x404A6, VIEW);
		o.setW(0x404A8, VIEW);
		// (a returning boomerang: the caller's ends the other way about; the routine swaps them itself)
		const bool back = (flags & 1) != 0;
		for (size_t i = 0; i < goals.size(); ++i) {
			cpu.write16(o.DS_SEG, (uint16_t)(GY + 2 * i), (uint16_t)goals[i].second);
			cpu.write16(o.DS_SEG, (uint16_t)(GX + 2 * i), (uint16_t)goals[i].first);
		}
		if (!o.call(0x37CBD, {(uint16_t)flags, (uint16_t)shape, 100, GY, GX, (uint16_t)goals.size(), (uint16_t)fy, (uint16_t)fx})) {
			std::printf("the original did not return\n");
			++failures;
			return;
		}
		const int sx = back ? goals[0].first : fx, sy = back ? goals[0].second : fy;
		std::vector<Missile> missiles;
		for (const auto &g : goals) {
			Missile m;
			m.toX = back ? fx : g.first;
			m.toY = back ? fy : g.second;
			// the squares of the way up to the wall
			const int dxp = (m.toX - sx) * 16, dyp = (m.toY - sy) * 16, major = std::max(std::abs(dxp), std::abs(dyp));
			int lx = sx, ly = sy;
			for (int step = 1; step <= major; ++step) {
				const int qx = (sx * 16 + 8 + (2 * dxp * step + (dxp < 0 ? -major : major)) / (2 * major)) >> 4;
				const int qy = (sy * 16 + 8 + (2 * dyp * step + (dyp < 0 ? -major : major)) / (2 * major)) >> 4;
				if (qx == lx && qy == ly)
					continue;
				lx = qx;
				ly = qy;
				if (qx == wallX && qy == wallY)
					break;
				m.squares.push_back({qx, qy});
			}
			missiles.push_back(m);
		}
		const std::vector<MissileFrame> ours = ::Ultima6::Ultima6::missileFlight(shape, flags, sx, sy, missiles, VIEW, VIEW);
		++cases;
		const std::string a = show(seen), b = show(ours);
		if (a != b) {
			if (++failures <= 6)
				std::printf("FAIL flags %d shape %X from %d,%d to %d,%d (x%d) wall %d,%d\n  original %s\n  port     %s\n", flags, shape, fx - VIEW, fy - VIEW, goals[0].first - VIEW, goals[0].second - VIEW,
							(int)goals.size(), wallX - VIEW, wallY - VIEW, a.substr(0, 1400).c_str(), b.substr(0, 1400).c_str());
		}
	};
	const int shapes[] = {0x1AB, 0x223, 0x224, 0x225, 0x230, 0x236, 0x237, 0x188, 0x189, 0x235, 0x18A, 0x18E, 0x18F, 0x17C, 0x17F};
	for (int shape : shapes)
		for (int dy = -5; dy <= 5; dy += 1)
			for (int dx = -5; dx <= 5; dx += 1) {
				if ((!dx && !dy) || (shape != 0x223 && (dx + 2 * dy) % 3))
					continue;
				run(0, shape, VIEW, VIEW, {{VIEW + dx, VIEW + dy}});
			}
	for (int w = 1; w <= 4; ++w) { // a wall in the way
		wallX = VIEW + w;
		wallY = VIEW + w / 2;
		run(0, 0x223, VIEW, VIEW, {{VIEW + 5, VIEW + 2}});
		run(0, 0x236, VIEW, VIEW, {{VIEW + 5, VIEW + 2}, {VIEW + 5, VIEW + 3}, {VIEW + 4, VIEW + 1}});
	}
	wallX = wallY = -1;
	run(0, 0x236, VIEW - 2, VIEW + 1, {{VIEW + 4, VIEW - 1}, {VIEW + 5, VIEW}, {VIEW + 3, VIEW - 2}});
	run(1, 0x230, VIEW, VIEW, {{VIEW + 4, VIEW - 3}});
	run(6, 0x17C, VIEW, VIEW, {{VIEW + 2, VIEW}, {VIEW - 2, VIEW + 1}, {VIEW, VIEW - 3}, {VIEW + 1, VIEW + 2}, {VIEW - 1, VIEW - 1}});
	run(6, 0x224, VIEW + 2, VIEW + 2, {{VIEW + 6, VIEW + 2}, {VIEW + 2, VIEW + 6}, {VIEW - 2, VIEW + 2}});
	run(0xC, 0x17D, VIEW, VIEW, {{VIEW + 1, VIEW}, {VIEW - 3, VIEW + 1}, {VIEW, VIEW - 2}, {VIEW + 3, VIEW + 3}});
	run(0, 0x223, VIEW, VIEW, {{VIEW + 7, VIEW}}); // out of the window

	// the sprite turned: the driver's own loop, with its decoding of the tile replaced by the segment of ours
	for (size_t i = 0; i < driver.size(); ++i)
		cpu.write8(DRIVER, (uint16_t)i, driver[i]);
	const uint8_t decode[] = {0xB8, (uint8_t)TILES, (uint8_t)(TILES >> 8), 0x8E, 0xC0, 0xC3}; // mov ax, TILES; mov es, ax; ret
	for (size_t i = 0; i < sizeof decode; ++i)
		cpu.write8(DRIVER, (uint16_t)(0x23C6 + i), decode[i]);
	cpu.write16(DRIVER, 0x26C0, SLOTS);
	uint8_t tile[256];
	for (int i = 0; i < 256; ++i) {
		tile[i] = (uint8_t)(i % 251);
		cpu.write8(TILES, (uint16_t)i, tile[i]);
	}
	int turned = 0;
	const int centres[][2] = {{127, 127}, {117, 127}, {134, 139}, {122, 127}, {113, 70}, {127, 61}};
	for (const auto &ct : centres)
		for (int angle = -64; angle < 192; ++angle) {
			cpu.ss = o.DS_SEG;
			cpu.ds = o.DS_SEG;
			cpu.sp = o.stackTop;
			const uint16_t pushed[] = {0, 0, (uint16_t)angle, (uint16_t)ct[0], (uint16_t)ct[1]}; // slot, shape, angle, the centre
			for (uint16_t v : pushed)
				cpu.push16(v);
			cpu.push16(OriginalExe::RET_SEG);
			cpu.push16(0);
			cpu.cs = DRIVER;
			cpu.ip = 0x2779;
			if (!cpu.run(Cpu8086::linear(OriginalExe::RET_SEG, 0), 100000)) {
				std::printf("FAIL the driver did not return\n");
				return 1;
			}
			uint8_t ours[256];
			::Ultima6::Ultima6::turnTile(tile, angle, ct[0], ct[1], ours);
			for (int i = 0; i < 256; ++i)
				if (ours[i] != cpu.read8(SLOTS, (uint16_t)i)) {
					std::printf("FAIL turned by %d about %d,%d: pixel %d is %d, the driver's %d\n", angle, ct[0], ct[1], i, ours[i], cpu.read8(SLOTS, (uint16_t)i));
					return 1;
				}
			++turned;
		}
	std::printf("%d flights, %d turned sprites, %d failures\n", cases, turned, failures);
	return failures ? 1 : 0;
}
