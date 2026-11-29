// Savage Empire's hourly schedules (schedules_new_hour = sub_2800B) of GAME.EXE on the 8086 interpreter against ActorManager::seHourChanged, over the real schedule data, every hour
// and eight days, from a mixed start (worktypes 0x9B, 7, 0x80, 0x91, 0x85 and 3, members of the party, the flag 0x80 of unknown12f1): the worktypes and schedule indexes that result (skipped without the game).

#include "original_code.h"
#include "ultima6/actors.h"
#include "ultima6/movement.h"
#include "ultima6/session.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::ActorManager;
using ::Ultima6::Ultima6::GameClock;
using ::Ultima6::Ultima6::Movement;
using ::Ultima6::Ultima6::World;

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
	Movement mv(w);
	ActorManager am(w, mv);
	const Schedule &sc = w.schedule;
	// the original's memory: the schedule's index (ds:4EF4) and entries (far, dword_44950), the worktypes (dword_44166), the flags (dword_42CF8), the schedule indexes (dword_4405A)
	const uint16_t WORK = 0x6000, FLAGS = 0x6100, SCHED = 0x6200, ENTRIES = 0x6300;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x44166, WORK);
	far(0x42CF8, FLAGS);
	far(0x4405A, SCHED);
	far(0x44950, ENTRIES);
	for (int i = 0; i <= 256; ++i)
		o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x4EF4 + 2 * i), sc.index[i]);
	for (size_t i = 0; i < sc.entries.size() && i < 0xF000; ++i)
		o.cpu.write8(ENTRIES, (uint16_t)i, sc.entries[i]);
	int failures = 0, runs = 0;
	static const uint8_t WT[6] = {0x9B, 7, 0x80, 0x91, 0x85, 3};
	for (int hour = 0; hour < 24; ++hour) {
		for (int day = 1; day <= 8; ++day) {
			GameClock clock = {0, hour, day, 3, 170};
			// the same start in both
			for (int a = 0; a < 256; ++a) {
				uint8_t wt = WT[a % 6], flag = (a % 11 == 0) ? 0x80 : 0, st = (a % 13 == 0) ? 0x80 : 0;
				w.actors.worktype[a] = wt;
				w.actors.unknown12f1[a] = flag;
				w.actors.status[a] = st;
				w.actors.scheduleIndex[a] = 0;
				o.cpu.write8(WORK, (uint16_t)a, wt);
				o.cpu.write8(FLAGS, (uint16_t)a, flag);
				o.cpu.write8(SCHED, (uint16_t)a, 0);
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x6CF0 + a), st);
				o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * a), w.actorObject(a) >= 0 ? 0x136 : 0);
			}
			o.setB(0x4224B, (uint8_t)hour);
			o.setB(0x4224C, (uint8_t)day);
			if (!o.call(0x2800B, {})) {
				std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
				return 1;
			}
			am.seHourChanged(clock);
			int bad = 0;
			for (int a = 0; a < 256; ++a) {
				bool same = w.actors.worktype[a] == o.cpu.read8(WORK, (uint16_t)a) && (a >= 0x98 || a < 2 || w.actors.scheduleIndex[a] == o.cpu.read8(SCHED, (uint16_t)a) || w.actors.worktype[a] != 0x81);
				if (!same && failures < 10)
					std::printf("DIFF hour %d day %d actor %d: worktype %02X (index %d) vs %02X (index %d)%c", hour, day, a, w.actors.worktype[a], w.actors.scheduleIndex[a], o.cpu.read8(WORK, (uint16_t)a),
								o.cpu.read8(SCHED, (uint16_t)a), 10);
				bad += !same;
			}
			failures += bad;
			++runs;
		}
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
