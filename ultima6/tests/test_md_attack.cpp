// Martian Dreams' blows (Game::mdAttack: attack_with_weapon / ray_gun_setting, sub_18CDC): out of range, ammunition used up, the thrown stack's count, the ray gun's settings (skipped without the game data).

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

static int ready(World &w, int actor, int type, int quantity = 1) {
	int i = w.addToInventory(actor, type, 0, quantity);
	w.objects[i].status = (uint8_t)((w.objects[i].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
	w.objects[i].quantity = (uint8_t)quantity;
	return i;
}

int main() {
	static World w;
	w.game = GameId::MartianDreams;
	if (!w.load("md/game/MARTIAN")) {
		std::printf("skip (no game data)%c", 10);
		return 0;
	}
	w.objects.reserve(w.objects.size() + 256);
	Game g(w);
	const int me = w.actors.partyRoster[0];
	int px = g.x, py = g.y;
	int bx = -1, by = -1;
	for (int dy = -40; dy <= 40 && bx < 0; ++dy)
		for (int dx = -40; dx <= 40 && bx < 0; ++dx) {
			int x0 = px + dx, y0 = py + dy;
			std::vector<std::pair<int, int>> path;
			bool ok = w.boltPath(0, x0, y0, x0 + 5, y0, 8, path);
			for (int i = 0; i <= 5 && ok; ++i) {
				std::vector<int> here;
				w.objectsAt(x0 + i, y0, 0, here);
				ok = here.empty() && !(w.flags.flags1[w.map.tile(0, x0 + i, y0) & 0x7FF] & 2);
			}
			if (ok) {
				bx = x0;
				by = y0;
			}
		}
	CHECK(bx >= 0);
	if (bx < 0)
		return 1;
	for (int m = 1; m < w.actors.partySize; ++m)
		w.moveObject(w.actorObject(w.actors.partyRoster[m]), bx - 20, by - 20, 0);
	w.moveObject(w.actorObject(me), bx, by, 0);
	g.x = bx;
	g.y = by;
	g.z = 0;

	// out of range: bare hands reach one square
	CHECK(g.mdAttack(me, 0x19A, bx + 4, by) == 2);
	// the bow 0x30 wants arrows 0x40 only in the command; the gun 0x2F wants its cartridges 0x3F: without them nothing is done (1)
	int gun = ready(w, me, 0x2F);
	CHECK(g.mdAttack(me, 0x2F, bx + 3, by) == 1);
	int bolts = w.addToInventory(me, 0x3F, 0, 5);
	CHECK(g.mdAttack(me, 0x2F, bx + 3, by) == 0 && w.objects[bolts].quantity == 4);
	w.deleteObject(bolts);
	w.deleteObject(gun);
	// a thrown stack 0x81 loses one from its count with each throw and is out (1) at 0
	int stack = ready(w, me, 0x81, 2);
	int rcx = g.mdAttack(me, 0x81, bx + 2, by);
	CHECK(rcx == 0 && w.objects[stack].quantity == 1);
	CHECK(g.mdAttack(me, 0x81, bx + 2, by) == 0 && w.objects[stack].quantity == 0);
	CHECK(g.mdAttack(me, 0x81, bx + 2, by) == 1);
	w.deleteObject(stack);
	// the weapon 0x2D at setting 2 (the ray alone) takes a cartridge 0x3A and nothing else; with none it does nothing (1)
	int two = ready(w, me, 0x2D);
	w.objects[two].quality = 2;
	CHECK(g.mdAttack(me, 0x2D, bx + 3, by) == 1);
	int cart = w.addToInventory(me, 0x3A, 0, 3);
	CHECK(g.mdAttack(me, 0x2D, bx + 3, by) == 0 && w.objects[cart].quantity == 2);
	w.deleteObject(cart);
	w.deleteObject(two);
	// a ray gun 0xF0 at setting 2 spends four charges for the ray and needs them
	int ray = ready(w, me, 0xF0, 6);
	w.objects[ray].quality = 2;
	CHECK(g.mdAttack(me, 0xF0, bx + 3, by) == 0 && w.objects[ray].quantity == 2);
	CHECK(g.mdAttack(me, 0xF0, bx + 3, by) == 1);
	// the ray is a spray of twelve strands (ray_gun_fire): a thing that can be struck beside the line to the target is hit as well
	{
		w.objects[ray].quantity = 8;
		World::Obj o = w.objects[ray];
		o.status = 0;
		o.parent = -1;
		o.type = 0xB3;
		o.quality = 0;
		o.quantity = 200;
		o.x = (uint16_t)(bx + 2);
		o.y = (uint16_t)(by + 1);
		o.z = 0;
		w.objects.push_back(o);
		const int beside = (int)w.objects.size() - 1;
		w.addToMap(beside);
		CHECK(g.mdAttack(me, 0xF0, bx + 3, by) == 0);
		CHECK(w.objects[beside].quantity < 200);
	}

	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
