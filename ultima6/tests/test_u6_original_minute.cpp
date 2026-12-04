// What a minute does to the conditions of a person of Ultima VI (advance_time, sub_13305, 135C3-1373E): the original code of the unpacked GAME.EXE on the 8086 interpreter and
// Game::actorStatusDecay start from the same person (status bits, object status bits, worktype, intelligence, strength) and the same random numbers, and must end with the same statuses,
// worktype, picture and hit points: invisibility, protection, the curse, the charm, paralysis, sleep, poison.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "engine/random.h"
#include "original_code.h"
#include "ultima6/session.h"

#include <algorithm>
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
	BorlandRandom rngO;
	const uint16_t LEVEL = 0x6000, WORK = 0x6100, MOVE = 0x6300, BASE = 0x6400, F18 = 0x6600;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x4669C, LEVEL);
	far(0x40D94, WORK);
	far(0x4259C, MOVE);
	far(0x46480, BASE);
	far(0x40C7F, F18);
	for (int entry : {0x42, 0x45, 0x48, 0x4B}) {
		o.cpu.write8(OriginalExe::RET_SEG, (uint16_t)entry, 0xCA);
		o.cpu.write16(OriginalExe::RET_SEG, (uint16_t)(entry + 1), 4);
	}
	o.setW(0x4C508, 0x4B);
	o.setW(0x4C50A, OriginalExe::RET_SEG);
	o.stub(0x2AED5, 0, [](Cpu8086 &) {});
	o.stub(0x132A6, 2, [](Cpu8086 &) {});
	o.stub(0x131CA, 0, [](Cpu8086 &) {});
	o.stub(0x18F86, 0, [](Cpu8086 &) {});
	o.stub(0x1297E, 2, [](Cpu8086 &) {});
	o.stub(0x36E85, 4, [](Cpu8086 &) {});
	o.stub(0x12F9B, 2, [](Cpu8086 &) {});
	o.stub(0x333BB, 2, [](Cpu8086 &) {});
	o.stub(0x39255, 0, [](Cpu8086 &) {});
	o.stub(0x174CF, 4, [](Cpu8086 &) {});
	o.stub(0x17494, 2, [](Cpu8086 &) {});
	o.stub(0x17C83, 0, [](Cpu8086 &) {});
	o.stub(0x19D00, 2, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x19D59, 0, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x197BA, 6, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x199FF, 0, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x1AC65, 2, [](Cpu8086 &) {});
	o.stub(0x1D15C, 2, [](Cpu8086 &c) { c.ax = 0; });
	o.stub(0x2C97F, 2, [](Cpu8086 &) {});
	o.stub(0x2CC0E, 6, [](Cpu8086 &) {});
	o.stub(0x1CB82, 0, [](Cpu8086 &) {});
	o.stub(0x12C6C, 0, [](Cpu8086 &) {});
	int calls = 0, minutes = 1;
	o.stub(0x3B8F9, 4, [&](Cpu8086 &c) {
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		if (calls++ == 0 && minutes == 1) { // the roll at the start of advance_time (a flag of the redraw) has no counterpart in the engine
			c.ax = 1;
			return;
		}
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	// the person: the first of the people of the data who is not in the party; the others are made harmless to the engine's loop
	int actor = -1;
	for (int a = 2; a < 0xE0 && actor < 0; ++a)
		if (w.actorObject(a) >= 0 && !(w.actors.status[a] & 0x80))
			actor = a;
	int ka = w.actorObject(actor);
	int failures = 0, runs = 0, changed = 0;
	for (int run = 0; run < 1500 * 5; ++run) { // a minute (the decay alone), then several minutes taken at once (all of advance_time of the engine)
		const int LENGTHS[5] = {1, 2, 3, 7, 20};
		int seed = run % 1500 + 1;
		minutes = LENGTHS[run / 1500];
		BorlandRandom pat((uint16_t)(seed * 7 + 3));
		int st = pat.next() & 0x0F;                  // 1 protected, 2 paralysed, 4 asleep, 8 poisoned
		int os = (pat.next() & 7) << 5 | ((pat.next() & 1) ? 4 : 0) | ((pat.next() & 1) ? 2 : 0); // 0x80 0x40 0x20, charm 4, invisible 2
		os &= 0xE6;
		int wt = (pat.next() & 3) == 0 ? 0x91 : 0x81;
		int intel = 1 + pat.next() % 30, str = 1 + pat.next() % 30;
		for (int a = 0; a < 256; ++a) {
			int k = w.actorObject(a);
			if (k >= 0 && a != actor) {
				w.actors.status[a] &= 0x90;
				w.objects[k].status &= 0x19;
			}
		}
		w.actors.status[actor] = (uint8_t)st;
		w.objects[ka].status = (uint8_t)os;
		w.actors.worktype[actor] = (uint8_t)wt;
		w.actors.hp[actor] = 200;
		w.actors.intelligence[actor] = (uint8_t)intel;
		w.actors.strength[actor] = (uint8_t)str;
		w.actors.movementFlags[actor] = (uint8_t)(pat.next() & 0x60);
		for (int a = 0; a < 256; ++a)
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * a), 0);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * actor), (uint16_t)(w.objects[ka].type | (w.objects[ka].frame << 10)));
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + actor), (uint8_t)st);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + actor), (uint8_t)os);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x66E4 + actor), 200);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x3433 + actor), (uint8_t)intel);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x8C4A + actor), (uint8_t)str);
		o.cpu.write8(WORK, (uint16_t)actor, (uint8_t)wt);
		o.cpu.write8(MOVE, (uint16_t)actor, w.actors.movementFlags[actor]);
		o.cpu.write8(LEVEL, (uint16_t)actor, w.actors.level[actor]);
		o.cpu.write16(BASE, (uint16_t)(2 * actor), w.actors.baseObjFrame[actor]);
		o.cpu.write8(F18, (uint16_t)actor, 0);
		o.setB(0x4049C, 10);
		o.setB(0x4049D, 12);
		o.setB(0x3DBB9, 12);
		o.setB(0x404BA, 0);
		o.setB(0x466A0, 0);
		o.setW(0x404F4, 0);
		calls = 0;
		rngO.seed((uint16_t)seed);
		g.seedRandom((uint16_t)seed);
		if (!o.call(0x13305, {(uint16_t)minutes})) {
			std::printf("the original stopped: %s at %04X:%04X%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, 10);
			return 1;
		}
		if (minutes == 1) {
			g.decayForTest();
		} else { // the party is left out (the original has none): the one person is what is compared
			int size = w.actors.partySize;
			w.actors.partySize = 0;
			g.gameClock.minute = 10;
			g.gameClock.hour = 12;
			g.advanceTimeForTest(minutes);
			w.actors.partySize = size;
		}
		int oSt = o.cpu.read8(o.DS_SEG, (uint16_t)(0x9FAB + actor)), oOs = o.cpu.read8(o.DS_SEG, (uint16_t)(0xA0AB + actor)), oHp = o.cpu.read8(o.DS_SEG, (uint16_t)(0x66E4 + actor)),
			oTy = o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * actor));
		int eTy = w.objects[ka].type | (w.objects[ka].frame << 10);
		bool same = w.actors.status[actor] == oSt && (w.objects[ka].status & 0xE6) == (oOs & 0xE6) && w.actors.hp[actor] == oHp && eTy == oTy;
		if (!same && failures < 10)
			std::printf("DIFF seed %d (from status %02X objstatus %02X worktype %02X int %d str %d): status %02X/%02X objstatus %02X/%02X hp %d/%d type %X/%X (engine/original)%c", seed, st, os, wt, intel, str,
						w.actors.status[actor], oSt, w.objects[ka].status & 0xE6, oOs & 0xE6, w.actors.hp[actor], oHp, eTy, oTy, 10);
		failures += !same;
		changed += oSt != st || oOs != os || oHp != 200;
		++runs;
	}
	std::printf("%d runs, %d differences (the original changed something in %d)%c", runs, failures, changed, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
