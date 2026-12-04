// Boarding and sailing a three-part ship (skipped when the game data is absent).

#include "ultima6/session.h"

#include <cstdio>
#include <string>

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

static std::string logText(const Game &g) {
	std::string s;
	for (const std::string &l : g.log)
		s += l;
	return s;
}

// the squares of the three parts of the ship whose middle is (mx, my)
static int shipAt(const World &w, int x, int y) {
	for (size_t i = 0; i < w.objects.size(); ++i) {
		const World::Obj &o = w.objects[i];
		if (!o.deleted && o.type == 0x19C && o.x == x && o.y == y && o.onMap())
			return (int)i;
	}
	return -1;
}

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	// the ship at 316,443-445 (frames 1, 9, 17: heading north; the middle is ship number 7)
	int mid = shipAt(w, 316, 444);
	CHECK(mid >= 0 && w.objects[mid].frame == 9 && w.objects[mid].quality == 7);
	if (mid < 0)
		return 1;
	// stand on the first walkable square next to the middle: east or west
	int px = 317;
	if (!g.canWalk(px, 444, 0))
		px = 315;
	w.moveObject(w.actorObject(1), px, 444, 0);
	g.x = px;
	g.y = 444;
	g.z = 0;
	int toward = px == 317 ? KEY_LEFT : KEY_RIGHT;
	// without the deed
	g.handleKey('u');
	g.handleKey(toward);
	CHECK(logText(g).find("A deed is required.") != std::string::npos);
	CHECK(shipAt(w, 316, 444) >= 0);
	// with it
	w.addToInventory(1, 0x95, 7, 1);
	g.handleKey('u');
	g.handleKey(toward);
	CHECK(logText(g).find("Boarded.") == std::string::npos); // (the original says nothing)
	CHECK(shipAt(w, 316, 444) < 0 || w.objects[shipAt(w, 316, 444)].actor >= 0); // the middle is now the party's
	CHECK(g.x == 316 && g.y == 444);
	// sail north as far as the water allows, then check the ship has stayed in one piece
	int moved = 0;
	for (int i = 0; i < 6; ++i)
		moved += g.step(0);
	std::printf("sailed %d squares north, now at %d,%d\n", moved, g.x, g.y);
	int bow = shipAt(w, g.x, g.y - 1), stern = shipAt(w, g.x, g.y + 1);
	CHECK(bow >= 0 && w.objects[bow].frame == 1);
	CHECK(stern >= 0 && w.objects[stern].frame == 17);
	// turn east: the ends swing round
	if (g.step(2)) {
		int b2 = shipAt(w, g.x + 1, g.y), s2 = shipAt(w, g.x - 1, g.y);
		CHECK(b2 >= 0 && w.objects[b2].frame == 3);
		CHECK(s2 >= 0 && w.objects[s2].frame == 19);
	}
	// a game saved aboard comes back aboard: the ship's number is kept and the ends still follow
	{
		for (int a = 0xE0; a < 256; ++a) { // (what hatched on the way is hostile and stops a save)
			int k = w.actorObject(a);
			if (k >= 0 && !w.objects[k].deleted)
				w.deleteObject(k);
		}
		g.saveDir = "build/test_ship_save";
		CHECK(g.save());
		World r;
		CHECK(r.load("u6/game", nullptr, g.saveDir));
		Game g2(r);
		CHECK(r.objects[r.actorObject(1)].type == 0x19C && r.objects[r.actorObject(1)].quality == 7);
		int before = g2.x;
		for (int i = 0; i < 3; ++i)
			g2.step(2);
		CHECK(g2.x != before);
		int bow = shipAt(r, g2.x + 1, g2.y), stern = shipAt(r, g2.x - 1, g2.y);
		CHECK(bow >= 0 && r.objects[bow].frame == 3 && stern >= 0 && r.objects[stern].frame == 19);
	}
	// a blow at the party's ship takes the ship's hit points, not the Avatar's; when they are gone the pieces vanish and the party is on a raft of 10 hit points
	{
		int me = w.actorObject(1);
		int hp0 = w.objects[me].quantity, av = w.actors.hp[1];
		CHECK(w.objects[me].type == 0x19C && hp0 > 20);
		g.hurtForTest(0, 1, 20);
		CHECK(w.objects[me].quantity == hp0 - 20 && w.actors.hp[1] == av && w.objects[me].type == 0x19C);
		g.hurtForTest(0, 1, 255);
		CHECK(w.objects[me].type == 0x19F && w.objects[me].quantity == 10 && w.actors.hp[1] == av);
		CHECK(shipAt(w, g.x + 1, g.y) < 0 && shipAt(w, g.x - 1, g.y) < 0 && shipAt(w, g.x, g.y - 1) < 0 && shipAt(w, g.x, g.y + 1) < 0);
	}
	// out at sea: using one's own vehicle ("U", Enter) says "Only next to land."; a skiff boards a ship and is stowed in it, and is launched from it again away from land
	{
		World w;
		w.load("u6/game");
		Game g(w);
		int ox = -1, oy = -1;
		for (int cy = 600; cy < 1000 && ox < 0; cy += 4)
			for (int cx = 8; cx < 1000 && ox < 0; cx += 4) {
				bool sea = true;
				for (int dy = -4; dy <= 4 && sea; ++dy)
					for (int dx = -4; dx <= 4 && sea; ++dx)
						sea = !g.canWalk(cx + dx, cy + dy, 0);
				if (sea) {
					ox = cx;
					oy = cy;
				}
			}
		CHECK(ox >= 0);
		std::printf("sea at %d,%d\n", ox, oy);
		if (ox >= 0) {
			auto make = [&](int type, int frame, int quality, int x, int y) {
				World::Obj o;
				o.status = 0;
				o.x = (uint16_t)x;
				o.y = (uint16_t)y;
				o.z = 0;
				o.type = (uint16_t)type;
				o.frame = (uint8_t)frame;
				o.quantity = 1;
				o.quality = (uint8_t)quality;
				o.actor = -1;
				o.parent = -1;
				w.objects.push_back(o);
				w.addToMap((int)w.objects.size() - 1);
				return (int)w.objects.size() - 1;
			};
			// the party on foot (the Avatar alone) beside a skiff
			g.x = ox;
			g.y = oy;
			w.moveObject(w.actorObject(1), ox, oy, 0);
			make(0x19E, 1, 0, ox + 1, oy);
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			CHECK(g.x == ox + 1 && w.objects[w.actorObject(1)].type == 0x19E);
			// away from land the skiff cannot be left
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_ENTER);
			CHECK(logText(g).find("Only next to land.") != std::string::npos);
			CHECK(w.objects[w.actorObject(1)].type == 0x19E && g.x == ox + 1);
			// the ship beside it: boarding it stows the skiff
			make(0x19C, 1, 0, ox + 2, oy - 1);
			make(0x19C, 9, 0, ox + 2, oy);
			make(0x19C, 17, 0, ox + 2, oy + 1);
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			CHECK(g.x == ox + 2 && w.objects[w.actorObject(1)].type == 0x19C);
			// another skiff cannot be boarded from the ship
			int skiff2 = make(0x19E, 1, 0, ox + 3, oy);
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			CHECK(logText(g).find("Not while aboard ship!") != std::string::npos && w.objects[w.actorObject(1)].type == 0x19C);
			w.deleteObject(skiff2);
			// out at sea the ship launches the stowed skiff and the party boards it: the ship stays behind
			g.handleKey('u');
			g.handleKey(KEY_ENTER);
			CHECK(w.objects[w.actorObject(1)].type == 0x19E && g.x == ox + 2);
			int ships = 0;
			for (size_t i = 0; i < w.objects.size(); ++i) {
				const World::Obj &o = w.objects[i];
				ships += !o.deleted && o.type == 0x19C && o.x == ox + 2 && o.actor < 0 && o.onMap();
			}
			CHECK(ships == 3);
			// and nothing is stowed any more: using the skiff on its own square says the same
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_ENTER);
			CHECK(logText(g).find("Only next to land.") != std::string::npos);
			// with land at its side the party leaves the skiff: it stays where it is, on the party's square
			w.moveObject(w.actorObject(1), 300, 310, 0);
			g.x = 300;
			g.y = 310;
			g.handleKey('u');
			g.handleKey(KEY_ENTER);
			CHECK(w.objects[w.actorObject(1)].type != 0x19E);
			int skiffs = 0;
			for (size_t i = 0; i < w.objects.size(); ++i) {
				const World::Obj &o = w.objects[i];
				skiffs += !o.deleted && o.type == 0x19E && o.x == 300 && o.y == 310 && o.actor < 0 && o.onMap();
			}
			CHECK(skiffs == 1 && g.x == 300 && g.y == 310);
		}
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
