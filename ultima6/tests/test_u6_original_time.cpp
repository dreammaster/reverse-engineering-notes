// Ultima VI's advance_time (sub_13305) of the unpacked GAME.EXE on the 8086 interpreter against Game::advanceTime: the clock with its rollovers of day, month and year, and the magic points the
// party gets back each hour (the level of each member, up to the most, for the Avatar and the human bodies), over many starts and lengths. Nobody but the party is on the map of the original.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "original_code.h"
#include "ultima6/session.h"
#include "ultima6/stats_view.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

int main() {
	OriginalExe o;
	if (!o.load("build/u6_game_unpacked.exe", "u6/u6_game.idc")) {
		std::printf("skip (no unpacked U6 GAME.EXE)%c", 10);
		return 0;
	}
	static World w;
	w.game = GameId::Ultima6;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)%c", 10);
		return 0;
	}
	Game g(w);
	const uint16_t LEVEL = 0x6000;
	o.setW(0x4669C, 0);
	o.setW(0x4669E, LEVEL);
	for (int entry : {0x42, 0x45, 0x48, 0x4B}) { // the video driver's entries: retf 4
		o.cpu.write8(OriginalExe::RET_SEG, (uint16_t)entry, 0xCA);
		o.cpu.write16(OriginalExe::RET_SEG, (uint16_t)(entry + 1), 4);
	}
	o.setW(0x4C508, 0x4B);
	o.setW(0x4C50A, OriginalExe::RET_SEG);
	o.stub(0x2AED5, 0, [](Cpu8086 &) {});  // update_actor_schedules
	o.stub(0x132A6, 2, [](Cpu8086 &) {});  // wind_changes
	o.stub(0x131CA, 0, [](Cpu8086 &) {});  // place_moongates
	o.stub(0x18F86, 0, [](Cpu8086 &) {});  // compute_visibility
	o.stub(0x1297E, 2, [](Cpu8086 &) {});  // redraw_screen
	o.stub(0x36E85, 4, [](Cpu8086 &) {});
	o.stub(0x12F9B, 2, [](Cpu8086 &) {});
	o.stub(0x333BB, 2, [](Cpu8086 &) {});
	o.stub(0x2B04E, 2, [](Cpu8086 &) {});
	o.stub(0x39255, 0, [](Cpu8086 &) {});
	o.stub(0x174CF, 4, [](Cpu8086 &) {});
	o.stub(0x17494, 2, [](Cpu8086 &) {});
	o.stub(0x17C83, 0, [](Cpu8086 &) {});
	o.stub(0x19D00, 2, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x19D59, 0, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x1AC65, 2, [](Cpu8086 &) {});
	o.stub(0x3B8F9, 4, [](Cpu8086 &c) { c.ax = 1; });
	ObjList &al = w.actors;
	int failures = 0, runs = 0;
	for (int hour : {0, 5, 12, 19, 23}) {
		for (int minute : {0, 30, 59}) {
			for (int minutes : {0, 1, 59, 61, 125}) {
				for (int day : {5, 28}) {
					int month = day == 28 ? 12 : 3, year = 161;
					// the original: the party is the one of the engine
					o.setB(0x4049C, (uint8_t)minute);
					o.setB(0x4049D, (uint8_t)hour);
					o.setB(0x4049E, (uint8_t)day);
					o.setB(0x4049F, (uint8_t)month);
					o.setW(0x404A0, (uint16_t)year);
					o.setB(0x3DBB9, (uint8_t)hour);
					o.setB(0x404BA, 0);
					o.setB(0x4049B, 5);
					o.setB(0x466A0, (uint8_t)al.partySize);
					for (int a = 0; a < 256; ++a)
						o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * a), 0);
					for (int m = 0; m < al.partySize; ++m) {
						int actor = al.partyRoster[m];
						o.cpu.write8(o.DS_SEG, (uint16_t)(0x3533 + m), (uint8_t)actor);
						o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * actor), (uint16_t)al.objFrame[actor]);
						o.cpu.write8(LEVEL, (uint16_t)actor, al.level[actor]);
						o.cpu.write8(o.DS_SEG, (uint16_t)(0x3433 + actor), al.intelligence[actor]);
						al.unknown13f1[actor] = 0;
						o.cpu.write8(o.DS_SEG, (uint16_t)(0x9AF5 + actor), 0);
					}
					if (!o.call(0x13305, {(uint16_t)minutes})) {
						std::printf("the original stopped: %s at %04X:%04X%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, 10);
						return 1;
					}
					// the engine
					g.gameClock.minute = minute;
					g.gameClock.hour = hour;
					g.gameClock.day = day;
					g.gameClock.month = month;
					g.gameClock.year = year;
					g.advanceTime(minutes);
					bool same = g.gameClock.minute == o.b(0x4049C) && g.gameClock.hour == o.b(0x4049D) && g.gameClock.day == o.b(0x4049E) && g.gameClock.month == o.b(0x4049F) && g.gameClock.year == o.w(0x404A0);
					for (int m = 0; m < al.partySize; ++m) {
						int actor = al.partyRoster[m];
						same &= al.unknown13f1[actor] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x9AF5 + actor));
					}
					if (!same && failures < 10) {
						std::printf("DIFF h%d m%d +%d d%d: clock %d:%d d%d m%d y%d vs %d:%d d%d m%d y%d; magic", hour, minute, minutes, day, g.gameClock.hour, g.gameClock.minute, g.gameClock.day, g.gameClock.month,
									g.gameClock.year, o.b(0x4049D), o.b(0x4049C), o.b(0x4049E), o.b(0x4049F), o.w(0x404A0));
						for (int m = 0; m < al.partySize; ++m)
							std::printf(" %d/%d", al.unknown13f1[al.partyRoster[m]], o.cpu.read8(o.DS_SEG, (uint16_t)(0x9AF5 + al.partyRoster[m])));
						std::printf("%c", 10);
					}
					failures += !same;
					++runs;
				}
			}
		}
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
