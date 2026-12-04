// An egg of Ultima VI looked at (egg_used_up, sub_366B0: the hour, the chance, the things it holds made one by one, the first on the egg's square and the rest about it by sub_2B2CC, the worktype
// of the creatures, the silver serpent's body and the four tails of the 0x16D) in the original code of the unpacked GAME.EXE on the 8086 interpreter and Creatures::hatchU6, from the same random
// numbers over open ground: the creatures made with their numbers, side, worktype, square and what they carry, the things on the map, and the next random number must agree.
// Whether a thing may stand on a square (can_actor_enter) is the movement rules' business, not the egg's: the original is given the answers the engine's rules gave, in order.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "engine/random.h"
#include "original_code.h"
#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <vector>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

namespace {
struct Made {
	int quantity, status, type;
	bool operator==(const Made &o) const {
		return quantity == o.quantity && status == o.status && type == o.type;
	}
};
struct MapThing {
	int x, y, quantity, status, type;
	bool operator==(const MapThing &o) const {
		// the rear pieces of the creatures from 0x1A9 up and the dragons' and ships' (sub_1A62D, run by put_thing_on_square, which the original's side stubs out) are made on the egg's square and left there by the stub; the engine puts
		// them where the creature's facing says, so only the rest is compared for them (the pieces are checked in test_parts)
		int base = type & 0x3FF;
		bool piece = base >= 0x1A9 || base == 0x19B || base == 0x19C;
		return (piece || (x == o.x && y == o.y)) && quantity == o.quantity && status == o.status && type == o.type;
	}
};
struct Creature {
	int type, str, dex, intel, hp, status, level, magic, moves, worktype, w12, flags, x, y;
	std::vector<Made> loot;
	bool operator==(const Creature &o) const {
		return type == o.type && str == o.str && dex == o.dex && intel == o.intel && hp == o.hp && status == o.status && level == o.level && magic == o.magic && moves == o.moves &&
			   worktype == o.worktype && w12 == o.w12 && flags == o.flags && x == o.x && y == o.y && loot == o.loot;
	}
};
struct Content {
	int type, count, quality, flag;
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
	w.objects.reserve(w.objects.size() + 400000);
	Game g(w);
	BorlandRandom rngO;
	o.stackSeg = o.DS_SEG;
	o.stackTop = 0xF800;
	const uint16_t LEVEL = 0x6000, WORK = 0x6100, F12 = 0x6200, MOVE = 0x6300;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x4669C, LEVEL);
	far(0x40D94, WORK);
	far(0x47685, F12);
	far(0x4259C, MOVE);
	for (int entry : {0x42, 0x45, 0x48, 0x4B}) {
		o.cpu.write8(OriginalExe::RET_SEG, (uint16_t)entry, 0xCA);
		o.cpu.write16(OriginalExe::RET_SEG, (uint16_t)(entry + 1), 4);
	}
	const int EGG = 0x130;
	std::vector<int> chain;
	size_t at = 0;
	int nextActor = 0xE0, nextThing = 0x400;
	std::map<int, std::vector<int>> givenIds; // creature -> ids of what it was given, in order
	std::map<int, int> actorOfThing;          // thing id -> the creature that carries it (for what is in a chest)
	std::vector<int> mapIds, actorsMade, consumed;
	std::vector<int> replay;
	size_t replayAt = 0;
	auto setPos = [&](int id, int x, int y, int z) {
		uint32_t v = (uint32_t)(x & 0x3FF) | ((uint32_t)(y & 0x3FF) << 10) | ((uint32_t)z << 20);
		for (int q = 0; q < 3; ++q)
			o.cpu.write8(o.DS_SEG, (uint16_t)(0x6828 + 3 * id + q), (uint8_t)(v >> (8 * q)));
	};
	auto getPos = [&](int id, int &x, int &y) {
		uint32_t v = (uint32_t)o.cpu.read8(o.DS_SEG, (uint16_t)(0x6828 + 3 * id)) | (uint32_t)o.cpu.read8(o.DS_SEG, (uint16_t)(0x6828 + 3 * id + 1)) << 8 |
					 (uint32_t)o.cpu.read8(o.DS_SEG, (uint16_t)(0x6828 + 3 * id + 2)) << 16;
		x = (int)(v & 0x3FF);
		y = (int)((v >> 10) & 0x3FF);
	};
	o.stub(0x19D00, 2, [&](Cpu8086 &c) {
		at = 0;
		c.ax = chain.empty() ? 0xFFFF : (uint16_t)chain[at++];
	});
	o.stub(0x19D59, 0, [&](Cpu8086 &c) { c.ax = at < chain.size() ? (uint16_t)chain[at++] : 0xFFFF; });
	o.stub(0x1AA00, 8, [&](Cpu8086 &c) { // make_actor
		int z = c.read16(c.ss, (uint16_t)(c.sp + 4)), y = c.read16(c.ss, (uint16_t)(c.sp + 6)), x = c.read16(c.ss, (uint16_t)(c.sp + 8)), type = c.read16(c.ss, (uint16_t)(c.sp + 10));
		int id = nextActor++;
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), 0x21);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + id), 0);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)type);
		o.cpu.write8(MOVE, (uint16_t)id, 0);
		setPos(id, x, y, z);
		actorsMade.push_back(id);
		c.ax = (uint16_t)id;
	});
	o.stub(0x1A968, 8, [&](Cpu8086 &c) { // give_thing
		int owner = c.read16(c.ss, (uint16_t)(c.sp + 4)), qty = c.read16(c.ss, (uint16_t)(c.sp + 6)), status = c.read8(c.ss, (uint16_t)(c.sp + 8)), type = c.read16(c.ss, (uint16_t)(c.sp + 10));
		int id = nextThing++;
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), (uint8_t)(status | (type == 0x18C ? 0 : 0x20)));
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)type);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id), (uint16_t)qty);
		int actor = owner < 0x100 ? owner : actorOfThing[owner];
		givenIds[actor].push_back(id);
		actorOfThing[id] = actor;
		c.ax = (uint16_t)id;
	});
	o.stub(0x1A867, 12, [&](Cpu8086 &c) { // make_thing_on
		int z = c.read16(c.ss, (uint16_t)(c.sp + 4)), y = c.read16(c.ss, (uint16_t)(c.sp + 6)), x = c.read16(c.ss, (uint16_t)(c.sp + 8)), qty = c.read16(c.ss, (uint16_t)(c.sp + 10)),
			status = c.read8(c.ss, (uint16_t)(c.sp + 12)), type = c.read16(c.ss, (uint16_t)(c.sp + 14));
		int mask = z == 0 ? 0x3FF : 0xFF;
		int id = nextThing++;
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), (uint8_t)(status | 0x20));
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)type);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id), (uint16_t)qty);
		setPos(id, x & mask, y & mask, z);
		mapIds.push_back(id);
		c.ax = (uint16_t)id;
	});
	o.stub(0x1B26F, 8, [&](Cpu8086 &c) { // a thing put on a square
		int z = c.read16(c.ss, (uint16_t)(c.sp + 4)), y = c.read16(c.ss, (uint16_t)(c.sp + 6)), x = c.read16(c.ss, (uint16_t)(c.sp + 8)), id = c.read16(c.ss, (uint16_t)(c.sp + 10));
		setPos(id, x, y, z);
	});
	o.stub(0x25D7F, 6, [&](Cpu8086 &c) { c.ax = replayAt < replay.size() ? (uint16_t)replay[replayAt++] : 1; }); // can_actor_enter: what the engine's rules said
	o.stub(0x1AC65, 2, [&](Cpu8086 &c) { consumed.push_back(c.read16(c.ss, (uint16_t)(c.sp + 4))); });
	o.stub(0x19FA2, 6, [](Cpu8086 &c) { c.ax = 0xFFFF; }); // trigger_trap_check: the Avatar has no 0x4C
	o.stub(0x146A9, 4, [](Cpu8086 &c) { c.ax = 0; });
	o.stub(0x3B8F9, 4, [&](Cpu8086 &c) {
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	// what a creature egg may hold
	std::vector<int> types;
	uint16_t tseg, toff;
	o.segOff(0x3CEA0, tseg, toff);
	for (int i = 0; i < 64; ++i) {
		int t = o.cpu.read16(tseg, (uint16_t)(toff + 2 * i));
		if (!t)
			break;
		types.push_back(t);
	}
	const int PLAIN[] = {0x80, 0x58, 0x25, 0x4E, 0xD1};
	// open ground, 21 x 21 squares
	int px = 0, py = 0;
	for (int y = 100; y < 900 && !px; y += 7)
		for (int x = 100; x < 900 && !px; x += 7) {
			bool ok = true;
			for (int yy = y - 10; yy <= y + 10 && ok; ++yy)
				for (int xx = x - 10; xx <= x + 10 && ok; ++xx) {
					std::vector<int> there;
					w.objectsAt(xx, yy, 0, there);
					int tl = w.map.tile(0, xx, yy) & (TileFlags::TILES - 1);
					ok = !(w.flags.flags1[tl] & 3) && !(w.flags.flags2[tl] & 0x20) && there.empty() && w.flags.flags1[tl] == w.flags.flags1[w.map.tile(0, x, y) & (TileFlags::TILES - 1)];
				}
			if (ok) {
				px = x;
				py = y;
			}
		}
	if (!px) {
		std::printf("skip (no open ground)%c", 10);
		return 0;
	}
	const int PARTY_X = px + 200, PARTY_Y = py; // (far away: the rule about squares near the party does not play a part)
	auto clearTemps = [&]() {
		for (int a = 0xE0; a < 256; ++a) {
			int k = w.actorObject(a);
			if (k >= 0 && !w.objects[k].deleted)
				w.deleteObject(k);
			w.actors.hp[a] = 0;
		}
	};
	// the egg of the engine (and what it holds): returns the index of the egg; firstAfter is where the objects that hatching makes begin
	auto buildEgg = [&](int eggStatus, int chance, int quality, const std::vector<Content> &contents, int &firstAfter) {
		World::Obj egg;
		egg.status = (uint8_t)eggStatus;
		egg.x = (uint16_t)px;
		egg.y = (uint16_t)py;
		egg.z = 0;
		egg.type = 0x14F;
		egg.frame = 0;
		egg.quantity = (uint8_t)chance;
		egg.quality = (uint8_t)quality;
		egg.actor = -1;
		egg.parent = -1;
		w.objects.push_back(egg);
		int eggIndex = (int)w.objects.size() - 1;
		w.addToMap(eggIndex);
		for (const Content &ct : contents) {
			World::Obj co;
			co.status = (uint8_t)(ObjRecord::IN_CONTAINER | ct.flag);
			co.x = co.y = 0;
			co.z = 0;
			co.type = (uint16_t)ct.type;
			co.frame = 0;
			co.quantity = (uint8_t)ct.count;
			co.quality = (uint8_t)ct.quality;
			co.actor = -1;
			co.parent = eggIndex;
			w.objects.push_back(co);
		}
		firstAfter = (int)w.objects.size();
		return eggIndex;
	};
	// (the squares the engine lets a kind of creature stand on are its movement rules: kinds that cannot be put about the egg on this ground are left out)
	{
		std::vector<int> usable;
		for (int t : types) {
			clearTemps();
			int n0 = (int)w.objects.size(), after = 0;
			int egg = buildEgg(0, 100, 0, {Content{t, 6, 0, 0}}, after);
			g.seedRandom(1);
			g.hatchEggForTest(egg, 12, PARTY_X, PARTY_Y);
			int alive = 0;
			for (int a = 0xE0; a < 256; ++a) {
				int k = w.actorObject(a);
				alive += k >= n0 && !w.objects[k].deleted;
			}
			for (int i = n0; i < (int)w.objects.size(); ++i)
				if (!w.objects[i].deleted)
					w.deleteObject(i);
			if (alive >= 6 || t == 0x19D || t == 0x16D)
				usable.push_back(t);
		}
		clearTemps();
		types = usable;
	}
	int failures = 0, runs = 0, made = 0, hatched = 0;
	for (int seed = 1; seed <= 1500; ++seed) {
		BorlandRandom pat((uint16_t)(seed * 13 + 5));
		int tens = pat.next() % 4, units = pat.next() % 5, hour = pat.next() % 24;
		int chance = (pat.next() & 3) == 0 ? 100 : 20 + pat.next() % 81, eggStatus = (pat.next() & 7) == 0 ? 0x20 : 0;
		int nContents = 1 + pat.next() % 3;
		std::vector<Content> contents;
		for (int i = 0; i < nContents; ++i) {
			int pick = pat.next() % 10, type;
			if (pick < 7)
				type = types[pat.next() % types.size()];
			else if (pick < 8)
				type = PLAIN[pat.next() % 5];
			else if (pick < 9)
				type = 0x19D;
			else
				type = 0x16D;
			contents.push_back(Content{type, 1 + (int)(pat.next() % 4), (int)(pat.next() % 3 == 0 ? 0 : (int)(pat.next() % 0x12)), (pat.next() & 7) == 0 ? 0x40 : 0});
		}
		const int quality = tens * 10 + units;
		// the engine first: what its movement rules say of each square tried is kept for the original
		clearTemps();
		int n0 = (int)w.objects.size(), n1 = 0;
		int eggIndex = buildEgg(eggStatus, chance, quality, contents, n1);
		replay.clear();
		replayAt = 0;
		g.logEggPlacements(&replay);
		g.seedRandom((uint16_t)seed);
		g.hatchEggForTest(eggIndex, hour, PARTY_X, PARTY_Y);
		g.logEggPlacements(nullptr);
		int eNext = g.nextRandomForTest();
		std::vector<Creature> eC;
		std::vector<MapThing> eM;
		std::vector<int> actorIds;
		for (int a = 0xE0; a < 256; ++a) {
			int k = w.actorObject(a);
			if (k < 0 || w.objects[k].deleted || k < n1)
				continue;
			const ObjList &al = w.actors;
			Creature cr;
			cr.type = w.objects[k].type | (w.objects[k].frame << 10);
			if (w.objects[k].type == 0x177)
				cr.type = 0x177; // the joints between slimes (sub_1A081, which put_thing_on_square runs and the original's side stubs out) are checked in test_parts
			cr.str = al.strength[a];
			cr.dex = al.dexterity[a];
			cr.intel = al.intelligence[a];
			cr.hp = al.hp[a];
			cr.status = al.status[a];
			cr.level = al.level[a];
			cr.magic = al.unknown13f1[a];
			cr.moves = al.moves[a];
			cr.worktype = al.worktype[a];
			cr.w12 = al.unknown12f1[a];
			cr.flags = al.movementFlags[a];
			cr.x = w.objects[k].x;
			cr.y = w.objects[k].y;
			eC.push_back(cr);
			actorIds.push_back(a);
		}
		std::map<int, int> actorOfObject; // object index -> creature (what is carried, and what is in a chest)
		for (int i = n1; i < (int)w.objects.size(); ++i) {
			const World::Obj &ob = w.objects[i];
			if (ob.deleted)
				continue;
			if (ob.onMap()) {
				if (ob.actor < 0)
					eM.push_back(MapThing{ob.x, ob.y, ob.quantity | (ob.quality << 8), ob.status & 0x27, ob.type | (ob.frame << 10)});
				continue;
			}
			int actor;
			if ((ob.status & ObjRecord::LOCATION_MASK) == ObjRecord::IN_CONTAINER) {
				auto it = actorOfObject.find(ob.parent);
				if (it == actorOfObject.end())
					continue;
				actor = it->second;
			} else {
				actor = ob.parent;
			}
			actorOfObject[i] = actor;
			for (size_t c = 0; c < actorIds.size(); ++c)
				if (actorIds[c] == actor)
					eC[c].loot.push_back(Made{ob.quantity | (ob.quality << 8), ob.status & 0x27, ob.type | (ob.frame << 10)});
		}
		// the original
		chain.clear();
		for (int i = 0; i < (int)contents.size(); ++i) {
			int id = EGG + 1 + i;
			chain.push_back(id);
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)contents[i].type);
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id), (uint16_t)(contents[i].count | (contents[i].quality << 8)));
			o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), (uint8_t)(0x08 | contents[i].flag));
		}
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * EGG), 0x14F);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * EGG), (uint16_t)(chance | (quality << 8)));
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + EGG), (uint8_t)eggStatus);
		setPos(EGG, px, py, 0);
		o.setW(0x404A6, (uint16_t)PARTY_X);
		o.setW(0x404A8, (uint16_t)PARTY_Y);
		o.setW(0x404AA, 0);
		o.setB(0x4049D, (uint8_t)hour);
		o.setB(0x3DB8D, 0);
		o.setW(0x400F0, 0);
		o.setW(0x3F006, 0); // (a round of its own: nothing has been heard in it yet)
		o.setB(0x466A0, 1);
		o.cpu.write8(o.DS_SEG, 0x3533, 1);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2), 0x19A);
		nextActor = 0xE0;
		nextThing = 0x400;
		givenIds.clear();
		actorOfThing.clear();
		mapIds.clear();
		actorsMade.clear();
		consumed.clear();
		rngO.seed((uint16_t)seed);
		if (!o.call(0x366B0, {(uint16_t)EGG})) {
			std::printf("the original stopped: %s at %04X:%04X (seed %d)%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, seed, 10);
			return 1;
		}
		std::vector<Creature> oC;
		for (int id : actorsMade) {
			if (std::find(consumed.begin(), consumed.end(), id) != consumed.end())
				continue;
			Creature cr;
			cr.type = o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id));
			cr.str = o.cpu.read8(o.DS_SEG, (uint16_t)(0x8C4A + id));
			cr.dex = o.cpu.read8(o.DS_SEG, (uint16_t)(0x3316 + id));
			cr.intel = o.cpu.read8(o.DS_SEG, (uint16_t)(0x3433 + id));
			cr.hp = o.cpu.read8(o.DS_SEG, (uint16_t)(0x66E4 + id));
			cr.status = o.cpu.read8(o.DS_SEG, (uint16_t)(0x9FAB + id));
			cr.level = o.cpu.read8(LEVEL, (uint16_t)id);
			cr.magic = o.cpu.read8(o.DS_SEG, (uint16_t)(0x9AF5 + id));
			cr.moves = o.cpu.read8(o.DS_SEG, (uint16_t)(0x8D4A + id));
			cr.worktype = o.cpu.read8(WORK, (uint16_t)id);
			cr.w12 = o.cpu.read8(F12, (uint16_t)id);
			cr.flags = o.cpu.read8(MOVE, (uint16_t)id);
			getPos(id, cr.x, cr.y);
			for (int tid : givenIds[id])
				cr.loot.push_back(Made{o.cpu.read16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * tid)), o.cpu.read8(o.DS_SEG, (uint16_t)(0xA0AB + tid)) & 0x27, o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * tid))});
			oC.push_back(cr);
		}
		std::vector<MapThing> oM;
		for (int id : mapIds) {
			if (std::find(consumed.begin(), consumed.end(), id) != consumed.end())
				continue;
			int x, y;
			getPos(id, x, y);
			oM.push_back(MapThing{x, y, o.cpu.read16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id)), o.cpu.read8(o.DS_SEG, (uint16_t)(0xA0AB + id)) & 0x27, o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id))});
		}
		int oNext = (int)rngO.next();
		bool same = oC.size() == eC.size() && oM.size() == eM.size() && oNext == eNext;
		for (size_t i = 0; same && i < oC.size(); ++i)
			same = oC[i] == eC[i];
		for (size_t i = 0; same && i < oM.size(); ++i)
			same = oM[i] == eM[i];
		if (!same && failures < 6) {
			std::printf("DIFF seed %d (quality %d chance %d hour %d egg status %02X; holds", seed, quality, chance, hour, eggStatus);
			for (const Content &ct : contents)
				std::printf(" %X x%d q%d f%d", ct.type, ct.count, ct.quality, ct.flag);
			std::printf("): creatures %zu/%zu, map things %zu/%zu, next random %d/%d (engine/original)", eC.size(), oC.size(), eM.size(), oM.size(), eNext, oNext);
			for (size_t i = 0; i < oC.size() && i < eC.size(); ++i)
				if (!(oC[i] == eC[i])) {
					const Creature &a = oC[i], &b = eC[i];
					std::printf("; creature %zu: engine type %X str %d dex %d int %d hp %d st %02X lv %d mp %d wt %d/%d fl %d at %d,%d loot %zu / original type %X str %d dex %d int %d hp %d st %02X lv %d mp %d wt %d/%d fl %d at %d,%d loot %zu",
								i, b.type, b.str, b.dex, b.intel, b.hp, b.status, b.level, b.magic, b.worktype, b.w12, b.flags, b.x, b.y, b.loot.size(), a.type, a.str, a.dex, a.intel, a.hp, a.status, a.level,
								a.magic, a.worktype, a.w12, a.flags, a.x, a.y, a.loot.size());
					break;
				}
			for (size_t i = 0; i < oM.size() && i < eM.size(); ++i)
				if (!(oM[i] == eM[i])) {
					std::printf("; map thing %zu: engine %d,%d q %X st %02X t %X / original %d,%d q %X st %02X t %X", i, eM[i].x, eM[i].y, eM[i].quantity, eM[i].status, eM[i].type, oM[i].x, oM[i].y,
								oM[i].quantity, oM[i].status, oM[i].type);
					break;
				}
			if (getenv("EGGDBG")) {
				for (auto &m : eM) std::printf("\n  E map %d,%d t %X", m.x, m.y, m.type);
				for (auto &m : oM) std::printf("\n  O map %d,%d t %X", m.x, m.y, m.type);
				for (auto &m : eC) std::printf("\n  E cr %d,%d t %X", m.x, m.y, m.type);
				for (auto &m : oC) std::printf("\n  O cr %d,%d t %X", m.x, m.y, m.type);
			}
			std::printf("%c", 10);
		}
		failures += !same;
		made += (int)oC.size();
		hatched += !oC.empty() || !oM.empty();
		++runs;
		for (int i = n0; i < (int)w.objects.size(); ++i)
			if (!w.objects[i].deleted)
				w.deleteObject(i);
	}
	std::printf("%d runs, %d differences (the egg hatched in %d, %d creatures made)%c", runs, failures, hatched, made, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
