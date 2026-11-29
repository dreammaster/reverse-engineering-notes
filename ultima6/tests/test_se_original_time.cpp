// Savage Empire's advance_time (sub_14746) of GAME.EXE run on the 8086 interpreter against Game::advanceTime: the clock (with the rollovers of day, month and year), the light level (byte_42253),
// the rest cooldown and the liquor counter that fall by the hour, the flags a new hour sets. Nobody is on the map, so the per-actor work does not enter (skipped without the game).

#include "original_code.h"
#include "ultima6/session.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

static int failures = 0;

int main() {
	OriginalSe o;
	if (!o.load()) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	static World w;
	w.game = GameId::SavageEmpire;
	if (!w.load("se/game/SAVAGE")) {
		std::printf("skip (no game data)%c", 10);
		return 0;
	}
	Game g(w);
	// nobody on the map of the original: the objects of the engine are far away from anything that matters; the actors of the engine are moved out of the way (they do no harm: the checks are the clock and the light)
	o.stub(0x31838, 2, [](Cpu8086 &) {});  // device_timer
	o.stub(0x145A4, 2, [](Cpu8086 &) {});  // hazards_actors_in_view
	o.stub(0x38E06, 0, [](Cpu8086 &) {});  // draw_sky
	o.stub(0x1A0C7, 0, [](Cpu8086 &) {});  // refresh_view
	o.stub(0x2800B, 0, [](Cpu8086 &) {});  // schedules_new_hour
	o.stub(0x3B58F, 4, [](Cpu8086 &c) { c.ax = 1; });
	for (int entry : {0x42, 0x45, 0x48, 0x4B}) { // the driver's entries (the game sets the offset of dword_4E770 before each call): routines that take their arguments off: retf 4
		o.cpu.write8(OriginalSe::RET_SEG, (uint16_t)entry, 0xCA);
		o.cpu.write16(OriginalSe::RET_SEG, (uint16_t)(entry + 1), 4);
	}
	o.setW(0x4E770, 0x4B);
	o.setW(0x4E772, OriginalSe::RET_SEG);

	int runs = 0;
	for (int hour : {0, 5, 6, 7, 12, 17, 18, 23}) {
		for (int minute : {0, 29, 30, 40, 59}) {
			for (int z : {0, 1, 2}) {
				for (int flag4 : {0, 4}) {
					for (int totem : {0, 200}) {
						for (int minutes : {0, 1, 61, 200}) {
							int day = hour == 23 ? 28 : 5, month = hour == 23 ? 12 : 3, year = 170;
							// the original
							o.setB(0x4224A, (uint8_t)minute);
							o.setB(0x4224B, (uint8_t)hour);
							o.setB(0x4224C, (uint8_t)day);
							o.setB(0x4224D, (uint8_t)month);
							o.setW(0x4224E, (uint16_t)year);
							o.setW(0x42258, (uint16_t)z);
							o.setB(0x4695D, (uint8_t)flag4);
							o.setB(0x4225A, (uint8_t)totem);
							o.setB(0x3FC97, (uint8_t)hour);
							o.setB(0x42249, 5);
							o.setB(0x4226E, 3);
							o.setB(0x4226C, 7);
							o.setB(0x4226D, 7);
							o.setB(0x4226F, 7);
							o.setW(0x422A2, 0);
							if (!o.call(0x14746, {(uint16_t)minutes})) {
								std::printf("the original stopped: %s at %04X:%04X (h%d m%d z%d +%d)%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, hour, minute, z, minutes, 10);
								return 1;
							}
							// the engine
							for (int a = 0; a < ObjList::ACTORS; ++a)
								if (a != 1 && w.actorObject(a) >= 0)
									w.moveObject(w.actorObject(a), 700, 700, 0);
							g.z = z;
							w.actors.talkFlags[1] = (uint8_t)flag4;
							w.actors.globals[0x12] = (uint8_t)totem;
							g.gameClock.minute = minute;
							g.gameClock.hour = hour;
							g.gameClock.day = day;
							g.gameClock.month = month;
							g.gameClock.year = year;
							g.advanceTime(0); // (latches the hour)
							w.actors.globals[0x26] = 3;
							w.actors.globals[0x24] = w.actors.globals[0x25] = 7;
							w.actors.globals[0x27] = 7;
							g.advanceTime(minutes);
							bool same = g.gameClock.minute == o.b(0x4224A) && g.gameClock.hour == o.b(0x4224B) && g.gameClock.day == o.b(0x4224C) && g.gameClock.month == o.b(0x4224D) &&
										g.gameClock.year == o.w(0x4224E) && g.seLight() == o.b(0x42253) && w.actors.globals[0x26] == o.b(0x4226E) && w.actors.globals[0x24] == o.b(0x4226C) &&
										w.actors.globals[0x25] == o.b(0x4226D) && w.actors.globals[0x27] == o.b(0x4226F);
							if (!same && failures < 12) {
								std::printf("DIFF h%d m%d z%d f%d t%d +%d: clock %d:%d d%d m%d y%d vs %d:%d d%d m%d y%d; light %d vs %d; liquor %d vs %d; flags %d %d %d vs %d %d %d%c", hour, minute, z, flag4, totem, minutes,
											g.gameClock.hour, g.gameClock.minute, g.gameClock.day, g.gameClock.month, g.gameClock.year, o.b(0x4224B), o.b(0x4224A), o.b(0x4224C), o.b(0x4224D), o.w(0x4224E),
											g.seLight(), o.b(0x42253), w.actors.globals[0x26], o.b(0x4226E), w.actors.globals[0x24], w.actors.globals[0x25], w.actors.globals[0x27], o.b(0x4226C), o.b(0x4226D),
											o.b(0x4226F), 10);
							}
							failures += !same;
							++runs;
						}
					}
				}
			}
		}
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
