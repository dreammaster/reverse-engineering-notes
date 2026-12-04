// The retreat worktypes (wt_combat_retreat, 2EEC2: 7, 9, 0x13, 0x9A): too far from the party the moves are gone, with a target near the creature steps away from it, and a retreating one (7)
// recovers a hit point one turn in four and goes back to its own worktype once it has a quarter of them (skipped when the game data is absent).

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
	// the Avatar alone on an open spot
	w.moveObject(w.actorObject(1), 300, 310, 0);
	g.x = 300;
	g.y = 310;
	g.z = 0;
	// more than 7 squares from the party: its moves are gone, its worktype stays
	{
		int far = g.makeCreatureAtForTest(0x15F, 312, 310, 0);
		CHECK(far >= 0);
		if (far >= 0) {
			w.actors.worktype[far] = 9;
			w.actors.moves[far] = 20;
			g.actForTest(far);
			CHECK(w.actors.moves[far] == 0 && w.actors.worktype[far] == 9);
		}
	}
	// three squares from the Avatar a retreating creature (7) steps away from it and mends: after enough turns it has its old worktype back
	{
		int c = g.makeCreatureAtForTest(0x15F, 303, 310, 0);
		CHECK(c >= 0);
		if (c >= 0) {
			int ck = w.actorObject(c);
			w.actors.status[c] = (uint8_t)((w.actors.status[c] & ~0x60) | 0x20); // a monster
			w.actors.worktype[c] = 7;
			w.actors.unknown12f1[c] = 8;
			w.actors.level[c] = 4; // 120 hit points at most
			w.actors.hp[c] = 1;
			int d0 = std::abs(w.objects[ck].x - 300);
			w.actors.moves[c] = 20;
			g.actForTest(c);
			CHECK(std::abs(w.objects[ck].x - 300) + std::abs(w.objects[ck].y - 310) > d0 || w.actors.moves[c] != 20);
			int turns = 0;
			while (w.actors.worktype[c] == 7 && turns < 2000) {
				w.moveObject(ck, 303, 310, 0); // (held where it is so that it stays near)
				w.actors.moves[c] = 20;
				g.actForTest(c);
				++turns;
			}
			CHECK(w.actors.worktype[c] == 8 && w.actors.hp[c] >= 30);
			CHECK(turns > 30 && turns < 2000); // 30 hit points at one in four of the turns
		}
	}
	// an immobile creature (worktype 0xE) on the monsters' side strikes a party member within four squares, found among sixteen random squares of the 9 x 9; it never moves
	{
		int c = g.makeCreatureAtForTest(0x15F, 302, 310, 0);
		CHECK(c >= 0);
		if (c >= 0) {
			int ck = w.actorObject(c);
			w.actors.status[c] = (uint8_t)((w.actors.status[c] & ~0x60) | 0x20);
			w.actors.worktype[c] = 0x0E;
			int hit = 0, swings = 0;
			int hp = w.actors.hp[1];
			for (int i = 0; i < 40 && w.actors.hp[1] > 0; ++i) {
				w.actors.moves[c] = 20;
				g.actForTest(c);
				hit += w.actors.hp[1] < hp;
				swings += (int8_t)w.actors.moves[c] == 10;
				hp = w.actors.hp[1];
			}
			CHECK(w.objects[ck].x == 302 && w.objects[ck].y == 310);
			CHECK(swings > 2 && swings < 20); // (each of its sixteen tries finds the Avatar one time in 81: about a fifth of the turns; its blows can miss)
			(void)hit;
			w.actors.hp[1] = 200;
			w.deleteObject(ck);
		}
	}
	// an unfriendly creature (0xB) near the party takes worktype 8 one time in eight, a friendly one (0xA) never does
	{
		int fights = 0, likes = 0;
		for (int i = 0; i < 400; ++i) {
			int c = g.makeCreatureAtForTest(0x15F, 302, 312, 0);
			if (c < 0)
				break;
			w.actors.status[c] = (uint8_t)((w.actors.status[c] & ~0x60) | 0x20);
			w.actors.worktype[c] = 0x0B;
			w.actors.moves[c] = 20;
			g.actForTest(c);
			fights += w.actors.worktype[c] == 8;
			w.actors.worktype[c] = 0x0A;
			w.actors.moves[c] = 20;
			for (int k = 0; k < 20; ++k)
				g.actForTest(c);
			likes += w.actors.worktype[c] == 8;
			w.deleteObject(w.actorObject(c));
		}
		CHECK(fights > 20 && fights < 90); // 400 / 8 = 50
		CHECK(likes == 0);
	}
	// a berserk creature (6) next to the Avatar strikes (10 moves) and pays five more at the end of its turn
	{
		int c = g.makeCreatureAtForTest(0x15F, 301, 310, 0);
		CHECK(c >= 0);
		if (c >= 0) {
			w.actors.status[c] = (uint8_t)((w.actors.status[c] & ~0x60) | 0x20);
			w.actors.worktype[c] = 6;
			w.actors.moves[c] = 40;
			g.actForTest(c);
			CHECK((int8_t)w.actors.moves[c] == 25);
			w.deleteObject(w.actorObject(c));
		}
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
