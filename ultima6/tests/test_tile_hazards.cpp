// What the square under an actor does to it when time passes (advance_time calls sub_12F9B once for each actor, which calls apply_tile_damage): skipped without the game data.
// The things used are the fields of the shipped game: type 317 (tile 1164: fire, 1-30), 318 (1165: poison), 320 (1167: sleep), 53 (564: a web).

#include "ultima6/session.h"

#include <cstdio>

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

static int put(World &w, int type, int frame, int x, int y, int z) {
	World::Obj o;
	o.status = 0;
	o.x = (uint16_t)x;
	o.y = (uint16_t)y;
	o.z = (uint8_t)z;
	o.type = (uint16_t)type;
	o.frame = (uint8_t)frame;
	o.quantity = 1;
	o.quality = 0;
	o.actor = -1;
	o.parent = -1;
	w.objects.push_back(o);
	w.addToMap((int)w.objects.size() - 1);
	return (int)w.objects.size() - 1;
}

int main() {
	static World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	const int a = 1, k = w.actorObject(a);
	const int px = w.objects[k].x, py = w.objects[k].y;
	w.actors.status[a] = 0;

	// fire: the Avatar loses hit points; protected, he does not
	int field = put(w, 317, 0, px, py, 0);
	w.actors.hp[a] = 250;
	g.advanceTimeForTest(1);
	CHECK(w.actors.hp[a] < 250);
	CHECK((w.actors.movementFlags[a] & 8) == 0); // (the flag of what was dealt with goes at the end)
	w.actors.hp[a] = 250;
	w.actors.status[a] = 1;
	g.advanceTimeForTest(1);
	CHECK(w.actors.hp[a] == 250);
	w.actors.status[a] = 0;
	w.deleteObject(field);

	// poison: poisoned unless protected
	field = put(w, 318, 0, px, py, 0);
	w.actors.status[a] = 1;
	g.advanceTimeForTest(1);
	CHECK((w.actors.status[a] & 8) == 0);
	w.actors.status[a] = 0;
	g.advanceTimeForTest(1);
	CHECK((w.actors.status[a] & 8) != 0);
	w.deleteObject(field);
	w.actors.status[a] = 0;

	// sleep: asleep
	field = put(w, 320, 0, px, py, 0);
	g.advanceTimeForTest(1);
	CHECK((w.actors.status[a] & 4) != 0);
	w.deleteObject(field);
	w.actors.status[a] = 0;
	w.objects[k].type = w.actors.baseObjFrame[a] & 0x3FF;
	w.objects[k].frame = (uint8_t)(w.actors.baseObjFrame[a] >> 10);

	// an actor that is not of the party is hurt too, when it is near the party (not far from it)
	int other = -1;
	for (int b = 0x20; b < 0xE0 && other < 0; ++b) {
		int kb = w.actorObject(b);
		if (kb >= 0 && !w.objects[kb].deleted && w.objects[kb].z == 0 && w.objects[kb].type < 0x1A7 && !(w.actors.status[b] & 0x90) && w.actors.hp[b] > 0)
			other = b;
	}
	CHECK(other >= 0);
	if (other >= 0) {
		int ko = w.actorObject(other);
		w.moveObject(ko, px + 3, py, 0);
		field = put(w, 317, 0, px + 3, py, 0);
		w.actors.status[other] = 0;
		w.actors.hp[other] = 250;
		g.advanceTimeForTest(1);
		CHECK(w.actors.hp[other] < 250);
		// far away, nothing happens
		w.moveObject(ko, px + 60, py, 0);
		put(w, 317, 0, px + 60, py, 0);
		w.actors.hp[other] = 250;
		g.advanceTimeForTest(1);
		CHECK(w.actors.hp[other] == 250);
	}

	std::printf("%s\n", failures ? "FAILED" : "ok");
	return failures ? 1 : 0;
}
