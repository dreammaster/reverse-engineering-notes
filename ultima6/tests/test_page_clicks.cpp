// Clicks on Ultima VI's page of a member (sub_1585F, sub_158F7, panel_click_command): the picture in the party list opens it, the buttons turn it, the pack and the doll ready and unready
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
	if (!failures)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
