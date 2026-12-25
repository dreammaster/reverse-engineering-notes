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
	// "Move-" of a thing on a page waits at "To ": the member of the digit takes it, the holder is told "yourself."
	const int first = w.actors.partyRoster[0];
	w.actors.strength[first] = 30;
	const int bag = w.addToInventory(second, 0x63, 0, 1);
	const int inside = w.addToInventory(second, 0x5A, 0, 1);
	w.objects[inside].status = (uint8_t)((w.objects[inside].status & ~::Ultima6::ObjRecord::LOCATION_MASK) | ::Ultima6::ObjRecord::IN_CONTAINER);
	w.objects[inside].parent = bag;
	const int cellX = 0xF8 + 8, cellY = 0x28; // the first place of the pack: the bag, which came last
	g.handleKey(Ultima6::KEY_F1 + 1);
	g.log.clear();
	g.handleKey('M');
	click(g, cellX, cellY);
	CHECK(text(g).find("To ") != std::string::npos, "Move waits for who takes it");
	g.handleKey('2');
	CHECK(text(g).find("yourself.") != std::string::npos, "the holder himself");
	g.handleKey('M');
	click(g, cellX, cellY);
	g.log.clear();
	g.handleKey('1');
	std::vector<int> mine;
	w.inventory(first, mine, false);
	CHECK(w.objects[bag].parent == first && !mine.empty() && mine.front() == bag, "the bag heads the first member's pack");
	// a bag of a page opens with a click, the picture in the corner leads out again
	g.handleKey(Ultima6::KEY_F1);
	click(g, cellX, cellY);
	CHECK(g.holderForTest() == bag, "the bag opens");
	click(g, 0x118, 0x18);
	CHECK(g.holderForTest() == -1, "and closes");
	// Drop's choice: the stats and the list may be looked at, '*' on the list gives up
	g.handleKey('D');
	g.handleKey('/');
	g.log.clear();
	g.handleKey('*');
	CHECK(text(g).find("what?") != std::string::npos, "'*' on the list during Drop");
	// Tab takes Drop's cross to the map: a square is nothing to drop
	g.handleKey('D');
	g.handleKey('\t');
	g.log.clear();
	g.handleKey(Ultima6::KEY_ENTER);
	CHECK(text(g).find("nothing") != std::string::npos, "Drop-nothing");
	// Tab's cross on the map: Enter is no command there
	g.handleKey('/');
	g.handleKey('\t');
	g.log.clear();
	g.handleKey(Ultima6::KEY_ENTER);
	CHECK(text(g).find("what?") != std::string::npos, "Enter of Tab's cross on the map");
	// an icon clicked starts its command without a cross: a key gives up
	const int square = 8 + 5 * 16 + 8;
	g.log.clear();
	click(g, 64, 184); // Look
	g.handleKey(Ultima6::KEY_LEFT);
	CHECK(text(g).find("what?") != std::string::npos, "a key after an icon's Look");
	// a second Escape gives up at the keyboard cursor too
	g.handleKey('L');
	g.handleKey(Ultima6::KEY_ESC);
	g.log.clear();
	g.handleKey(Ultima6::KEY_ESC);
	CHECK(text(g).find("what?") != std::string::npos, "Escape twice");
	// Alt and a letter selects an icon, a right click on the map runs it there
	g.handleKey(Ultima6::KEY_ALT + 'L');
	g.log.clear();
	g.handleKey(g.mouseKey(square, square, true));
	CHECK(text(g).find("Thou dost see ") != std::string::npos, "the selected Look at the square");
	g.handleKey(' ');
	// a right click on an icon selects it too; the Tab cursor's Enter runs it
	g.handleKey(g.mouseKey(16, 184, true)); // Attack
	g.handleKey('\t');
	g.log.clear();
	g.handleKey(Ultima6::KEY_ENTER);
	CHECK(text(g).find("Attack") != std::string::npos || text(g).find("Not in combat mode!") != std::string::npos, "the selected Attack from the Tab cursor");
	g.handleKey(' ');
	g.handleKey(' ');
	// the fight's button
	g.log.clear();
	click(g, 160, 184);
	CHECK(text(g).find("combat!") != std::string::npos, "the fight's button");
	// a click on the map away from the middle is a step that a held button repeats; a click that answers a command is not
	{
		const int south = g.mouseKey(88, 150, false);
		CHECK(g.mouseWalk(south), "a walking click");
		g.handleKey(south);
		g.handleKey('L');
		const int chosen = g.mouseKey(88, 150, false);
		CHECK(!g.mouseWalk(chosen), "a click for Look is no walk");
		g.handleKey(chosen);
		g.handleKey(' ');
	}
	// Martian Dreams and Savage Empire: the page stays beside the game, a waiting command aims at it, "Move-" asks for its target with the cursor and "Drop-" has four rows of pack above the buttons
	for (const bool md : {true, false}) {
		static World worlds[2];
		World &s = worlds[md];
		s.game = md ? ::Ultima6::GameId::MartianDreams : ::Ultima6::GameId::SavageEmpire;
		if (!s.load(md ? "md/game/MARTIAN" : "se/game/SAVAGE"))
			continue;
		Game h(s);
		const int leader = s.actors.partyRoster[0];
		s.actors.strength[leader] = 30;
		std::vector<int> had;
		s.inventory(leader, had, false);
		for (int i : had)
			s.deleteObject(i);
		s.addToInventory(leader, 0x62, 0, 1);
		const int packX = 0xF8 + 8, packY = 0x28, emptyX = 0xF8 + 3 * 16 + 8, emptyY = 0x50 + 8;
		h.handleKey('L');
		h.handleKey(Ultima6::KEY_F1);
		h.log.clear();
		click(h, emptyX, emptyY);
		CHECK(text(h).find(md ? "You see nothing!" : "You see nothing.") != std::string::npos, "look at an empty place of a spin-off's page");
		h.handleKey('M');
		h.log.clear();
		click(h, packX, packY);
		CHECK(text(h).find(md ? "Where? " : "To ") != std::string::npos, "Move asks for its target");
		h.handleKey(Ultima6::KEY_ESC); // the cross goes
		h.handleKey(Ultima6::KEY_ESC);
		CHECK(text(h).find(md ? "Nobody." : "nobody.") != std::string::npos, "nobody takes it");
		h.handleKey('M');
		click(h, packX, packY);
		h.log.clear();
		h.handleKey('1');
		CHECK(text(h).find(md ? "Yourself" : "yourself.") != std::string::npos, "the holder himself");
		h.handleKey('D');
		h.log.clear();
		for (int i = 0; i < 4; ++i)
			h.handleKey(Ultima6::KEY_DOWN);
		h.handleKey(Ultima6::KEY_ENTER); // the button under the cross (the next member): the choice goes on
		CHECK(text(h).find("nothing") == std::string::npos, "a button pressed during Drop");
		h.handleKey(Ultima6::KEY_UP);
		h.handleKey(Ultima6::KEY_ENTER); // an empty place
		CHECK(text(h).find("nothing!") != std::string::npos, "Drop-nothing!");
	}
	if (!failures)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
