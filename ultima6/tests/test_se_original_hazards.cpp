// The hazards of Savage Empire (hazards_actors_in_view, sub_145A4, with hazard_square_effect, sub_14338, and hurt_target) in the original code on the 8086 interpreter and
// Game::seHazardsOf, from the same people, the same squares (the engine terrain and things) and the same random numbers: hit points, status and the object statuses must agree.
// The squares are the hazards of the tile flags (and the web, fire and field things that make them) with the actor of several kinds on them (skipped without the game).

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
	w.objects.reserve(w.objects.size() + 8192);
	Game g(w);
	BorlandRandom rngO;
	const uint16_t WORK = 0x6000, BASE = 0x6100, MOVE = 0x6300, COMBAT = 0x6400, BASETILE = 0x5000, FLAGS3 = 0x5100, FLAGS1 = 0x5300;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x44166, WORK);
	far(0x4AF9E, BASE);
	far(0x44062, MOVE);
	far(0x44E44, COMBAT);
	far(0x46954, BASETILE);
	far(0x470A0, FLAGS3);
	far(0x4AF5A, FLAGS1);
	for (int i = 0; i < BaseTile::TYPES; ++i)
		o.cpu.write16(BASETILE, (uint16_t)(2 * i), w.baseTile.firstTile[i]);
	for (int i = 0; i < TileFlags::TILES; ++i) {
		o.cpu.write8(FLAGS3, (uint16_t)i, w.flags.flags3[i]);
		o.cpu.write8(FLAGS1, (uint16_t)i, w.flags.flags1[i]);
	}
	std::vector<int> chain; // the engine objects on the square, as the original list of them
	size_t at = 0;
	int level = 0;
	int terrainCalls = 0;
	o.stub(0x19D2B, 6, [&](Cpu8086 &c) { // terrain_tile_at(z, y, x)
		int y = c.read16(c.ss, (uint16_t)(c.sp + 6)), x = c.read16(c.ss, (uint16_t)(c.sp + 8));
		int mask = level == 0 ? 0x3FF : 0xFF;
		++terrainCalls;
		c.ax = (uint16_t)(w.map.tile(level, x & mask, y & mask) & 0xFF);
	});
	o.stub(0x1AB94, 6, [&](Cpu8086 &c) {
		at = 0;
		c.ax = chain.empty() ? 0xFFFF : (uint16_t)chain[at++];
	});
	o.stub(0x1A96A, 0, [&](Cpu8086 &c) { c.ax = at < chain.size() ? (uint16_t)chain[at++] : 0xFFFF; });
	o.stub(0x1431D, 0, [](Cpu8086 &) {});             // hazard_flash
	o.stub(0x2A6AD, 2, [](Cpu8086 &c) { c.ax = 0; }); // kill_actor
	o.stub(0x37658, 2, [](Cpu8086 &) {});
	o.stub(0x1E046, 2, [](Cpu8086 &c) { c.ax = 0; });
	o.stub(0x18AB9, 0, [](Cpu8086 &) {});
	o.stub(0x3B58F, 4, [&](Cpu8086 &c) {
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	o.stub(0x286F7, 4, [](Cpu8086 &) {});
	o.stub(0x28764, 2, [](Cpu8086 &) {});
	o.stub(0x2B042, 2, [](Cpu8086 &) {});
	o.stub(0x31838, 2, [](Cpu8086 &) {});
	// the squares: the terrain with the hazard flag (flags 1, 8) somewhere on the map, and a plain square with a thing whose tile has the flag or hides (flags 3, 4) or is a 0x124
	std::vector<std::pair<int, int>> thingTypes;
	for (int t = 0; t < 0x200; ++t)
		for (int f = 0; f < 8; ++f) {
			int tile = (w.baseTile.firstTile[t] + f) & (TileFlags::TILES - 1);
			if (w.baseTile.firstTile[t] && ((w.flags.flags1[tile] & 8) || (w.flags.flags3[tile] & 4) || t == 0x124))
				thingTypes.push_back({t, f});
		}
	std::vector<std::pair<int, int>> terrain;
	for (int y = 0; y < 1024 && terrain.size() < 40; y += 7)
		for (int x = 0; x < 1024 && terrain.size() < 40; x += 5)
			if (w.flags.flags1[w.map.tile(0, x, y) & 0x7FF] & 8)
				terrain.push_back({x, y});
	std::printf("%zu hazard things, %zu hazard squares%c", thingTypes.size(), terrain.size(), 10);
	int actor = -1;
	for (int a = 2; a < 0xE0 && actor < 0; ++a)
		if (w.actorObject(a) >= 0 && a != 0x19)
			actor = a;
	int ka = w.actorObject(actor);
	{ // the class table of the engine against the one in the data of the original (seg049: the types at 3F432, the flags at +1B4)
		uint16_t seg049 = (uint16_t)(0x3F430 >> 4);
		int bad = 0;
		for (int i = 0; i < 80; ++i) {
			int type = o.cpu.read16(seg049, (uint16_t)(0x3F432 - 0x3F430 + 2 * i));
			if (type == 0)
				break;
			int idx = ::Ultima6::Ultima6::MovementClasses::classOf(type);
			int engine = ::Ultima6::Ultima6::MovementClasses::flags(idx), original = o.cpu.read16(seg049, (uint16_t)(0x1B4 + 2 * i));
			if (idx != i || engine != original) {
				std::printf("CLASS type %X index %d/%d flags %X/%X (engine/original)%c", type, idx, i, engine, original, 10);
				++bad;
			}
		}
		std::printf("class table: %d differences%c", bad, 10);
	}
	int failures = 0, runs = 0, hurt = 0;
	const int TYPES[] = {0x136, 0x13C, 0x143, 0x150, 0x123, 0x126};
	size_t scenario = 0;
	for (int a = 0; a < 256; ++a)
		if (a != actor && w.actorObject(a) >= 0)
			w.moveObject(w.actorObject(a), 900, 900, 0);
	for (int mode = 0; mode < 2; ++mode) {
		size_t count = mode == 0 ? terrain.size() : thingTypes.size();
		for (size_t n = 0; n < count; ++n) {
			for (int type : TYPES) {
				for (int variant = 0; variant < 6; ++variant) {
					BorlandRandom pat((uint16_t)(scenario * 13 + 5));
					++scenario;
					int px = mode == 0 ? terrain[n].first : 300, py = mode == 0 ? terrain[n].second : 300;
					w.moveObject(ka, px, py, 0);
					w.objects[ka].type = (uint16_t)type;
					g.x = px;
					g.y = py;
					g.z = 0;
					int thing = -1;
					if (mode == 1) {
						World::Obj ob;
						ob.status = (uint8_t)(variant & 2 ? 2 : 0);
						ob.x = (uint16_t)px;
						ob.y = (uint16_t)py;
						ob.z = 0;
						ob.type = (uint16_t)thingTypes[n].first;
						ob.frame = (uint8_t)thingTypes[n].second;
						ob.quantity = 1;
						ob.quality = 0;
						ob.actor = -1;
						ob.parent = -1;
						w.objects.push_back(ob);
						thing = (int)w.objects.size() - 1;
						w.addToMap(thing);
					}
					int st = variant & 1 ? 1 : 0, os = (variant & 4) ? 0x40 : (variant & 2) ? 0x80 : 0;
					int str = 1 + pat.next() % 30;
					w.actors.status[actor] = (uint8_t)st;
					w.actors.strength[actor] = (uint8_t)str;
					w.actors.hp[actor] = 200;
					w.actors.movementFlags[actor] = (uint8_t)(variant == 5 ? 8 : 0);
					w.actors.worktype[actor] = 0x81;
					w.objects[ka].status = (uint8_t)os;
					chain.clear();
					std::vector<int> here;
					w.objectsAt(px, py, 0, here);
					int next = 0x100, thingIdx = -1;
					for (int h : here) {
						int idx = w.objects[h].actor >= 0 ? w.objects[h].actor : next++;
						chain.push_back(idx);
						o.cpu.write16(o.DS_SEG, (uint16_t)(0x9CFA + 2 * idx), (uint16_t)(w.objects[h].type | (w.objects[h].frame << 10)));
						o.cpu.write8(o.DS_SEG, (uint16_t)(0x329C + idx), w.objects[h].status);
						if (h == thing)
							thingIdx = idx;
					}
					o.cpu.write8(o.DS_SEG, (uint16_t)(0x6CF0 + actor), (uint8_t)st);
					o.cpu.write8(o.DS_SEG, (uint16_t)(0x53E8 + actor), (uint8_t)str);
					o.cpu.write8(o.DS_SEG, (uint16_t)(0x6DF4 + actor), 200);
					o.cpu.write8(MOVE, (uint16_t)actor, w.actors.movementFlags[actor]);
					o.cpu.write8(WORK, (uint16_t)actor, 0x81);
					o.cpu.write16(BASE, (uint16_t)(2 * actor), w.actors.baseObjFrame[actor]);
					{ // the position: x and y of ten bits and z of four, packed in three bytes
						uint32_t v = (uint32_t)(px & 0x3FF) | ((uint32_t)(py & 0x3FF) << 10);
						for (int q = 0; q < 3; ++q)
							o.cpu.write8(o.DS_SEG, (uint16_t)(0x78E4 + 3 * actor + q), (uint8_t)(v >> (8 * q)));
					}
					o.setW(0x42254, (uint16_t)px);
					o.setW(0x42256, (uint16_t)py);
					o.setW(0x42258, 0);
					o.setW(0x40840, 0);
					rngO.seed((uint16_t)(scenario + 11));
					g.seedRandom((uint16_t)(scenario + 11));
					o.tracing = runs == 0;
					o.executed.clear();
					if (!o.call(0x145A4, {(uint16_t)actor})) {
						std::printf("the original stopped: %s at %04X:%04X (mode %d n %zu type %X variant %d, tile %d)%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, mode, n, type, variant, mode == 0 ? w.map.tile(0, px, py) : -1, 10);
						return 1;
					}
					if (runs == 0) {
						std::printf("trace:");
						for (size_t q = 0; q < o.executed.size() && q < 0; ++q)
							std::printf(" %X", o.executed[q]);
						std::printf("%c", 10);
					}
					if (runs == 0)
						std::printf("first: terrain calls %d, chain %zu, px %d py %d, flags1 of terrain %d%c", terrainCalls, chain.size(), px, py, w.flags.flags1[w.map.tile(0, px, py) & 0x7FF], 10);
					g.seHazardsOf(actor);
					int oHp = o.cpu.read8(o.DS_SEG, (uint16_t)(0x6DF4 + actor)), oSt = o.cpu.read8(o.DS_SEG, (uint16_t)(0x6CF0 + actor)), oOs = o.cpu.read8(o.DS_SEG, (uint16_t)(0x329C + actor));
					int oThing = thingIdx >= 0 ? o.cpu.read8(o.DS_SEG, (uint16_t)(0x329C + thingIdx)) : 0;
					int eThing = thing >= 0 ? w.objects[thing].status : 0;
					bool same = w.actors.hp[actor] == oHp && w.actors.status[actor] == oSt && (w.objects[ka].status & 0xFD) == (oOs & 0xFD) && eThing == oThing;
					if (!same && failures < 10)
						std::printf("DIFF mode %d n %zu type %X variant %d: hp %d/%d status %02X/%02X thing status %02X/%02X (engine/original)%c", mode, n, type, variant, w.actors.hp[actor], oHp, w.actors.status[actor],
									oSt, eThing, oThing, 10);
					failures += !same;
					hurt += oHp < 200 || oSt != st;
					++runs;
					if (thing >= 0)
						w.deleteObject(thing);
				}
			}
		}
	}
	std::printf("%d runs, %d differences (the original did something in %d)%c", runs, failures, hurt, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
