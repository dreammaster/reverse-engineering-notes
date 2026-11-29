// The making of a creature of Ultima VI (sub_363E9: the numbers of its kind varied by sub_35FD8, its side, level, magic points, the pieces of the big ones, and what it is given by sub_3600E) in the
// original code of the unpacked GAME.EXE on the 8086 interpreter and Creatures::makeU6Creature, from the same random numbers: every kind of the creature table, many seeds. The things given
// (sub_1A968) and the pieces made on the map (sub_1A867) are recorded in the order they were made; the numbers of the creature and the rolls must agree.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "engine/random.h"
#include "original_code.h"
#include "ultima6/session.h"

#include <cstdio>
#include <vector>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

namespace {
struct Made {
	bool onMap;
	int owner; // the creature (-1) or the index of the thing (in the order made) that holds it; for a piece on the map, its x
	int y;
	int quantity, status, type;
	bool operator==(const Made &o) const {
		return onMap == o.onMap && owner == o.owner && y == o.y && quantity == o.quantity && status == o.status && type == o.type;
	}
};
} // namespace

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
	w.objects.reserve(w.objects.size() + 100000);
	Game g(w);
	BorlandRandom rngO;
	const uint16_t LEVEL = 0x6000, WORK = 0x6100, F12 = 0x6200, BASE = 0x6400;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x4669C, LEVEL);
	far(0x40D94, WORK);
	far(0x46480, BASE);
	far(0x47685, F12); // objlist_12f1_ptr
	const int ACT = 0xE5;
	int nextId = 0x140;
	std::vector<Made> made;
	o.stub(0x1AA00, 8, [&](Cpu8086 &c) { // sub_1AA00: the actor is made
		int type = c.read16(c.ss, (uint16_t)(c.sp + 10));
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + ACT), 0x21);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + ACT), 0);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * ACT), (uint16_t)type);
		c.ax = ACT;
	});
	o.stub(0x1A968, 8, [&](Cpu8086 &c) { // sub_1A968: a thing given to a holder
		int owner = c.read16(c.ss, (uint16_t)(c.sp + 4)), qty = c.read16(c.ss, (uint16_t)(c.sp + 6)), status = c.read8(c.ss, (uint16_t)(c.sp + 8)), type = c.read16(c.ss, (uint16_t)(c.sp + 10));
		int id = nextId++;
		int st = status | (type == 0x18C ? 0 : 0x20);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), (uint8_t)st);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)type);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id), (uint16_t)qty);
		made.push_back(Made{false, owner == ACT ? -1 : owner, 0, qty, st, type}); // (the owner of a thing in a chest is fixed up below)
		c.ax = (uint16_t)id;
	});
	o.stub(0x1A867, 12, [&](Cpu8086 &c) { // sub_1A867: a thing made on a square
		int z = c.read16(c.ss, (uint16_t)(c.sp + 4)), y = c.read16(c.ss, (uint16_t)(c.sp + 6)), x = c.read16(c.ss, (uint16_t)(c.sp + 8)), qty = c.read16(c.ss, (uint16_t)(c.sp + 10)),
			status = c.read8(c.ss, (uint16_t)(c.sp + 12)), type = c.read16(c.ss, (uint16_t)(c.sp + 14));
		int mask = z == 0 ? 0x3FF : 0xFF;
		int id = nextId++;
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), (uint8_t)(status | 0x20));
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)type);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id), (uint16_t)qty);
		made.push_back(Made{true, x & mask, y & mask, qty, status | 0x20, type});
		c.ax = (uint16_t)id;
	});
	for (int entry : {0x42, 0x45, 0x48, 0x4B}) {
		o.cpu.write8(OriginalExe::RET_SEG, (uint16_t)entry, 0xCA);
		o.cpu.write16(OriginalExe::RET_SEG, (uint16_t)(entry + 1), 4);
	}
	o.stub(0x3B8F9, 4, [&](Cpu8086 &c) {
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	// the kinds of the creature table (seg066: the types as words)
	std::vector<int> types;
	uint16_t tseg, toff;
	o.segOff(0x3CEA0, tseg, toff);
	for (int i = 0; i < 64; ++i) {
		int t = o.cpu.read16(tseg, (uint16_t)(toff + 2 * i));
		if (!t)
			break;
		types.push_back(t);
	}
	int failures = 0, runs = 0, things = 0;
	const int X = 500, Y = 500;
	for (int type : types) {
		for (int flagged = 0; flagged < 2; ++flagged) {
			if (flagged && type < 0x1AA)
				continue;
			for (int seed = 1; seed <= 60; ++seed) {
				int typeWord = type | (flagged ? 0x8000 : 0);
				made.clear();
				nextId = 0x140;
				for (int a = 0; a < 0x120; ++a) // (nothing but the creature)
					o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * a), 0);
				o.cpu.write8(o.DS_SEG, (uint16_t)(0x3433 + ACT), 0);
				rngO.seed((uint16_t)seed);
				g.seedRandom((uint16_t)seed);
				if (!o.call(0x363E9, {0, (uint16_t)Y, (uint16_t)X, (uint16_t)typeWord})) {
					std::printf("the original stopped: %s at %04X:%04X (type %X)%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, type, 10);
					return 1;
				}
				std::vector<Made> oMade = made;
				// the things given to a chest name the chest by its id: make them the order the things were made in
				for (Made &m : oMade)
					if (!m.onMap && m.owner >= 0x140)
						m.owner -= 0x140;
				// the final numbers of the things (a chest's frame, the spells' bit 2, the pieces' bit 0x20)
				for (size_t i = 0; i < oMade.size(); ++i) {
					int id = 0x140 + (int)i;
					oMade[i].type = o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id));
					oMade[i].status = o.cpu.read8(o.DS_SEG, (uint16_t)(0xA0AB + id));
				}
				// the engine
				int n0 = (int)w.objects.size();
				int k = w.addActor(ACT, type, X, Y, 0);
				g.makeU6CreatureForTest(ACT, typeWord);
				std::vector<Made> eMade;
				const ObjList &al = w.actors;
				for (int i = n0 + 1; i < (int)w.objects.size(); ++i) {
					const World::Obj &ob = w.objects[i];
					if (ob.onMap()) {
						eMade.push_back(Made{true, ob.x, ob.y, ob.quantity | (ob.quality << 8), ob.status, ob.type | (ob.frame << 10)});
					} else {
						int st = ob.status;
						bool inChest = (ob.status & ObjRecord::LOCATION_MASK) == ObjRecord::IN_CONTAINER;
						int owner = inChest ? ob.parent - (n0 + 1) : -1;
						if (!inChest && (st & ObjRecord::LOCATION_MASK) == ObjRecord::IN_INVENTORY && ob.type == 0x62)
							st = (st & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER; // (the original keeps the chest's bits as written)
						eMade.push_back(Made{false, owner, 0, ob.quantity | (ob.quality << 8), st, ob.type | (ob.frame << 10)});
					}
				}
				int oNext = (int)rngO.next(), eNext = g.nextRandomForTest();
				bool same = oMade.size() == eMade.size();
				for (size_t i = 0; same && i < oMade.size(); ++i)
					same = oMade[i] == eMade[i];
				const int eObj = w.objects[k].type | (w.objects[k].frame << 10);
				int oObj = o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * ACT));
				bool nums = al.strength[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x8C4A + ACT)) && al.dexterity[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x3316 + ACT)) &&
							al.intelligence[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x3433 + ACT)) && al.hp[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x66E4 + ACT)) &&
							al.status[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x9FAB + ACT)) && al.level[ACT] == o.cpu.read8(LEVEL, (uint16_t)ACT) &&
							al.unknown13f1[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x9AF5 + ACT)) && al.moves[ACT] == o.cpu.read8(o.DS_SEG, (uint16_t)(0x8D4A + ACT)) &&
							al.exp[ACT] == o.cpu.read16(o.DS_SEG, (uint16_t)(0x9BF5 + 2 * ACT)) && al.worktype[ACT] == o.cpu.read8(WORK, (uint16_t)ACT) && al.unknown12f1[ACT] == o.cpu.read8(F12, (uint16_t)ACT) && eObj == oObj && eNext == oNext;
				if (!(same && nums) && failures < 8) {
					std::printf("DIFF type %X%s seed %d: %zu/%zu things, numbers %s", type, flagged ? " (flagged)" : "", seed, eMade.size(), oMade.size(), nums ? "agree" : "DIFFER");
					for (size_t i = 0; i < oMade.size() && i < eMade.size(); ++i)
						if (!(oMade[i] == eMade[i])) {
							std::printf("; thing %zu: engine (%s %d,%d qty %X st %02X type %X) original (%s %d,%d qty %X st %02X type %X)", i, eMade[i].onMap ? "map" : "held", eMade[i].owner, eMade[i].y,
										eMade[i].quantity, eMade[i].status, eMade[i].type, oMade[i].onMap ? "map" : "held", oMade[i].owner, oMade[i].y, oMade[i].quantity, oMade[i].status, oMade[i].type);
							break;
						}
					if (!nums)
						std::printf("; str %d/%d dex %d/%d int %d/%d hp %d/%d status %02X/%02X level %d/%d magic %d/%d moves %d/%d exp %d/%d obj %X/%X", al.strength[ACT],
									o.cpu.read8(o.DS_SEG, (uint16_t)(0x8C4A + ACT)), al.dexterity[ACT], o.cpu.read8(o.DS_SEG, (uint16_t)(0x3316 + ACT)), al.intelligence[ACT],
									o.cpu.read8(o.DS_SEG, (uint16_t)(0x3433 + ACT)), al.hp[ACT], o.cpu.read8(o.DS_SEG, (uint16_t)(0x66E4 + ACT)), al.status[ACT],
									o.cpu.read8(o.DS_SEG, (uint16_t)(0x9FAB + ACT)), al.level[ACT], o.cpu.read8(LEVEL, (uint16_t)ACT), al.unknown13f1[ACT],
									o.cpu.read8(o.DS_SEG, (uint16_t)(0x9AF5 + ACT)), al.moves[ACT], o.cpu.read8(o.DS_SEG, (uint16_t)(0x8D4A + ACT)), al.exp[ACT],
									o.cpu.read16(o.DS_SEG, (uint16_t)(0x9BF5 + 2 * ACT)), eObj, oObj);
					std::printf("%c", 10);
				}
				failures += !(same && nums);
				things += (int)oMade.size();
				++runs;
				// (the engine's things are put away)
				for (int i = n0; i < (int)w.objects.size(); ++i)
					if (!w.objects[i].deleted)
						w.deleteObject(i);
			}
		}
	}
	std::printf("%d runs, %d differences (%d things made)%c", runs, failures, things, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
