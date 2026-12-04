// The pieces of the big creatures of Ultima VI (put_thing_on_square -> sub_1A62D, actor_frame_for_direction): a horse's rear piece, a giant's eight and a dragon's four go with the creature
// when it is moved, the horse and dragon turn them when they turn (skipped when the game data is absent).

#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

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

// the objects of a type lying within 2 squares of a square (the pieces of the creature there)
static std::vector<int> piecesAround(World &w, int type, int x, int y, int z) {
	std::vector<int> out;
	for (size_t i = 0; i < w.objects.size(); ++i) {
		const World::Obj &o = w.objects[i];
		if (!o.deleted && o.actor < 0 && o.type == type && o.onMap() && o.z == z && std::abs(o.x - x) <= 2 && std::abs(o.y - y) <= 2)
			out.push_back((int)i);
	}
	return out;
}

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	// the horse of the data (actor 132 at 199,232 facing west, its rear piece at 200,232): moved west the rear piece comes behind it
	{
		int k = w.actorObject(132);
		CHECK(k >= 0 && w.objects[k].type == 0x1AE);
		std::vector<int> rear = piecesAround(w, 0x1AE, w.objects[k].x, w.objects[k].y, 0);
		CHECK(rear.size() == 1);
		if (k >= 0 && rear.size() == 1) {
			int hx = w.objects[k].x, hy = w.objects[k].y;
			CHECK(w.objects[rear[0]].x == hx + 1 && w.objects[rear[0]].y == hy);
			w.moveObject(k, hx - 1, hy, 0);
			CHECK(w.objects[rear[0]].x == hx && w.objects[rear[0]].y == hy);
			// turned to the north in a step it faces north and the rear piece lies south of it
			w.moveObject(k, hx - 1, hy - 1, 0);
			g.actorsForTest().face(132, 0, true);
			CHECK((w.objects[k].frame >> 1) == 0);
			CHECK(w.objects[rear[0]].x == hx - 1 && w.objects[rear[0]].y == hy);
			// turned without a step it stays as it is
			int frame = w.objects[k].frame;
			g.actorsForTest().face(132, 2, false);
			CHECK(w.objects[k].frame == frame);
		}
	}
	// a giant and a dragon made on a free square: all their pieces go one square east with them
	for (int type : {0x176, 0x19B}) {
		int actor = g.makeCreatureAtForTest(type, 300, 300, 0);
		CHECK(actor >= 0);
		if (actor < 0)
			continue;
		int k = w.actorObject(actor);
		int pieceType = type == 0x176 ? 0x1A9 : 0x19B;
		std::vector<int> before = piecesAround(w, pieceType, 300, 300, 0);
		before.erase(std::remove(before.begin(), before.end(), k), before.end());
		CHECK(before.size() == (type == 0x176 ? 8u : 4u));
		std::vector<std::pair<int, int>> at;
		for (int i : before)
			at.push_back({w.objects[i].x, w.objects[i].y});
		w.moveObject(k, 301, 300, 0);
		for (size_t i = 0; i < before.size(); ++i)
			CHECK(w.objects[before[i]].x == at[i].first + 1 && w.objects[before[i]].y == at[i].second);
	}
	// a horse made by an egg (a temporary actor) can be boarded: the rider takes its place and its facing, its rear piece becomes the rider's, and the rear follows a step
	{
		w.moveObject(w.actorObject(1), 300, 310, 0);
		g.x = 300;
		g.y = 310;
		g.z = 0;
		int horse = g.makeCreatureAtForTest(0x1AE, 301, 310, 0);
		CHECK(horse >= 0xE0);
		if (horse >= 0xE0) {
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			int me = w.actorObject(1);
			CHECK(w.objects[me].type == 0x1AF && w.objects[me].x == 301 && w.objects[me].y == 310);
			std::vector<int> rear = piecesAround(w, 0x1AF, 301, 310, 0);
			rear.erase(std::remove(rear.begin(), rear.end(), me), rear.end());
			CHECK(rear.size() == 1);
			if (rear.size() == 1) {
				CHECK(w.objects[rear[0]].x == 302 && w.objects[rear[0]].y == 310);
				g.handleKey(KEY_LEFT);
				CHECK(w.objects[me].x == 300 && w.objects[rear[0]].x == 301 && w.objects[rear[0]].y == 310);
			}
		}
	}
	// two slimes side by side show the joint between them (sub_1A081), and lose it when one is moved away
	{
		int a = g.makeCreatureAtForTest(0x177, 320, 300, 0), b = g.makeCreatureAtForTest(0x177, 321, 300, 0);
		CHECK(a >= 0 && b >= 0);
		if (a >= 0 && b >= 0) {
			CHECK(w.objects[w.actorObject(a)].frame == 2 && w.objects[w.actorObject(b)].frame == 8);
			w.moveObject(w.actorObject(b), 321, 303, 0);
			CHECK(w.objects[w.actorObject(a)].frame == 0 && w.objects[w.actorObject(b)].frame == 0);
		}
	}
	// a silver serpent (the body made as an egg makes it): the pieces keep one square apart in order behind the head as it moves, the last one jumping to the square the head left
	{
		static const int SF[4] = {13, 10, 11, 12}, SDX[4] = {0, -1, -1, 0}, SDY[4] = {1, 1, 0, 0};
		int head = g.makeCreatureAtForTest(0x19D, 340, 300, 0);
		CHECK(head >= 0);
		if (head >= 0) {
			int hk = w.actorObject(head);
			w.objects[hk].frame = 0;
			w.objects[hk].quality = 0;
			std::vector<int> pieces;
			for (int v = 0; v < 3; ++v) {
				World::Obj o;
				o.status = 1;
				o.x = (uint16_t)(340 + SDX[v]);
				o.y = (uint16_t)(300 + SDY[v]);
				o.z = 0;
				o.type = 0x19D;
				o.frame = (uint8_t)(v == 2 ? 5 : SF[v]);
				o.quantity = (uint8_t)head;
				o.quality = (uint8_t)(v + 1);
				o.actor = -1;
				o.parent = -1;
				w.objects.push_back(o);
				pieces.push_back((int)w.objects.size() - 1);
				w.addToMap(pieces.back());
			}
			const int STEPS[4][2] = {{1, 0}, {1, 0}, {0, 1}, {1, 0}};
			for (const auto &st : STEPS) {
				int ox = w.objects[hk].x, oy = w.objects[hk].y;
				w.moveObject(hk, ox + st[0], oy + st[1], 0);
				// the piece next to the head is where the head was, and the chain is in order one square apart
				std::vector<int> order = pieces;
				std::sort(order.begin(), order.end(), [&](int a, int b) { return w.objects[a].quality < w.objects[b].quality; });
				CHECK(w.objects[order[0]].x == ox && w.objects[order[0]].y == oy && w.objects[order[0]].quality == 1);
				int px = w.objects[hk].x, py = w.objects[hk].y;
				for (int p : order) {
					CHECK(std::abs(w.objects[p].x - px) + std::abs(w.objects[p].y - py) == 1);
					px = w.objects[p].x;
					py = w.objects[p].y;
				}
			}
		}
	}
	// a tangle vine (0x16E, worktype 0xD) with nobody about: three turns in four nothing (its moves are gone), one in four it grows a step in a random direction (never straight back), leaving a
	// piece of itself (a thing 0x16E, the vine in the high byte of its quantity) on the square it left
	{
		int vine = g.makeCreatureAtForTest(0x16E, 360, 300, 0);
		CHECK(vine >= 0);
		if (vine >= 0) {
			int vk = w.actorObject(vine);
			w.actors.worktype[vine] = 0x0D;
			size_t before = w.objects.size();
			int grew = 0;
			for (int turn = 0; turn < 300; ++turn) {
				int ox = w.objects[vk].x, oy = w.objects[vk].y, came = w.actors.movementFlags[vine] & 7;
				w.actors.moves[vine] = 20;
				g.actForTest(vine);
				int nx = w.objects[vk].x, ny = w.objects[vk].y;
				if (nx != ox || ny != oy) {
					++grew;
					CHECK(std::abs(nx - ox) + std::abs(ny - oy) == 1);
					int dir = (nx > ox ? 2 : nx < ox ? 6 : ny > oy ? 4 : 0);
					CHECK((dir ^ came) != 4);
					CHECK((w.actors.movementFlags[vine] & 7) == dir);
					bool found = false;
					for (size_t i = before; i < w.objects.size(); ++i)
						if (!w.objects[i].deleted && w.objects[i].type == 0x16E && w.objects[i].actor < 0 && w.objects[i].x == ox && w.objects[i].y == oy && w.objects[i].quality == vine)
							found = true;
					CHECK(found);
				}
			}
			CHECK(grew > 5 && grew < 100); // under a quarter of the turns (one in four, and a roll of the way it faces sends it back, which is not allowed), fewer where it was blocked
			int pieces = 0;
			for (size_t i = before; i < w.objects.size(); ++i)
				pieces += !w.objects[i].deleted && w.objects[i].type == 0x16E && w.objects[i].actor < 0;
			CHECK(pieces == grew);
		}
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
