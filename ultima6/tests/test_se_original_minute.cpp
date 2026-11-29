// What a minute does to the people of the map in Savage Empire (advance_time, sub_14746): the original's code on the 8086 interpreter and Game::seAdvanceTime start from the same people (status
// bits, object status bits, worktypes, hit points) and the same random numbers (the stub of random_range uses the engine's formula and a generator of the same seed), and must end with the same
// statuses, worktypes and hit points: protection, the wild state, the curse, the charm, paralysis, sleep, poison, the helper Motazz (skipped without the game).

#include "engine/random.h"
#include "original_code.h"
#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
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
	Game g(w);
	BorlandRandom rngO;
	bool trace = false;
	// the far arrays of the original: worktypes, base pictures (words), movement flags, the combat worktypes
	const uint16_t WORK = 0x6000, BASE = 0x6100, MOVE = 0x6300, COMBAT = 0x6400;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x44166, WORK);
	far(0x4AF9E, BASE);
	far(0x44062, MOVE);
	far(0x44E44, COMBAT);
	o.stub(0x31838, 2, [](Cpu8086 &) {});  // device_timer
	o.stub(0x145A4, 2, [](Cpu8086 &) {});  // hazards_actors_in_view
	o.stub(0x38E06, 0, [](Cpu8086 &) {});  // draw_sky
	o.stub(0x1A0C7, 0, [](Cpu8086 &) {});  // refresh_view
	o.stub(0x2800B, 0, [](Cpu8086 &) {});  // schedules_new_hour
	o.stub(0x1A5D1, 6, [](Cpu8086 &c) { c.ax = 1; }); // square_loaded: everybody is in the loaded world
	o.stub(0x1AB94, 6, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x1A96A, 0, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x1C246, 8, [](Cpu8086 &) {});
	o.stub(0x1AD09, 2, [](Cpu8086 &c) { c.ax = 0xFFFF; }); // container_first: nothing held
	o.stub(0x1AD62, 0, [](Cpu8086 &c) { c.ax = 0xFFFF; }); // container_next
	o.stub(0x3B58F, 4, [&](Cpu8086 &c) { // random_range(lo, hi): arg_0 is the last pushed
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
		if (trace)
			std::printf("  roll %d..%d = %d%c", lo, hi, c.ax, 10);
	});
	std::vector<int> pick;
	for (int a = 2; a < 0xE0 && pick.size() < 8; ++a)
		if (w.actorObject(a) >= 0 && a != 0x19)
			pick.push_back(a);
	int px = g.x, py = g.y;
	int failures = 0, runs = 0;
	int initial[256] = {0};
	for (int seed = 1; seed <= 600; ++seed) {
		trace = false;
		BorlandRandom pat((uint16_t)(seed * 7 + 3)); // the start of the people: the same in both
		for (int a : pick) {
			int k = w.actorObject(a);
			int st = pat.next() & 0x0F;          // 1 protected, 2 paralysed, 4 asleep, 8 poisoned
			int os = (pat.next() & 7) << 5;       // 0x80 wild, 0x40 cursed, 0x20
			os |= (pat.next() & 1) ? 4 : 0;       // charmed
			int wt = (pat.next() & 3) == 0 ? 0x91 : 0x81;
			w.moveObject(k, px + 1 + (a % 5), py + 1 + (a % 3), g.z);
			initial[a] = st;
			w.actors.status[a] = (uint8_t)st;
			w.objects[k].status = (uint8_t)os;
			w.actors.worktype[a] = (uint8_t)wt;
			w.actors.hp[a] = 100;
			w.actors.unknown13f1[a] = 8;
			w.actors.movementFlags[a] = (uint8_t)(pat.next() & 0x60);
			w.actors.strength[a] = (uint8_t)(1 + pat.next() % 30);
			int type = w.objects[k].type;
			o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * a), (uint16_t)(type | (w.objects[k].frame << 10)));
			o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x6CF0 + a), (uint8_t)st);
			o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x329C + a), (uint8_t)os);
			o.cpu.write8(WORK, (uint16_t)a, (uint8_t)wt);
			o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x6DF4 + a), 100);
			o.cpu.write8(COMBAT, (uint16_t)a, 8);
			o.cpu.write8(MOVE, (uint16_t)a, w.actors.movementFlags[a]);
			o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x53E8 + a), w.actors.strength[a]);
			o.cpu.write16(BASE, (uint16_t)(2 * a), w.actors.baseObjFrame[a]);
		}
		for (int a = 0; a < 256; ++a) { // (the engine's others have no condition that rolls: they do not use the random numbers)
			int k = w.actorObject(a);
			if (k >= 0 && std::find(pick.begin(), pick.end(), a) == pick.end()) {
				w.actors.status[a] &= 0x90;
				w.objects[k].status &= 0x3B;
			}
		}
		// everybody else of the original is not there (type 0), the party is out of the loop (status 0x80 would start the torches)
		for (int a = 0; a < 256; ++a)
			if (std::find(pick.begin(), pick.end(), a) == pick.end())
				o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * a), 0);
		o.setB(0x422C0, 0);
		o.setW(0x422A2, 0);
		o.setB(0x4224A, 10);
		o.setB(0x4224B, 12);
		o.setB(0x3FC97, 12);
		o.setW(0x4E53E, 0);
		rngO.seed((uint16_t)seed);
		g.seedRandom((uint16_t)seed);
		g.gameClock.minute = 10;
		g.gameClock.hour = 12;
		w.actors.globals[0x78] = 0;
		if (!o.call(0x14746, {1})) {
			std::printf("the original stopped: %s at %04X:%04X%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, 10);
			return 1;
		}
		// the engine's people that are not in `pick` do not matter: they are not looked at
		g.seAdvanceForTest(1);
		for (int a : pick) {
			int k = w.actorObject(a);
			if (k < 0)
				continue;
			int oSt = o.cpu.read8(OriginalSe::DS_SEG, (uint16_t)(0x6CF0 + a)), oOs = o.cpu.read8(OriginalSe::DS_SEG, (uint16_t)(0x329C + a)), oWt = o.cpu.read8(WORK, (uint16_t)a),
				oHp = o.cpu.read8(OriginalSe::DS_SEG, (uint16_t)(0x6DF4 + a)), oTy = o.cpu.read16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * a));
			int eTy = w.objects[k].type | (w.objects[k].frame << 10);
			bool same = w.actors.status[a] == oSt && (w.objects[k].status & 0xE4) == (oOs & 0xE4) && w.actors.worktype[a] == oWt && w.actors.hp[a] == oHp && eTy == oTy;
			if (!same && failures < 10)
				std::printf("DIFF seed %d actor %d (from %02X): status %02X/%02X objstatus %02X/%02X worktype %02X/%02X hp %d/%d type %X/%X (engine/original)%c", seed, a, initial[a], w.actors.status[a], oSt, w.objects[k].status & 0xE4,
							oOs & 0xE4, w.actors.worktype[a], oWt, w.actors.hp[a], oHp, eTy, oTy, 10);
			failures += !same;
		}
		++runs;
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
