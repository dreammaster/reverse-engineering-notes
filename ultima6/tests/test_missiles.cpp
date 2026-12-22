// A shot of Ultima VI as it is seen: the arrow of a bow flies over the map while the attack is made (the frames of fly_missile; test_u6_original_flight checks them against the original's own).
#include "engine/framebuffer.h"
#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

int main() {
	static World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	const int avatar = w.actors.partyRoster[0];
	std::vector<int> held;
	w.inventory(avatar, held, false);
	for (int i : held)
		if (w.objects[i].location() == ObjRecord::READIED)
			w.objects[i].status = (uint8_t)((w.objects[i].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
	const int bow = w.addToInventory(avatar, 0x29, 0, 1);
	w.objects[bow].status = (uint8_t)((w.objects[bow].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
	const int arrows = w.addToInventory(avatar, 0x37, 0, 10);
	w.objects[arrows].quantity = 10;

	static Framebuffer base, shot;
	g.render(base);
	std::vector<int> at;
	int frames = 0;
	g.animationFrame = [&]() {
		g.render(shot);
		int right = -1; // the furthest thing that differs in the Avatar's row, east of him
		for (int y = 82; y < 94; ++y)
			for (int x = 104; x < 168; ++x)
				if (shot.pixels()[y * Framebuffer::WIDTH + x] != base.pixels()[y * Framebuffer::WIDTH + x])
					right = std::max(right, x);
		at.push_back(right);
		if (const char *out = std::getenv("SHOTS"))
			shot.savePng((std::string(out) + std::to_string(frames) + ".png").c_str(), 1);
		++frames;
	};
	g.handleKey('A');
	for (int i = 0; i < 3; ++i)
		g.handleKey(KEY_RIGHT);
	g.handleKey(KEY_ENTER);
	// three squares in steps of four pixels
	CHECK(frames >= 12, "the arrow is shown on its way");
	for (size_t i = 3; i < 12 && i < at.size(); ++i)
		CHECK(at[i] > at[i - 1], "each frame has it further east");
	CHECK(w.quantityOf(w.objects[arrows]) == 9, "an arrow is spent on empty ground too");
	if (failures)
		for (const std::string &l : g.log)
			std::printf("  log: %s\n", l.c_str());
	std::printf("%d frames, %d failures\n", frames, failures);
	return failures ? 1 : 0;
}
