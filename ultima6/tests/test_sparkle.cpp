// The flash of a spell (sub_37940): the caster's outline dissolves in and out in colour 0x0C before the spell works, and what Heal is cast on flashes in colour 9.
#include "engine/framebuffer.h"
#include "ultima6/session.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

// how many pixels of a colour the Avatar's square (the middle of the view) has more than without the flash
static int count(const Framebuffer &f, int colour) {
	int n = 0;
	for (int y = 80; y < 96; ++y)
		for (int x = 80; x < 96; ++x)
			n += f.pixels()[y * Framebuffer::WIDTH + x] == colour;
	return n;
}

int main() {
	World *wp = new World;
	World &w = *wp;
	if (!w.load("u6/game")) {
		std::printf("skip u6 (no game data)\n");
		return 0;
	}
	Game g(w);
	const int avatar = w.actors.partyRoster[0];
	static Framebuffer base, shot;
	g.render(base);
	std::vector<int> light, blue;
	g.animationFrame = [&]() {
		g.render(shot);
		light.push_back(count(shot, 0x0C) - count(base, 0x0C));
		blue.push_back(count(shot, 9) - count(base, 9));
		if (light.size() == 8)
			if (const char *out = std::getenv("SHOTS"))
				shot.savePng((std::string(out) + "/sparkle.png").c_str(), 3);
	};
	const Magic::SpellInfo *heal = Magic::byIndex(6);
	CHECK(heal != nullptr, "Heal");
	if (heal)
		g.spellSpecialForTest(*heal, avatar, g.x, g.y, avatar);
	CHECK(light.size() >= 32, "two flashes (and the bolt)");
	if (light.size() >= 16) {
		CHECK(light[0] > 0 && light[7] > light[0], "the caster's outline comes in");
		CHECK(light[15] == 0, "and goes again");
		CHECK(blue.back() == 0 && blue[blue.size() - 9] > 0, "what is healed flashes in colour 9");
	}
	std::printf("%zu frames, %d pixels\n", light.size(), light.size() >= 8 ? light[7] : 0);
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
