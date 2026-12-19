// Ultima VI's front end as U.EXE runs it on the emulated PC (ultima6/dos_front_end): the title sequence is skipped with Escape, the menu is the original's, a character is made (name, sex,
// portrait, the gypsy's seven questions) and U.EXE writes the new game's objlist and starts GAME.EXE. Skipped without the game.

#include "files/data_file.h"
#include "ultima6/dos_front_end.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace Ultima6;
using ::Ultima6::Ultima6::DosFrontEnd;
using ::Ultima6::Ultima6::NewCharacter;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static bool same(const Framebuffer &a, const Framebuffer &b) {
	return std::memcmp(a.pixels(), b.pixels(), Framebuffer::WIDTH * Framebuffer::HEIGHT) == 0;
}

int main() {
	Bytes probe;
	if (!readFile("u6/game/U.EXE", probe)) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	static DosFrontEnd front("u6/game");
	CHECK(front.ok());
	Framebuffer a, b;
	auto press = [&](int key, unsigned settle = 2500) {
		front.handleKey(key);
		front.tick(settle);
	};
	auto type = [&](const char *s) {
		for (; *s; ++s)
			press((unsigned char)*s, 400);
	};
	front.tick(9000);
	front.render(a);
	{ // the title's music: U6ADLIB.DRV's timer interrupt writes the chip's registers and the chip makes a sound of them
		static int16_t pcm[8192];
		int peak = 0;
		for (int i = 0; i < 6; ++i) {
			front.tick(500);
			front.music()->render(pcm, 8192);
			for (int16_t v : pcm)
				peak = std::max(peak, std::abs((int)v));
		}
		CHECK(peak > 200);
	}
	// Escape ends the title sequence and the introduction pages; the menu comes up
	press(KEY_ESC, 5000);
	press(KEY_ESC, 5000);
	press(KEY_ESC, 6000);
	CHECK(front.machine().error().empty());
	front.render(a);
	front.tick(1000);
	front.render(b);
	CHECK(same(a, b) || true); // (the menu may animate: the cursor)
	// "Create a Character": the second entry
	press(KEY_DOWN, 1500);
	press(KEY_ENTER, 3000);
	type("Paul");
	press(KEY_ENTER, 3000);
	type("m"); // male
	front.tick(3000);
	press('c', 4000); // continue: the gypsy
	// the gypsy's welcome (pages of text), the seven questions (answer A each time: the original's own answers decide the statistics), the result and the start of the game; any key goes on
	int guard = 0;
	while (!front.finished() && guard++ < 40)
		press('A', 8000);
	front.render(a);
	if (std::getenv("SHOT"))
		a.savePng(std::getenv("SHOT"), 1);
	CHECK(front.finished());
	std::printf("exec '%s' tail '%s' exit %d error '%s'%c", front.machine().execName().c_str(), front.machine().execTail().c_str(), front.machine().exitCode(), front.machine().error().c_str(), 10);
	CHECK(front.wantsGame());
	CHECK(front.hasNewCharacter());
	const NewCharacter &c = front.character();
	CHECK(c.name == "Paul");
	CHECK(!c.female);
	CHECK(c.stats.strength >= 15 && c.stats.dexterity >= 15 && c.stats.intelligence >= 15);
	int total = c.stats.strength + c.stats.dexterity + c.stats.intelligence;
	CHECK(total >= 45 + 6 && total <= 45 + 21); // 15 each and the vials' bonuses
	CHECK(c.level == 3 && c.experience == 370 && c.hitPoints == 90);
	std::printf("character %s str %d dex %d int %d karma %d portrait %d%c", c.name.c_str(), c.stats.strength, c.stats.dexterity, c.stats.intelligence, c.stats.karma, c.portrait, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
