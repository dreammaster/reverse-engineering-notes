// Wine, mead and ale (use_drink 344FF): "You drink it.", one is used up and the drunkenness (byte_404C0) goes up, an hour lowers it; above 3 a step may stagger ("Hic!")
// (skipped when the game data is absent).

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
	int wine = w.addToInventory(1, 0x73, 0, 6);
	CHECK(wine >= 0 && g.drunkForTest() == 0);
	g.log.clear();
	g.useObjectForTest(wine);
	CHECK(logText(g).find("You drink it.") != std::string::npos);
	CHECK(g.drunkForTest() == 1);
	CHECK(w.objects[wine].deleted || w.quantityOf(w.objects[wine]) == 5);
	// sober: no staggering
	g.log.clear();
	for (int i = 0; i < 30; ++i)
		g.step(2);
	CHECK(logText(g).find("Hic!") == std::string::npos);
	// drunk (more than 3): about half the steps stagger
	g.setDrunkForTest(4);
	g.log.clear();
	int hic = 0;
	for (int i = 0; i < 200; ++i) {
		size_t before = logText(g).find("Hic!") == std::string::npos ? 0 : 1;
		(void)before;
		g.step(i & 1 ? 2 : 6);
	}
	std::string text = logText(g);
	for (size_t p = text.find("Hic!"); p != std::string::npos; p = text.find("Hic!", p + 1))
		++hic;
	CHECK(hic > 60 && hic < 140);
	// an hour sobers one
	g.setDrunkForTest(5);
	for (int i = 0; i < 60; ++i)
		g.advanceTime(1);
	CHECK(g.drunkForTest() == 4);
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
