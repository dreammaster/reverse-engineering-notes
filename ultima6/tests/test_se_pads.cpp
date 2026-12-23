// sub_1983B: Savage Empire's teleporting pads. A step on a surface pad goes to the place its quality indexes; underground it goes to the other pad of the same quality.
#include "engine/framebuffer.h"
#include "ultima6/session.h"

#include <cstdio>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

// stand beside the pad at (px, py) and step onto it from whichever side lets the party
static bool stepOnto(Game &g, int px, int py, int pz) {
	static const int FROM[4][3] = {{-1, 0, KEY_RIGHT}, {1, 0, KEY_LEFT}, {0, -1, KEY_DOWN}, {0, 1, KEY_UP}};
	for (const auto &f : FROM) {
		g.gateTravel(px + f[0], py + f[1], pz);
		g.handleKey(f[2]);
		if (g.x != px + f[0] || g.y != py + f[1])
			return true;
	}
	return false;
}

int main() {
	static World w;
	w.game = GameId::SavageEmpire;
	if (!w.load("se/game/SAVAGE")) {
		std::printf("skip se (no game data)\n");
		return 0;
	}
	Game g(w);
	// the pad of quality 14 on the surface: the table's entry 14 is (183, 452)
	CHECK(stepOnto(g, 0x178, 0xAD, 0), "a step onto the surface pad");
	CHECK(g.x == 183 && g.y == 452 && g.z == 0, "it takes the party to the place its quality names");
	// the two pads of quality 1 on level 3
	CHECK(stepOnto(g, 0xC5, 0x37, 3), "a step onto the pad below");
	CHECK(g.x == 0xFF && g.y == 0x07 && g.z == 3, "it takes the party to the other pad");
	std::printf("%d,%d,%d\n%d failures\n", g.x, g.y, g.z, failures);
	return failures ? 1 : 0;
}
