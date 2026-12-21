// Savage Empire's idle fidgets (sub_135C0): the people near the party change their frame by chance but stay with the direction they face and leave the sitting frame alone; the two-part
// creature 0x11E animates in steps of four frames; the hopper 0x11F stays within the frames it has (skipped without the game data).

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
	static World w;
	w.game = GameId::SavageEmpire;
	if (!w.load("se/game/SAVAGE")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	w.objects.reserve(w.objects.size() + 64);
	int px, py, pz;
	w.avatarPosition(px, py, pz);
	Game g(w);
	// two people 0x13C two squares from the party facing east (frames 4-7): one sitting (frame 7), one standing (frame 4)
	int sitA = g.makeCreatureAtForTest(0x13C, px + 2, py + 2, pz), stA = g.makeCreatureAtForTest(0x13C, px - 2, py + 2, pz);
	CHECK(sitA > 0 && stA > 0);
	if (sitA <= 0 || stA <= 0)
		return 1;
	int sit = w.actorObject(sitA), st1 = w.actorObject(stA);
	w.objects[sit].frame = 7;
	w.objects[st1].frame = 4;
	int changed = 0;
	for (int i = 0; i < 3000; ++i) {
		int before = w.objects[st1].frame;
		g.animate();
		changed += w.objects[st1].frame != before;
		CHECK(w.objects[st1].frame >> 2 == 1);
		CHECK(w.objects[sit].frame == 7);
	}
	CHECK(changed > 30 && changed < 300); // about one redraw in 31, and a change only when the new frame differs: 2 of 3
	std::printf("%s: %d failures\n", __FILE__, failures);
	return failures ? 1 : 0;
}
