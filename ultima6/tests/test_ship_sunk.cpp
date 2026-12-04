// A ship that is sunk (actor_dies 2C3A9): its pieces vanish, it becomes a raft (0x19F) with 10 hit points, still alive; a lighter blow only hurts it
// (skipped when the game data is absent).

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

static int pieces(const World &w, int x, int y) {
	int n = 0;
	for (size_t i = 0; i < w.objects.size(); ++i) {
		const World::Obj &o = w.objects[i];
		n += !o.deleted && o.type == 0x19C && o.actor < 0 && o.onMap() && o.x == x && (o.y == y - 1 || o.y == y + 1);
	}
	return n;
}

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	w.moveObject(w.actorObject(1), 300, 310, 0);
	g.x = 300;
	g.y = 310;
	g.z = 0;
	int actor = -1;
	for (int a = 0xE0; a < 0x100 && actor < 0; ++a)
		if (w.actorFree(a))
			actor = a;
	CHECK(actor >= 0);
	if (actor < 0)
		return 1;
	const int sx = 306, sy = 310;
	w.addActor(actor, 0x19C, sx, sy, 0);
	int k = w.actorObject(actor);
	w.objects[k].frame = 9;
	for (int i = 0; i < 2; ++i) {
		World::Obj o;
		o.status = 0;
		o.x = sx;
		o.y = (uint16_t)(sy + (i ? 1 : -1));
		o.z = 0;
		o.type = 0x19C;
		o.frame = (uint8_t)(i ? 17 : 1);
		o.quantity = 1;
		o.quality = 0;
		o.actor = -1;
		o.parent = -1;
		w.objects.push_back(o);
		w.addToMap((int)w.objects.size() - 1);
	}
	w.actors.hp[actor] = 40;
	w.actors.status[actor] = (uint8_t)((w.actors.status[actor] & ~0x70));
	CHECK(pieces(w, sx, sy) == 2);
	// a light blow only hurts
	g.hurtForTest(1, actor, 10);
	CHECK(w.actors.hp[actor] == 30 && w.objects[k].type == 0x19C && pieces(w, sx, sy) == 2);
	// a blow that takes all of it: a raft, 10 hit points, alive, no pieces
	g.hurtForTest(1, actor, 30);
	k = w.actorObject(actor);
	CHECK(w.objects[k].type == 0x19F && w.actors.hp[actor] == 10 && !(w.actors.status[actor] & 0x10));
	CHECK(pieces(w, sx, sy) == 0);
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
