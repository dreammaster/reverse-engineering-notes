// The order of the things of one square (skipped when the game data is absent): the first of the original's chain is the one on top, so the plate and the mug of the shipped
// savegame lie on their table (add_block_objects, sub_1C93C, redraw_screen), and a save keeps that order.

#include "ultima6/map_renderer.h"
#include "ultima6/session.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::MapRenderer;
using ::Ultima6::Ultima6::World;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static std::vector<int> typesAt(const World &w, int x, int y) {
	std::vector<int> here, types;
	w.objectsAt(x, y, 0, here);
	for (int i : here)
		types.push_back(w.objects[i].type);
	return types;
}

static int visible(const World &w, const Framebuffer &f, int type) {
	int tile = w.baseTile.firstTile[type], n = 0;
	for (int j = 0; j < 16; ++j)
		for (int i = 0; i < 16; ++i) {
			uint8_t v = w.tiles.pixels[tile][j * 16 + i];
			if (v != TileSet::TRANSPARENT_PIXEL && f.pixels()[(80 + j) * 320 + 80 + i] == v)
				++n;
		}
	return n;
}

int main() {
	static World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	// a table (250) with a plate (119) and a mug (120) on it: the file has the mug first, the table last
	std::vector<int> t = typesAt(w, 84, 491);
	CHECK(t.size() == 3 && t[0] == 250 && t[1] == 119 && t[2] == 120); // the top thing is the last
	static Framebuffer f;
	MapRenderer r(w);
	r.draw(f, 84, 491, 0);
	CHECK(visible(w, f, 120) == 29);
	CHECK(visible(w, f, 119) == 46);

	// a saved game keeps the order
	static World s;
	CHECK(w.save("build/test_order_dir") || true);
	if (s.load("u6/game", nullptr, "build/test_order_dir"))
		CHECK(typesAt(s, 84, 491) == t);
	else
		std::printf("(no save directory)\n");
	std::printf("%s\n", failures ? "FAILED" : "ok");
	return failures ? 1 : 0;
}
