// The spellbook's page of cmd_cast (sub_213E1, sub_21833, sub_16016, the page keys of sub_16399): which spells are on it, the page arrows, the marker, typing the letters of a spell
// (skipped when the game data is absent).

#include "ultima6/magic.h"
#include "ultima6/session.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::Magic;
using ::Ultima6::Ultima6::World;

static int failures = 0;

#define CHECK(cond, what)                                                        \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what);          \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static std::string text(const Game &g) {
	std::string all;
	for (const std::string &l : g.log)
		all += l;
	return all;
}

// a readied book in the Avatar's hands with spells of the given qualities (255 = every spell)
static int giveBook(World &w, const std::vector<int> &spells) {
	int book = w.addToInventory(1, 57, 0, 1);
	w.objects[book].status = (uint8_t)((w.objects[book].status & ~0x18) | 0x18);
	for (int q : spells) {
		World::Obj spell = w.objects[book];
		spell.type = 58;
		spell.quality = (uint8_t)q;
		spell.status = 0x08;
		spell.parent = book;
		spell.actor = -1;
		w.objects.push_back(spell);
	}
	return book;
}

static void reagents(World &w) {
	for (int t = 65; t <= 72; ++t)
		w.addToInventory(1, t, 0, 5);
}

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip\n");
		return 0;
	}
	// the spells of one circle fill a page of eight, the rest (the book has ten to a circle) is the next page; the arrows turn it
	{
		World w1;
		w1.load("u6/game");
		Game g(w1);
		int book = giveBook(w1, {255});
		reagents(w1);
		w1.actors.level[1] = 8;
		w1.actors.unknown13f1[1] = 99;
		g.handleKey('c');
		const Magic::BookView &v = g.bookViewForTest();
		CHECK(v.book[0] == book && v.book[1] == -1, "the readied book");
		for (int c = 0; c < 8; ++c)
			CHECK(v.masks[c] == 0x3FF, "a book with every spell holds ten to a circle");
		CHECK(v.rows == 8 && v.slots[0] == 0 && v.slots[7] == 7, "the first page: eight spells of the first circle");
		CHECK(v.flags[2] == 2 && v.flags[1] == 255 && v.flags[0] == 255 && v.flags[3] == 1, "on: a page of the same circle, the next circle after it; no going back");
		CHECK(v.selected == 0 && (v.counts[0] & 0x80), "the first spell is chosen");
		CHECK((v.counts[0] & 0x7F) == 5, "Create Food: five of the scarcest reagent");
		g.handleKey(KEY_LEFT);
		CHECK(v.skip == 0, "nowhere to turn back to");
		g.handleKey(KEY_UP);
		CHECK(v.selected == 0, "the marker does not go above the page");
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_DOWN);
		CHECK(v.selected == 2 && !(v.counts[0] & 0x80) && (v.counts[2] & 0x80), "down moves the marker");
		for (int i = 0; i < 10; ++i)
			g.handleKey(KEY_DOWN);
		CHECK(v.selected == 7, "the marker stops at the foot of the page");
		g.handleKey(KEY_RIGHT);
		CHECK(v.skip == 8 && v.rows == 2 && v.slots[0] == 8 && v.slots[1] == 9, "the second page of the circle");
		CHECK(v.selected == 8 && (v.counts[0] & 0x80), "turning the page chooses its first spell");
		CHECK(v.flags[1] == 2 && v.flags[2] == 1 && v.flags[3] == 1, "back a page; on to the next circle");
		g.handleKey(KEY_RIGHT);
		CHECK(v.skip == 10 && v.rows == 8 && v.slots[0] == 16 && v.firstCircle == 1, "the next circle starts a page");
		CHECK(v.flags[1] == 1 && v.flags[0] == 0, "back to the circle before");
		g.handleKey(KEY_LEFT);
		CHECK(v.skip == 8 && v.rows == 2 && v.slots[0] == 8, "back to the last page of the circle before");
		// the chosen spell is kept in the book
		CHECK(w1.objects[book].quality == 8, "the book remembers the spell");
		g.handleKey(KEY_ESC);
		CHECK(text(g).find("Cast-nothing\n") != std::string::npos, "Escape: nothing");
	}
	// a book holding single spells: only those are on the page, and a spell that is not there cannot be typed
	{
		World w2;
		w2.load("u6/game");
		Game g(w2);
		int book = giveBook(w2, {6, 5, 17});
		reagents(w2);
		w2.actors.level[1] = 8;
		w2.actors.unknown13f1[1] = 99;
		g.handleKey('c');
		const Magic::BookView &v = g.bookViewForTest();
		CHECK(v.rows == 2 && v.slots[0] == 5 && v.slots[1] == 6 && v.firstCircle == 0, "Harm and Heal on the first page");
		CHECK(v.masks[1] == 2, "and one spell of the second circle");
		CHECK(v.selected == 6 && w2.objects[book].quality == 6, "an unchosen book chooses the first spell it holds (Heal, the first of its children)");
		CHECK(v.flags[2] == 1 && v.flags[3] == 1, "the second circle follows");
		g.handleKey('z');
		g.handleKey('z');
		g.handleKey(KEY_ENTER);
		std::string t = text(g);
		CHECK(t.find("Zu Zu \nThat spell is not in thy spellbook!\n\nnothing\n") != std::string::npos || t.find("Zu Zu") != std::string::npos, "typed letters show their syllables");
		CHECK(t.find("That spell is not in thy spellbook!") != std::string::npos && t.find("nothing\n") != std::string::npos, "an unknown word is refused");
		// Enter on the chosen spell
		w2.actors.hp[1] = 10;
		g.handleKey('c');
		CHECK(v.selected == 6, "the page opens at the chosen spell");
		g.handleKey(KEY_ENTER);
		t = text(g);
		CHECK(t.find("Heal\n\"In Mani\"") != std::string::npos, "the name and the words");
	}
	// the typed letters stand for the spell whatever their order; the name is shown in brackets
	{
		World w3;
		w3.load("u6/game");
		Game g(w3);
		giveBook(w3, {255});
		reagents(w3);
		w3.actors.level[1] = 8;
		w3.actors.unknown13f1[1] = 99;
		g.handleKey('c');
		g.handleKey('M');
		g.handleKey('i');
		g.handleKey('x');
		g.handleKey(KEY_BACKSPACE);
		g.handleKey(KEY_ENTER);
		std::string t = text(g);
		CHECK(t.find("(Heal)") != std::string::npos, "M and I are Heal");
		// the cost: a circle one spell takes a point of magic and one of each reagent
		CHECK(w3.actors.unknown13f1[1] <= 98, "the magic points are paid at once");
	}
	// Enchant (spell_enchant) shows the same page: Enter takes the chosen spell, Escape takes none
	for (int variant = 0; variant < 2; ++variant) {
		World w5;
		w5.load("u6/game");
		Game g(w5);
		giveBook(w5, {255});
		reagents(w5);
		w5.actors.level[1] = 8;
		w5.actors.unknown13f1[1] = 99;
		World::Obj staff;
		staff.status = 0;
		staff.x = (uint16_t)(g.x + 1);
		staff.y = (uint16_t)g.y;
		staff.z = 0;
		staff.type = 0x4E;
		staff.frame = 0;
		staff.quantity = 1;
		staff.quality = 0;
		staff.actor = -1;
		staff.parent = -1;
		w5.objects.push_back(staff);
		w5.addToMap((int)w5.objects.size() - 1);
		int staffIndex = (int)w5.objects.size() - 1;
		g.handleKey('c');
		for (char c : std::string("ioy"))
			g.handleKey(c);
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_ENTER);
		const Magic::BookView &v = g.bookViewForTest();
		CHECK(text(g).find("With: ") != std::string::npos && v.rows == 8, "the page is shown at With:");
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_DOWN);
		g.handleKey(variant ? KEY_ESC : KEY_ENTER);
		int charges = 0, which = -1;
		for (const World::Obj &o : w5.objects)
			if (!o.deleted && o.type == 0x150 && o.parent == staffIndex) {
				++charges;
				which = o.quality;
			}
		if (variant) {
			CHECK(charges == 0 && text(g).find("none\n") != std::string::npos, "Escape: none");
		} else {
			CHECK(charges == 1 && which == 99, "the page opens at Enchant, the spell cast last; two rows down is the spell that goes into the staff");
		}
	}
	// the page is drawn over the panel: the picture's pixels, the marker's glyph, the names
	{
		World w4;
		w4.load("u6/game");
		Game g(w4);
		giveBook(w4, {255});
		g.handleKey('c');
		static Framebuffer fb;
		g.render(fb);
		if (!w4.spellPage.pixels.empty())
			CHECK(fb.pixels()[6 * Framebuffer::WIDTH + 168] == w4.spellPage.pixels[0], "the picture of the book");
		bool marker = false;
		for (int y = 16; y < 24; ++y)
			for (int x = 176; x < 184; ++x)
				marker |= fb.pixels()[y * Framebuffer::WIDTH + x] == 0x48;
		CHECK(marker, "the marker beside the first spell");
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
