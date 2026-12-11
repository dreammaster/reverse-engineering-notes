// Eggs hatching and the creatures' turns on the real world (skipped when the game data is absent).

#include "ultima6/combat.h"
#include "ultima6/movement.h"
#include "ultima6/session.h"

#include <cstdio>
#include <cstdlib>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
			++failures;                                                          \
		}                                                                        \
	} while (0)

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	// an egg on the surface holding creatures that always hatches
	int egg = -1, embryoType = 0;
	for (size_t i = 0; i < w.objects.size() && egg < 0; ++i) {
		const World::Obj &o = w.objects[i];
		if (o.type != 335 || !o.onMap() || o.z != 0 || o.quality >= 10 || o.quantity != 100)
			continue;
		for (const World::Obj &c : w.objects)
			if (c.location() == 0x08 && c.parent == (int)i && c.type >= 342 && c.type != 413 && ::Ultima6::Ultima6::Combat::stats(c.type)) {
				egg = (int)i;
				embryoType = c.type;
				break;
			}
	}
	// sub_29046 is always called with word_3F004 set: an actor does not step onto a square that hurts (fire, lava ...), though the passability check alone lets it
	{
		int found = -1, fx = 0, fy = 0;
		for (int y = 100; y < 900 && found < 0; ++y)
			for (int x = 100; x < 900 && found < 0; ++x) {
				int t = w.map.tile(0, x, y) & (TileFlags::TILES - 1), l = w.map.tile(0, x - 1, y) & (TileFlags::TILES - 1);
				if ((w.flags.flags1[t] & 0x0A) == 0x08 && !(w.flags.flags1[l] & 0x0A)) {
					std::vector<int> here, there;
					w.objectsAt(x, y, 0, here);
					w.objectsAt(x - 1, y, 0, there);
					if (here.empty() && there.empty()) {
						found = 1;
						fx = x;
						fy = y;
					}
				}
			}
		CHECK(found >= 0);
		if (found >= 0) {
			int actor = 20, k = w.actorObject(actor);
			CHECK(k >= 0);
			if (k >= 0) {
				w.moveObject(k, fx - 1, fy, 0);
				w.actors.hp[actor] = 30;
				bool moved = g.actorStepForTest(actor, 2);
				CHECK(!moved && w.objects[k].x == fx - 1);
			}
		}
	}
	// actor_step 2908D: a party member in combat mode does not step to a square more than eight from the leader, out of combat it does
	{
		int member = w.actors.partyRoster[1], k = w.actorObject(member);
		CHECK(k >= 0);
		if (k >= 0) {
			int lx = w.objects[w.actorObject(w.actors.partyRoster[0])].x, ly = w.objects[w.actorObject(w.actors.partyRoster[0])].y;
			g.x = lx;
			g.y = ly;
			w.actors.status[member] |= 0x80;
			w.moveObject(k, lx + 8, ly, 0);
			g.combatModeForTest(true);
			bool moved = g.actorStepForTest(member, 2);
			CHECK(!moved && w.objects[k].x == lx + 8);
			g.combatModeForTest(false);
			w.moveObject(k, lx + 8, ly, 0);
			bool free = g.actorStepForTest(member, 6) || g.actorStepForTest(member, 0) || g.actorStepForTest(member, 4); // (nearer is always allowed; any open way will do)
			CHECK(free);
			w.moveObject(k, lx + 8, ly, 0);
			g.combatModeForTest(true);
			CHECK(g.actorStepForTest(member, 6) || g.actorStepForTest(member, 0) || g.actorStepForTest(member, 4));
			g.combatModeForTest(false);
		}
	}
	CHECK(egg >= 0);
	if (egg >= 0) {
		int ex = w.objects[egg].x, ey = w.objects[egg].y;
		w.moveObject(w.actorObject(1), ex + 15, ey, 0);
		g.x = ex + 15;
		g.y = ey;
		g.z = 0;
		g.advanceTime(1);
		int found = 0;
		for (int a = 0xE0; a < 256; ++a) {
			int k = w.actorObject(a);
			if (k >= 0 && !w.objects[k].deleted && w.objects[k].type == embryoType)
				++found;
		}
		std::printf("egg at %d,%d hatched %d creatures of type %d\n", ex, ey, found, embryoType);
		CHECK(found > 0);
		// walk far away: they are gone
		w.moveObject(w.actorObject(1), ex + 200, ey, 0);
		g.x = ex + 200;
		g.advanceTime(1);
		int left = 0;
		for (int a = 0xE0; a < 256; ++a) {
			int k = w.actorObject(a);
			left += k >= 0 && !w.objects[k].deleted && w.objects[k].type == embryoType && w.objects[k].x < ex + 100;
		}
		CHECK(left == 0);
	}
	// the combat formation: the companions take their places on the line towards the enemy and strike it (wt_combat_front 2E454 / rear 2E4B9, sub_2A4B6)
	if (w.actors.partySize >= 3) {
		int egg2 = -1;
		for (size_t i = 0; i < w.objects.size() && egg2 < 0; ++i) {
			const World::Obj &o = w.objects[i];
			if (o.type == 335 && o.onMap() && o.z == 0 && o.quality < 10 && o.quantity == 100)
				egg2 = (int)i;
		}
		int ex = w.objects[egg2].x, ey = w.objects[egg2].y;
		w.moveObject(w.actorObject(1), ex + 7, ey, 0);
		g.x = ex + 7;
		g.y = ey;
		g.z = 0;
		g.advanceTime(1);
		// the foe: a creature of our own (an egg within eight squares of the party does not hatch, and what hatches is not the same from one game to the next)
		int foe = 0xE0;
		for (int a = 0xE0; a < 256; ++a) {
			int k = w.actorObject(a);
			if (k >= 0 && !w.objects[k].deleted)
				w.deleteObject(k);
		}
		w.addActor(foe, 0x15F, g.x + 5, g.y, 0);
		w.actors.strength[foe] = 12;
		w.actors.dexterity[foe] = 12;
		w.actors.intelligence[foe] = 5;
		w.actors.moves[foe] = 12;
		CHECK(foe >= 0);
		if (foe >= 0) {
			w.actors.worktype[foe] = 3;
			w.actors.status[foe] |= 0x20;
			w.actors.hp[foe] = 250;
			w.moveObject(w.actorObject(foe), g.x + 5, g.y, 0);
			for (int m = 1; m < w.actors.partySize; ++m)
				w.moveObject(w.actorObject(w.actors.partyRoster[m]), g.x - m, g.y, 0);
			g.handleKey('B');
			bool struck = false;
			for (int r = 0; r < 40; ++r) {
				g.handleKey(' ');
				struck |= w.actors.hp[foe] < 250;
				w.actors.hp[foe] = 250; // (what hatched is a fighter of its own kind: it is kept alive for the line to form)
			}
			int bx = w.objects[w.actorObject(w.actors.partyRoster[1])].x;
			std::printf("front companion at %d (leader %d), foe type %X\n", bx, g.x, w.objects[w.actorObject(foe)].type);
			CHECK(bx > g.x - 1); // the companion came up to the front of the line
			CHECK(struck);       // and the foe has been struck
		}
	}
	// worktype 0x12 (wt_work_12 + sub_298D0): the person walks up to the nearest party member and then goes back to its schedule (0x81)
	{
		for (int m = 0; m < w.actors.partySize; ++m) { // the fight above may have been the party's end: a new game session over the same people, healed
			int member = w.actors.partyRoster[m];
			w.actors.hp[member] = 200;
			w.actors.status[member] &= ~0x10;
			w.actors.worktype[member] = m ? 1 : 2;
			w.moveObject(w.actorObject(member), 307, 352, 0);
		}
		Game g(w);
		int npc = -1;
		for (int a = 2; a < 0xE0 && npc < 0; ++a) {
			int k = w.actorObject(a);
			bool member = false;
			for (int m = 0; m < w.actors.partySize; ++m)
				member |= w.actors.partyRoster[m] == a;
			if (k >= 0 && !member && w.objects[k].onMap() && !(w.actors.status[a] & 0x10))
				npc = a;
		}
		CHECK(npc >= 0);
		if (npc >= 0) {
			g.handleKey('B'); // combat over
			g.x = 307;        // the start: open ground
			g.y = 352;
			w.moveObject(w.actorObject(1), g.x, g.y, 0);
			w.moveObject(w.actorObject(npc), g.x + 3, g.y, 0);
			w.actors.worktype[npc] = 0x12;
			w.actors.moves[npc] = w.actors.dexterity[npc];
			for (int r = 0; r < 60 && w.actors.worktype[npc] == 0x12; ++r)
				g.handleKey(' ');
			std::printf("person %d on worktype 0x12 ends on 0x%02X at %d,%d (party %d,%d) moves %d\n", npc, w.actors.worktype[npc], w.objects[w.actorObject(npc)].x,
						w.objects[w.actorObject(npc)].y, g.x, g.y, (int8_t)w.actors.moves[npc]);
			CHECK(w.actors.worktype[npc] >= 0x81 && w.actors.worktype[npc] <= 0x86); // back on its way to its schedule place
			CHECK(std::abs((int)w.objects[w.actorObject(npc)].x - g.x) <= 1);
		}
	}
	// a slime that is hurt and lives divides (sub_2C2E5 2C576)
	{
		for (int m = 0; m < w.actors.partySize; ++m) {
			int member = w.actors.partyRoster[m];
			w.actors.hp[member] = 250;
			w.actors.status[member] &= ~0x10;
			w.moveObject(w.actorObject(member), 307, 352, 0);
		}
		Game g(w);
		int slime = 0xF0;
		w.addActor(slime, 375, 308, 352, 0);
		w.actors.hp[slime] = 250;
		w.actors.strength[slime] = w.actors.dexterity[slime] = w.actors.intelligence[slime] = 6;
		w.actors.level[slime] = 8;
		w.actors.status[slime] = 0x20;
		w.actors.worktype[slime] = 0x0E; // it stays where it is
		auto slimes = [&]() {
			int n = 0;
			for (int a = 0xE0; a < 256; ++a) {
				int k = w.actorObject(a);
				n += k >= 0 && !w.objects[k].deleted && w.objects[k].type == 375 && w.actors.hp[a] > 0;
			}
			return n;
		};
		CHECK(slimes() == 1);
		for (int i = 0; i < 12 && slimes() == 1; ++i) {
			g.handleKey('A');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_ENTER);
			w.actors.hp[slime] = 250; // the first slime stays alive however hard it is hit
		}
		std::printf("slimes after the blows: %d\n", slimes());
		CHECK(slimes() >= 2);
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
