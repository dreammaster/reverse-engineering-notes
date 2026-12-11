// Equipment: the places things are worn (sub_1D766) and cmd_ready's rules (skipped when the game data is absent).

#include "ultima6/equipment.h"
#include "ultima6/session.h"
#include "ultima6/stats_view.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace Ultima6;
using ::Ultima6::Ultima6::Equipment;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;
using ::Ultima6::Ultima6::weightInStones;
using ::Ultima6::Ultima6::drawPackKey;
using ::Ultima6::Ultima6::drawPackQuantity;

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

int main() {
	CHECK(Equipment::slotClass(0x200) == 0, "helmet");
	CHECK(Equipment::slotClass(0x219) == 1, "neck");
	CHECK(Equipment::slotClass(0x210) == 4, "body");
	CHECK(Equipment::slotClass(0x21A) == 7, "feet");
	CHECK(Equipment::slotClass(0x228) == 8, "two-handed");
	CHECK(Equipment::slotClass(0x208) == 5, "shield");
	CHECK(Equipment::slotClass(0x220) == 2, "one-handed");
	CHECK(Equipment::slotClass(0x258) == 9, "arm");
	CHECK(Equipment::slotClass(0x100) == -1, "not wearable");

	// sub_1DF06: whole stones, rounded at five tenths, anything under one stone counts as one
	CHECK(weightInStones(0) == 0 && weightInStones(1) == 1 && weightInStones(9) == 1 && weightInStones(10) == 1, "under a stone");
	CHECK(weightInStones(14) == 1 && weightInStones(15) == 2 && weightInStones(24) == 2 && weightInStones(25) == 3, "rounding at five tenths");

	// sub_15371: the digits are 4 x 4 glyphs at rows 11-14 of the cell, the last digit at column 7, 9, 11 or 13 (a 7 is E4A4: three pixels, one, two, one)
	{
		static Framebuffer fb;
		drawPackQuantity(fb, 10, 20, 7);
		auto at = [&](int x, int y) { return fb.pixels()[(20 + y) * Framebuffer::WIDTH + 10 + x]; };
		CHECK(at(7, 11) == 0x48 && at(8, 11) == 0x48 && at(9, 11) == 0x48 && at(10, 11) == 0, "7: top row 1110");
		CHECK(at(7, 12) == 0 && at(8, 12) == 0x48 && at(9, 12) == 0 && at(10, 12) == 0, "7: second row 0100");
		CHECK(at(7, 13) == 0x48 && at(8, 13) == 0 && at(9, 13) == 0x48 && at(10, 13) == 0, "7: third row 1010");
		CHECK(at(7, 14) == 0 && at(8, 14) == 0x48 && at(9, 14) == 0 && at(10, 14) == 0 && at(7, 15) == 0, "7: fourth row 0100 and nothing below");
		static Framebuffer two;
		drawPackQuantity(two, 0, 0, 12);
		int ones = 0, tens = 0; // the 1 (4924: five pixels) at columns 4-7, the 2 (E7CE: eleven) at 9-12
		for (int y = 11; y < 15; ++y)
			for (int x = 0; x < 16; ++x)
				if (two.pixels()[y * Framebuffer::WIDTH + x])
					(x >= 9 ? ones : tens) += 1;
		CHECK(tens == 5 && ones == 11, "12 is a 1 then a 2");
		static Framebuffer big;
		drawPackQuantity(big, 0, 0, 10000);
		bool any = false;
		for (int i = 0; i < Framebuffer::WIDTH * 16; ++i)
			any |= big.pixels()[i] != 0;
		CHECK(!any, "no digits from 10000");
		static Framebuffer key;
		drawPackKey(key, 0, 0, 1);
		CHECK(key.pixels()[11 * Framebuffer::WIDTH + 7] == 0x48 && key.pixels()[11 * Framebuffer::WIDTH + 10] == 0x48 && key.pixels()[12 * Framebuffer::WIDTH + 7] == 0 && key.pixels()[12 * Framebuffer::WIDTH + 8] == 0x48, "key 1 is the glyph A (F7DA: 1111, 0111, ...)");
	}

	static World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return failures ? 1 : 0;
	}
	Game g(w);
	std::vector<int> inv;
	w.inventory(1, inv, true);
	for (int i : inv)
		w.deleteObject(i);
	// the types whose first tile is in a class
	auto typeOfTile = [&](int tile) {
		for (int t = 0; t < 0x200; ++t)
			if (w.baseTile.firstTile[t] == tile)
				return t;
		return -1;
	};
	int helmet = typeOfTile(0x200);
	CHECK(helmet >= 0, "a helmet type");
	if (helmet >= 0) {
		w.addToInventory(1, helmet, 0, 1);
		w.objects[w.addToInventory(1, helmet, 0, 1)].quantity = 1;
		g.log.clear();
		g.handleKey('i');
		g.handleKey(KEY_ENTER);
		CHECK(text(g).find("Ready-") != std::string::npos, "Ready-");
		Equipment::Slots s = Equipment::of(w, 1);
		CHECK(s.object[0] >= 0, "the helmet is on the head");
		g.log.clear();
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(text(g).find("No place to put!") != std::string::npos, "a second helmet has no place");
	}
	// a torch is readied one at a time: the stack loses one, a single torch is in the hand; unreadied it goes back into the stack (cmd_ready 1E7F1, cmd_unready 1EA1E)
	{
		int stack = w.addToInventory(1, 0x5A, 0, 3);
		CHECK(stack >= 0 && w.quantityOf(w.objects[stack]) == 3, "three torches");
		g.readyForTest(stack);
		int inHand = -1, left = 0;
		std::vector<int> items;
		w.inventory(1, items, false);
		for (int i : items) {
			if (w.objects[i].type != 0x5A || w.objects[i].deleted)
				continue;
			if (w.objects[i].location() == ObjRecord::READIED)
				inHand = i;
			else
				left += w.quantityOf(w.objects[i]);
		}
		CHECK(inHand >= 0 && w.quantityOf(w.objects[inHand]) == 1, "one torch in the hand");
		CHECK(left == 2, "two left in the pack");
		g.unreadyForTest(inHand);
		int total = 0, readied = 0;
		items.clear();
		w.inventory(1, items, false);
		for (int i : items)
			if (w.objects[i].type == 0x5A && !w.objects[i].deleted) {
				total += w.quantityOf(w.objects[i]);
				readied += w.objects[i].location() == ObjRecord::READIED;
			}
		CHECK(total == 3 && readied == 0, "all three back in the pack");
	}
	// a thing in the second hand stops a two-handed thing (cmd_ready 1E750: slot 5 is asked for); with the two-handed thing in hand a shield has no place either
	{
		int shieldType = typeOfTile(0x208), twoType = typeOfTile(0x228);
		CHECK(shieldType >= 0 && twoType >= 0, "a shield and a two-handed type");
		if (shieldType >= 0 && twoType >= 0) {
			int shield = w.addToInventory(1, shieldType, 0, 1), two = w.addToInventory(1, twoType, 0, 1);
			w.actors.strength[1] = 30;
			g.log.clear();
			g.readyForTest(shield);
			CHECK(w.objects[shield].location() == ObjRecord::READIED, "the shield is readied");
			g.log.clear();
			g.readyForTest(two);
			CHECK(text(g).find("No place to put!") != std::string::npos && w.objects[two].location() != ObjRecord::READIED, "no two-handed thing with a shield");
			g.unreadyForTest(shield);
			g.log.clear();
			g.readyForTest(two);
			CHECK(w.objects[two].location() == ObjRecord::READIED, "the two-handed thing alone");
			int shield2 = w.addToInventory(1, shieldType, 0, 1);
			if (shield2 == shield)
				shield2 = -1;
			g.log.clear();
			if (shield2 >= 0) {
				g.readyForTest(shield2);
				CHECK(text(g).find("No place to put!") != std::string::npos, "no shield with a two-handed thing");
			}
		}
	}
	// sub_1595D: Enter on a container of the pack opens it (the pack places show what lies in it, the weights count it), Escape goes back to the person, a locked chest stays shut
	{
		std::vector<int> mine;
		w.inventory(1, mine, true);
		for (int i : mine)
			w.deleteObject(i);
		int bag = w.addToInventory(1, 0x3E, 0, 1);
		int a = w.addToInventory(1, 0x5A, 0, 1); // a torch in the pack, then moved into the bag
		w.objects[a].status = (uint8_t)((w.objects[a].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER);
		w.objects[a].parent = bag;
		g.handleKey(KEY_ESC); // the inventory of the helmet test is still open
		g.log.clear();
		g.handleKey('i');
		CHECK(g.holderForTest() == -1 && g.packItemsForTest().size() == 1 && g.packItemsForTest()[0] == bag, "the pack holds only the bag");
		g.handleKey(KEY_ENTER);
		static Framebuffer fb;
		g.render(fb);
		CHECK(g.holderForTest() == bag && g.packItemsForTest().size() == 1 && g.packItemsForTest()[0] == a, "the bag is open and shows the torch");
		g.handleKey(KEY_ESC);
		g.render(fb);
		CHECK(g.holderForTest() == -1 && g.packItemsForTest()[0] == bag, "Escape goes back to the person");
		g.handleKey(KEY_ESC);
		CHECK(text(g).find("Ready-") == std::string::npos, "and the next Escape leaves the inventory");
	}
	// cmd_move 31C24: a thing of the pack moved into a container of the pack ("into "), and with the container open out of it again ("out of ", '0' being the open container); a thing that is no container is refused
	{
		std::vector<int> mine;
		w.inventory(1, mine, true);
		for (int i : mine)
			w.deleteObject(i);
		int bag = w.addToInventory(1, 0x63, 0, 1);
		int rope = w.addToInventory(1, 0x5A, 0, 1);
		static Framebuffer fb;
		g.handleKey(KEY_ESC);
		g.handleKey('i');
		g.render(fb);
		const std::vector<int> &items = g.packItemsForTest();
		CHECK(items.size() == 2, "a bag and a torch");
		int at = items.size() == 2 && items[1] == rope ? 1 : 0; // the torch is the one to move
		for (int n = 0; n < at; ++n)
			g.handleKey(KEY_RIGHT);
		g.log.clear();
		g.handleKey('m');
		g.handleKey(KEY_ENTER); // the torch itself: not a container
		CHECK(text(g).find("not a container") != std::string::npos && w.objects[rope].location() == ObjRecord::IN_INVENTORY, "a torch is no container");
		g.log.clear();
		g.handleKey('m');
		g.handleKey(KEY_LEFT);
		g.render(fb);
		g.handleKey(KEY_ENTER);
		CHECK(text(g).find("into") != std::string::npos && w.objects[rope].location() == ObjRecord::IN_CONTAINER && w.objects[rope].parent == bag, "the torch goes into the bag");
		g.handleKey(KEY_ENTER); // the bag opens
		g.render(fb);
		CHECK(g.holderForTest() == bag && g.packItemsForTest().size() == 1, "the bag shows the torch");
		g.log.clear();
		g.handleKey('m');
		g.handleKey('0');
		std::vector<int> back;
		w.inventory(1, back, false);
		int torches = 0;
		for (int i : back)
			torches += w.objects[i].type == 0x5A && w.objects[i].location() == ObjRecord::IN_INVENTORY;
		CHECK(text(g).find("out of") != std::string::npos && torches == 1, "and out of it again (a stack joins the pack as a new thing)");
	}
	// sub_1595D 15BC2: a chest of the pack that is shut (frame 1) and trapped goes off as it is opened and then opens; a locked one (frame 2) does not open
	{
		std::vector<int> mine;
		w.inventory(1, mine, true);
		for (int i : mine)
			w.deleteObject(i);
		int chest = w.addToInventory(1, 0x62, 0, 1);
		w.objects[chest].frame = 1;
		w.objects.push_back(w.objects[chest]);
		int trap = (int)w.objects.size() - 1;
		w.objects[trap].type = 0x151;
		w.objects[trap].quality = 0x16;
		w.objects[trap].frame = 0;
		w.objects[trap].status = (uint8_t)((w.objects[trap].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER);
		w.objects[trap].parent = chest;
		g.handleKey(KEY_ESC);
		g.handleKey('i');
		static Framebuffer fb;
		g.render(fb);
		g.log.clear();
		g.handleKey(KEY_ENTER);
		std::string said = text(g);
		CHECK(said.find("Acid!") != std::string::npos || said.find("Poison!") != std::string::npos || said.find("Bomb!") != std::string::npos || said.find("Gas!") != std::string::npos, "the trap goes off");
		CHECK(w.objects[trap].deleted && g.holderForTest() == chest, "the trap is used up and the chest is open");
		g.handleKey(KEY_ESC);
		w.objects[chest].frame = 2;
		g.render(fb);
		g.log.clear();
		g.handleKey(KEY_ENTER);
		CHECK(text(g).find("It's locked.") != std::string::npos && g.holderForTest() == -1, "a locked chest stays shut");
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
