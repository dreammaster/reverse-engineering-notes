// Clicks on Ultima VI's page of a member (sub_1585F, sub_158F7, panel_click_command): the picture in the party list opens it, the buttons turn it, the pack and the doll ready and unready;
// the keys of the panel (sub_16399) and the targets chosen with the mouse
#include "ultima6/session.h"
#include "ultima6/equipment.h"
#include <cstdio>

using namespace Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

static std::string text(Game &g) {
	std::string s;
	for (const std::string &l : g.log)
		s += l + "\n";
	return s;
}

static void click(Game &g, int x, int y) {
	const int k = g.mouseKey(x, y, false);
	if (k)
		g.handleKey(k);
}

int main() {
	static World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	const int second = w.actors.partyRoster[1];
	// the picture of the second member in the list opens his page: the next button leads on, the one before back
	click(g, 0xB8, 0x18 + 16 + 4);
	click(g, 0xE4, 0x60); // the next member
	click(g, 0xB4, 0x60); // the one before
	// the combat mode's button (not on the Avatar's page)
	const int before = w.actors.unknown12f1[second];
	click(g, 0xF4, 0x60);
	CHECK(w.actors.unknown12f1[second] == (before >= 8 || before < 1 ? 2 : before + 1), "the next combat mode");
	// a readied thing of the doll is put away by a click, and readied again from the pack
	const Equipment::Slots slots = Equipment::of(w, second);
	int place = -1;
	for (int k = 0; k < Equipment::SLOTS; ++k)
		if (slots.object[k] >= 0) {
			place = k;
			break;
		}
	CHECK(place >= 0, "the second member has something readied");
	if (place >= 0) {
		const int thing = slots.object[place];
		g.log.clear();
		click(g, Equipment::SLOT_X[place] + 8, Equipment::SLOT_Y[place] + 8);
		CHECK(text(g).find("Unready-") != std::string::npos, "unready");
		CHECK(w.objects[thing].location() != ::Ultima6::ObjRecord::READIED, "it is in the pack");
	}
	click(g, 0xC4, 0x60); // the list
	g.log.clear();
	g.handleKey(' ');
	CHECK(text(g).find("Pass!") != std::string::npos, "the page is left");
	// while a command waits the panel stays at work: the keys F1 to F8 open a member's page, and a thing or an empty place of it is the command's target
	g.handleKey('L');
	g.handleKey(Ultima6::KEY_F1 + 1);
	g.log.clear();
	click(g, 0xF8 + 3 * 16 + 4, 0x44); // an empty place of the pack
	CHECK(text(g).find("Thou dost see nothing.") != std::string::npos, "look at an empty place");
	g.handleKey('G');
	g.log.clear();
	click(g, 0xF8 + 3 * 16 + 4, 0x44);
	CHECK(text(g).find("nothing") != std::string::npos, "get from a page");
	g.handleKey('L');
	g.log.clear();
	g.handleKey(Ultima6::KEY_NONE); // (a click on nothing)
	CHECK(text(g).empty(), "a click on nothing leaves Look waiting");
	click(g, 0x118, 0x18); // the member's picture: his square
	CHECK(text(g).find("Thou dost see ") != std::string::npos, "look at the one of the page");
	g.handleKey(' ');
	// a click on the map chooses the square for Get
	g.handleKey('G');
	g.log.clear();
	click(g, 8 + 5 * 16 + 8, 8 + 5 * 16 + 8);
	CHECK(!text(g).empty() && text(g).find("what?") == std::string::npos, "get on the map by mouse");
	// '/' leads from a page back to the list, F9 is no key of the game
	g.handleKey('/');
	g.log.clear();
	g.handleKey(Ultima6::KEY_F1 + 8);
	CHECK(text(g).find("what?") != std::string::npos, "F9");
	if (!failures)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
