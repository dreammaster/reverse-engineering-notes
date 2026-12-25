// Sleeping (zu_ylem_effect, apply_tile_damage, use_potion): wake_sleeper, status 4, then body_for_dead lies the figure down in the body picture of its race (table ds:1A29);
// a blow wakes it into its own picture again. The X-ray potion shows the map through the walls (word_3DE38) and the view of it lights all of the raw terrain
// (skipped when the game data is absent).

#include "ultima6/session.h"
#include "ultima6/view.h"

#include <cstdio>
#include <string>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::ViewBuilder;
using ::Ultima6::Ultima6::ViewGrid;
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
	w.addActor(actor, 0x16F, 303, 310, 0); // a man (0x16F): the body picture 0x153 frame 0
	w.addActor(actor == 0xFF ? 0xFE : actor + 1, 0x172, 304, 310, 0); // a woman? 0x172: frame 1 of the body (0x553)
	int k = w.actorObject(actor);
	w.actors.hp[actor] = 40;
	w.actors.status[actor] &= ~0x70;
	CHECK(w.objects[k].type == 0x16F);
	g.fallAsleepForTest(actor);
	CHECK(w.actors.status[actor] & 0x04);
	CHECK(w.objects[k].type == 0x153);
	CHECK(w.objects[k].frame == 0);
	CHECK(w.actors.movementFlags[actor] & 8); // noticed
	// a blow wakes it
	g.hurtForTest(1, actor, 1);
	CHECK(!(w.actors.status[actor] & 0x04));
	CHECK(w.objects[k].type == 0x16F);
	// the second kind lies down in its own frame
	int actor2 = actor == 0xFF ? 0xFE : actor + 1;
	int k2 = w.actorObject(actor2);
	g.fallAsleepForTest(actor2);
	CHECK(w.objects[k2].type == 0x153 && w.objects[k2].frame == 1);
	// a type outside the table keeps its figure
	int actor3 = -1;
	for (int a = 0xE0; a < 0x100 && actor3 < 0; ++a)
		if (a != actor && a != actor2 && w.actorFree(a))
			actor3 = a;
	if (actor3 >= 0) {
		w.addActor(actor3, 0x1AE, 305, 310, 0);
		int k3 = w.actorObject(actor3);
		g.fallAsleepForTest(actor3);
		CHECK(w.actors.status[actor3] & 0x04);
		CHECK(w.objects[k3].type == 0x1AE);
	}
	// the all-seeing view: raw terrain, all of it lit
	ViewBuilder vb(w);
	ViewGrid view;
	vb.buildAll(300, 310, 0, view);
	bool ok = true;
	for (int r = 0; r < ViewGrid::CELLS; ++r)
		for (int c = 0; c < ViewGrid::CELLS; ++c)
			ok = ok && view.light[r][c] == 4 && !view.unseenBeside[r][c] && view.tile[r][c] == (w.map.tile(0, 295 + c, 305 + r));
	CHECK(ok);
	// the crystal ball hurts a dull user (sub_323F1: a roll of 1-30 below half of 45 less the intelligence) and shows the questions to a clever one
	int ball = w.addToInventory(1, 0x9B, 0, 1);
	CHECK(ball >= 0);
	w.actors.intelligence[1] = 1;
	w.actors.status[1] &= ~0x04;
	int hurt = 0, asked = 0;
	for (int i = 0; i < 40; ++i) {
		w.actors.hp[1] = 200;
		g.log.clear();
		g.useObjectForTest(ball);
		std::string text;
		for (const std::string &l : g.log)
			text += l;
		hurt += w.actors.hp[1] < 200;
		asked += text.find("Enter degrees") != std::string::npos;
		g.handleKey(27); // leaves the question (or does nothing)
	}
	CHECK(hurt > 10 && asked > 0 && hurt + asked >= 40);
	// no magic (byte_404B9, a timer): set at 0x14 it runs out with the minutes
	g.setNoMagicForTest(true);
	CHECK(g.noMagicForTest());
	g.advanceTime(10);
	CHECK(g.noMagicForTest());
	g.advanceTime(15);
	CHECK(!g.noMagicForTest());
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
