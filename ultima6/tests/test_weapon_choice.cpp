// The weapon a fighter chooses (sub_2DC33: the best that reaches as far as the target, a spell charge now and then) and perform_attack for the people who act by themselves
// (a bow wants an arrow, a spell charge casts its spell; skipped when the game data is absent).

#include "ultima6/session.h"

#include <cstdio>
#include <cstdlib>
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

static int give(World &w, int actor, int type, int quality, int quantity, bool readied) {
	int i = w.addToInventory(actor, type, quality, quantity);
	if (readied && i >= 0)
		w.objects[i].status = (uint8_t)((w.objects[i].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
	return i;
}

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	// an open lane: five squares in a row that a bolt crosses from end to end
	int lx = -1, ly = -1;
	for (int y = 300; y < 340 && lx < 0; ++y)
		for (int x = 300; x < 340 && lx < 0; x += 1) {
			std::vector<std::pair<int, int>> sq;
			bool open = true;
			for (int d = 0; d <= 4 && open; ++d)
				open = g.canWalk(x + d, y, 0);
			if (open && w.boltPath(0, x + 4, y, x, y, 9, sq) && w.boltPath(0, x, y, x + 4, y, 9, sq))
				lx = x, ly = y;
		}
	CHECK(lx >= 0);
	if (lx < 0)
		return 1;
	w.moveObject(w.actorObject(1), lx, ly, 0);
	g.x = lx;
	g.y = ly;
	g.z = 0;
	w.actors.hp[1] = 200;
	// an archer with a dagger and a bow: next to the Avatar the dagger (the bow's reach is more, but the dagger does...) and far from it the bow, which alone reaches that far
	int c = g.makeCreatureAtForTest(0x178, lx + 4, ly, 0);
	CHECK(c >= 0);
	if (c >= 0) {
		w.actors.status[c] = (uint8_t)((w.actors.status[c] & ~0x60) | 0x20); // a monster
		w.actors.worktype[c] = 8;
		// whatever it carried is taken away
		std::vector<int> inv;
		w.inventory(c, inv, false);
		for (int i : inv)
			w.deleteObject(i);
		int sword = give(w, c, 0x27, 0, 1, true); // 15 damage, reach 1
		int bow = give(w, c, 0x29, 0, 1, true);   // 10 damage, reach far
		CHECK(sword >= 0 && bow >= 0);
		// four squares off: only the bow reaches
		CHECK(g.chooseWeaponForTest(c, 1) == bow);
		// next to the target both reach and the sword does more
		w.moveObject(w.actorObject(c), lx + 1, ly, 0);
		CHECK(g.chooseWeaponForTest(c, 1) == sword);
		// a bow without arrows does nothing; with arrows it uses one
		w.moveObject(w.actorObject(c), lx + 4, ly, 0);
		int hp = w.actors.hp[1];
		for (int i = 0; i < 30; ++i)
			g.performAttackForTest(c, 1, bow);
		CHECK(w.actors.hp[1] == hp);
		int arrows = give(w, c, 0x37, 0, 40, false);
		CHECK(arrows >= 0);
		for (int i = 0; i < 30; ++i)
			g.performAttackForTest(c, 1, bow);
		CHECK(w.actors.hp[1] < hp);
		w.moveObject(w.actorObject(c), lx + 4, ly, 0);

		// a spell charge (Harm, index 5) in the hands is chosen one time in four, and the spell hurts the target
		int charge = give(w, c, 0x150, 5, 1, true);
		CHECK(charge >= 0);
		int chosen = 0, n = 800;
		for (int i = 0; i < n; ++i)
			chosen += g.chooseWeaponForTest(c, 1) == charge;
		CHECK(chosen > n / 4 - 80 && chosen < n / 4 + 80);
		// not while the storm cloak is worn
		g.setNoMagicForTest(true);
		int chosenNoMagic = 0;
		for (int i = 0; i < n; ++i)
			chosenNoMagic += g.chooseWeaponForTest(c, 1) == charge;
		CHECK(chosenNoMagic == 0);
		g.setNoMagicForTest(false);
		w.actors.hp[1] = 200;
		hp = w.actors.hp[1];
		for (int i = 0; i < 60 && w.actors.hp[1] == hp; ++i)
			g.performAttackForTest(c, 1, charge);
		CHECK(w.actors.hp[1] < hp);
		// a shot from next to the one who struck the shooter is stopped (find_interferer), unless time is stopped and that one is not immune to it
		w.moveObject(w.actorObject(c), lx + 1, ly, 0);
		w.actors.unknown18f1[c] = 1;
		w.actors.hp[1] = 200;
		hp = w.actors.hp[1];
		for (int i = 0; i < 40; ++i)
			g.performAttackForTest(c, 1, bow);
		CHECK(w.actors.hp[1] == hp);
		give(w, c, 0x37, 0, 60, false);
		w.actors.status[1] &= 0x7F; // (not immune to the stopped time)
		g.setTimeStopForTest(5);
		for (int i = 0; i < 40; ++i)
			g.performAttackForTest(c, 1, bow);
		CHECK(w.actors.hp[1] < hp);
		g.setTimeStopForTest(0);
		// the Avatar's own blow turns it to the target and keeps the facing in its movement flags (perform_attack 2D293)
		w.actors.hp[c] = 200;
		w.actors.movementFlags[1] = (uint8_t)(w.actors.movementFlags[1] & 0xF8);
		g.handleKey('A');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_ENTER);
		CHECK((w.actors.movementFlags[1] & 7) == 2);
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
