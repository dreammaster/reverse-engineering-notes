// Ultima VI's fidgets of the creatures near the party (animate_tiles): a rabbit-like 0x187 may turn into 0x181 and back, the animals keep to their group of four frames, a 0x16A keeps to the
// frames 3, 7 and 11 of its group of twelve (skipped without the game data).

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

int main() {
	static World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	w.objects.reserve(w.objects.size() + 64);
	int px, py, pz;
	w.avatarPosition(px, py, pz);
	Game g(w);
	int bird = g.makeCreatureAtForTest(0x17F, px + 2, py + 1, pz), cat = g.makeCreatureAtForTest(0x16A, px - 2, py + 1, pz), rabbit = g.makeCreatureAtForTest(0x187, px, py + 3, pz);
	CHECK(bird > 0 && cat > 0 && rabbit > 0);
	if (bird <= 0 || cat <= 0 || rabbit <= 0)
		return 1;
	int kb = w.actorObject(bird), kc = w.actorObject(cat), kr = w.actorObject(rabbit);
	w.objects[kb].frame = 4;
	w.objects[kc].frame = 3;
	w.objects[kr].frame = 0;
	w.actors.worktype[rabbit] = 0x94;
	int changedBird = 0, morphed = 0;
	for (int i = 0; i < 4000; ++i) {
		int before = w.objects[kb].frame;
		g.animate();
		changedBird += w.objects[kb].frame != before;
		CHECK(w.objects[kb].type == 0x17F && (w.objects[kb].frame >> 2) == 1);
		CHECK(w.objects[kc].type == 0x16A && (w.objects[kc].frame == 3 || w.objects[kc].frame == 7 || w.objects[kc].frame == 11));
		morphed += w.objects[kr].type != 0x187;
		CHECK(w.objects[kr].type == 0x187 || w.objects[kr].type == 0x181);
	}
	CHECK(changedBird > 100);
	CHECK(morphed > 0);
	std::printf("%s: %d failures\n", __FILE__, failures);
	return failures ? 1 : 0;
}
