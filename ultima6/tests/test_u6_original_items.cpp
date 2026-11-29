// What a minute does to what a member of the party holds in the hands in Ultima VI (advance_time, sub_13305, 133E5-135AD): a lit torch burns down, the rings of invisibility (0x102) and of
// regeneration (0x101) and the storm cloak (0x51) now and then vanish, the ring of regeneration mends. The original code of the unpacked GAME.EXE on the 8086 interpreter and
// Game::partyHazards start from the same member and thing and the same random numbers; the hit points, the thing and the invisibility must agree.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "engine/random.h"
#include "original_code.h"
#include "ultima6/session.h"
#include "ultima6/stats_view.h"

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
	w.objects.reserve(w.objects.size() + 512);
	Game g(w);
	BorlandRandom rngO;
	const uint16_t LEVEL = 0x6000, WORK = 0x6100, MOVE = 0x6300, BASE = 0x6400;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x4669C, LEVEL);
	far(0x40D94, WORK);
	far(0x4259C, MOVE);
	far(0x46480, BASE);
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
	o.stub(0x2B04E, 2, [](Cpu8086 &) {});
	o.stub(0x39255, 0, [](Cpu8086 &) {});
	o.stub(0x174CF, 4, [](Cpu8086 &) {});
	o.stub(0x17494, 2, [](Cpu8086 &) {});
	o.stub(0x17C83, 0, [](Cpu8086 &) {});
	o.stub(0x1CB82, 0, [](Cpu8086 &) {});
	o.stub(0x12C6C, 0, [](Cpu8086 &) {});
	std::vector<int> chain;
	size_t at = 0;
	int consumed = -1;
	o.stub(0x19D00, 2, [&](Cpu8086 &c) {
		at = 0;
		c.ax = chain.empty() ? 0xFFFF : (uint16_t)chain[at++];
	});
	o.stub(0x19D59, 0, [&](Cpu8086 &c) { c.ax = at < chain.size() ? (uint16_t)chain[at++] : 0xFFFF; });
	o.stub(0x1AC65, 2, [&](Cpu8086 &c) { consumed = c.read16(c.ss, (uint16_t)(c.sp + 4)); });
	int calls = 0;
	o.stub(0x3B8F9, 4, [&](Cpu8086 &c) {
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		if (calls++ == 0) { // the roll at the start of advance_time has no counterpart in the engine
			c.ax = 1;
			return;
		}
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	ObjList &al = w.actors;
	const int actor = al.partyRoster[0], ka = w.actorObject(actor);
	// the member stands on a plain square of the surface (no terrain hazard of the engine)
	int px = 0, py = 0;
	for (int y = 100; y < 900 && !px; y += 3)
		for (int x = 100; x < 900 && !px; x += 3)
			if (w.map.tile(0, x, y) == 5) { // grass
				px = x;
				py = y;
			}
	for (int a = 0; a < al.partySize; ++a)
		if (al.partyRoster[a] != actor)
			w.moveObject(w.actorObject(al.partyRoster[a]), px + 30, py, 0);
	w.moveObject(ka, px, py, 0);
	for (int a = 0; a < 256; ++a) { // nobody else of the engine rolls
		int k = w.actorObject(a);
		if (k >= 0 && a != actor) {
			al.status[a] &= 0x90;
			w.objects[k].status &= 0x19;
		}
	}
	int failures = 0, runs = 0, acted = 0;
	struct Thing {
		int type, frame;
	};
	const Thing THINGS[] = {{0x5A, 1}, {0x5A, 0}, {0x102, 0}, {0x101, 0}, {0x51, 0}, {0x30, 0}};
	for (const Thing &th : THINGS) {
		for (int seed = 1; seed <= 400; ++seed) {
			BorlandRandom pat((uint16_t)(seed * 11 + th.type));
			int qty = 1 + pat.next() % 4, hp = 10 + pat.next() % 100, vis = th.type == 0x102 && (pat.next() & 1) ? 2 : 0, /* (invisibility wears off by itself too, in the part of the minute not tested here) */ level = 1 + pat.next() % 5;
			al.level[actor] = (uint8_t)level;
			al.hp[actor] = (uint8_t)hp;
			al.status[actor] = 0x80;
			w.objects[ka].status = (uint8_t)vis;
			al.movementFlags[actor] = 0;
			int item = w.addToInventory(actor, th.type, 0, 1);
			w.objects[item].frame = (uint8_t)th.frame;
			w.objects[item].quantity = (uint8_t)qty;
			w.objects[item].status = (uint8_t)((w.objects[item].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
			// the original: the member and the thing (object 0x120)
			for (int a = 0; a < 256; ++a)
				o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * a), 0);
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * actor), (uint16_t)(w.objects[ka].type | (w.objects[ka].frame << 10)));
			o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + actor), 0x80);
			o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + actor), (uint8_t)vis);
			o.cpu.write8(o.DS_SEG, (uint16_t)(0x66E4 + actor), (uint8_t)hp);
			o.cpu.write8(LEVEL, (uint16_t)actor, (uint8_t)level);
			o.cpu.write8(WORK, (uint16_t)actor, 1);
			o.cpu.write8(MOVE, (uint16_t)actor, 0);
			o.cpu.write16(BASE, (uint16_t)(2 * actor), al.baseObjFrame[actor]);
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * 0x120), (uint16_t)(th.type | (th.frame << 10)));
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * 0x120), (uint16_t)qty);
			o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + 0x120), (uint8_t)ObjRecord::READIED);
			chain.assign(1, 0x120);
			consumed = -1;
			o.setB(0x4049C, 10);
			o.setB(0x4049D, 12);
			o.setB(0x3DBB9, 12);
			o.setB(0x404BA, 0);
			o.setB(0x466A0, 1);
			o.cpu.write8(o.DS_SEG, 0x3533, (uint8_t)actor);
			o.setW(0x404F4, 0);
			calls = 0;
			rngO.seed((uint16_t)seed);
			g.seedRandom((uint16_t)seed);
			if (!o.call(0x13305, {1})) {
				std::printf("the original stopped: %s at %04X:%04X%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, 10);
				return 1;
			}
			g.partyHazardsForTest();
			int oHp = o.cpu.read8(o.DS_SEG, (uint16_t)(0x66E4 + actor)), oVis = o.cpu.read8(o.DS_SEG, (uint16_t)(0xA0AB + actor)) & 2, oQty = o.cpu.read8(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * 0x120));
			bool oGone = consumed == 0x120, eGone = w.objects[item].deleted;
			int eQty = eGone ? 0 : w.objects[item].quantity;
			bool same = al.hp[actor] == oHp && (w.objects[ka].status & 2) == oVis && oGone == eGone && (oGone || eQty == oQty);
			if (!same && failures < 12)
				std::printf("DIFF thing %X/%d seed %d (hp %d, qty %d, invisible %d): hp %d/%d invisible %d/%d gone %d/%d qty %d/%d (engine/original)%c", th.type, th.frame, seed, hp, qty, vis ? 1 : 0, al.hp[actor], oHp,
							(w.objects[ka].status & 2) ? 1 : 0, oVis ? 1 : 0, eGone, oGone, eQty, oQty, 10);
			failures += !same;
			acted += oGone || oHp != hp || oQty != qty || oVis != vis;
			++runs;
			if (!eGone)
				w.deleteObject(item);
		}
	}
	std::printf("%d runs, %d differences (the original did something in %d)%c", runs, failures, acted, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
