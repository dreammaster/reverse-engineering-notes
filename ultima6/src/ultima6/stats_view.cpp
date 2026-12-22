#include "ultima6/stats_view.h"
#include "ultima6/describe.h"
#include "ultima6/equipment.h"
#include "ultima6/ui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>

namespace Ultima6 {
namespace Ultima6 {

int ActorStats::maxHealth(const World &w, int actor) {
	if (w.game == GameId::MartianDreams) {
		// sub_1835E: the mechanical man (actor 6) has 0xF0; a member of the party twice the strength and 24 for each level (the others take it from a table of the creatures: APPROX(76) kept at 30 a level)
		if (actor == 6)
			return 0xF0;
		if (w.actors.status[actor] & 0x80) {
			int v = w.actors.strength[actor] * 2 + w.actors.level[actor] * 24;
			return v == 0 ? 1 : v > 255 ? 255 : v;
		}
	}
	if (w.game == GameId::SavageEmpire) { // max_hit_points (sub_2872A): twice the adjusted strength (3 less with the object status 0x40 and then 3 more with 0x80) and four for each level
		int st = w.actors.strength[actor], k = w.actorObject(actor), os = k >= 0 ? w.objects[k].status : 0;
		if (os & 0x40) {
			st = st - 3 < 1 ? 1 : st - 3;
			if (os & 0x80)
				st = st + 3 > 30 ? 30 : st + 3;
		}
		int v = st * 2 + w.actors.level[actor] * 4;
		return v == 0 ? 1 : v > 255 ? 255 : v;
	}
	int v = w.actors.level[actor] * 30;
	if (v == 0)
		v = 1;
	return v > 255 ? 255 : v;
}

int ActorStats::maxMagic(const World &w, int actor) {
	int intel = w.actors.intelligence[actor];
	switch (w.actors.objType(actor)) {
	case 0x19A:
		return intel * 2;
	case 0x17A:
		return intel;
	case 0x179:
	case 0x182:
		return intel / 2;
	default:
		return 0;
	}
}

// `member` is a place in the party's roster, or 100 + an actor's number to look at somebody else's things (the Pickpocket spell)
static int actorOfMember(const World &world, int member) {
	return member >= 100 ? member - 100 : world.actors.partyRoster[member];
}

bool isContainerType(int type) { // sub_2F712: the nine types of ds:1C00
	static const int HOLDERS[9] = {0x62, 0x63, 0x39, 0xBA, 0xBC, 0xBF, 0xC0, 0x153, 0x3E};
	for (int h : HOLDERS)
		if (type == h)
			return true;
	return false;
}

bool isPackContainer(const World &world, int idx) {
	// sub_1595D: the click on a thing of the pack opens it if sub_2F712 (the nine types of ds:1C00) knows it, but not the 0x39, which is readied or used like anything else
	static const int HOLDERS[9] = {0x62, 0x63, 0x39, 0xBA, 0xBC, 0xBF, 0xC0, 0x153, 0x3E};
	if (world.game != GameId::Ultima6 || idx < 0)
		return false;
	int type = world.objects[idx].type;
	for (int h : HOLDERS)
		if (type == h && type != 0x39)
			return true;
	return false;
}

void inventoryItems(const World &world, int member, std::vector<int> &items, int holder) {
	int actor = actorOfMember(world, member);
	Equipment::Slots slots = Equipment::of(world, actor);
	std::vector<int> inv;
	if (holder >= 0) { // sub_1DF45 lists the children of word_4BF59, the container that was opened, in the pack places; the doll keeps what the person has readied
		for (size_t i = 0; i < world.objects.size(); ++i)
			if (!world.objects[i].deleted && world.objects[i].location() == ObjRecord::IN_CONTAINER && world.objects[i].parent == holder)
				inv.push_back((int)i);
		world.newestFirst(inv);
	} else {
		world.inventory(actor, inv, false);
	}
	items.clear();
	for (int k = 0; k < Equipment::SLOTS; ++k)
		if (slots.object[k] >= 0)
			items.push_back(slots.object[k]);
	size_t equipped = items.size();
	for (int i : inv)
		if (world.objects[i].location() != ObjRecord::READIED)
			items.push_back(i);
	for (int i : inv)
		if (holder < 0 && world.objects[i].location() == ObjRecord::READIED && std::find(items.begin(), items.begin() + equipped, i) == items.begin() + equipped)
			items.push_back(i);
}

// The tile of a person's picture in the corner of the view: sub_19533 gives the frame of the direction 4 (south), for the people two frames a direction
static int dollTile(const World &world, int actor) {
	int type = world.actors.baseObjFrame[actor] & 0x3FF;
	if (!type) {
		int k = world.actorObject(actor);
		type = k >= 0 ? world.objects[k].type : 0;
	}
	int frame = (type >= 0x178 && type <= 0x183) || type == 0x199 || type == 0x19A ? 4 * 2 + 1 : 0;
	return world.baseTile.firstTile[type] + frame;
}

// sub_1DB44: the eight places of the doll, offset by (dx, dy)
static void drawDoll(Framebuffer &screen, const World &world, const Equipment::Slots &slots, int dx, int dy) {
	for (int k = 0; k < Equipment::SLOTS; ++k) {
		int x = Equipment::SLOT_X[k] + dx, y = Equipment::SLOT_Y[k] + dy;
		if (slots.object[k] >= 0) {
			const World::Obj &o = world.objects[slots.object[k]];
			Ui::drawTile(screen, world, 0x19B, x, y);
			Ui::drawTile(screen, world, world.baseTile.firstTile[o.type] + o.frame, x, y);
		} else {
			Ui::drawTile(screen, world, k == 5 && slots.twoHanded ? 0x185 : 0x19A, x, y);
		}
	}
}

// sub_2F969: what looking at a person shows: the portrait, and what the person has readied around it, then the name in the middle of row 10. With a portrait and equipment the portrait stands
// at (248, 24) and the doll is lowered by 8; with equipment alone the doll is lowered by 8 and moved 32 to the right; with a portrait alone it stands at (216, 24).
void drawActorView(Framebuffer &screen, const World &world, int actor, const std::string &name, const std::function<void()> &behind) {
	Ui::restorePaper(screen, world.paper, 176, 8, 136, 96);
	if (world.game == GameId::Ultima6)
		screen.fillRect(168, 6, 145, 98, 0x31); // as the member's page
	if (behind)
		behind();
	Equipment::Slots slots = Equipment::of(world, actor);
	bool equipped = false;
	for (int o : slots.object)
		equipped |= o >= 0;
	Bytes portrait;
	bool shown = world.portrait(actor, portrait);
	if (equipped && world.game == GameId::Ultima6) // sub_3973F: the figure in the middle of the doll
		for (int q = 0; q < 4; ++q)
			Ui::drawTile(screen, world, 0x170 + q, (shown ? 192 : 224) + (q & 1) * 16, 40 + (q >> 1) * 16);
	if (equipped && shown) {
		screen.blit(248, 24, &portrait[0], world.portraitW, world.portraitH, world.portraitW);
		drawDoll(screen, world, slots, 0, 8);
	} else if (equipped) {
		drawDoll(screen, world, slots, 32, 8);
	} else if (shown) {
		screen.blit(216, 24, &portrait[0], world.portraitW, world.portraitH, world.portraitW);
	}
	Ui::drawText(screen, world.font, 176 + (17 - (int)name.size()) / 2 * 8, 8 + 10 * 8, name, 0x48);
}

// sub_15250: a glyph 3 wide and 5 high of the table at ds:04E3 (digits 0-9, then the letters of the keys), the top left bit first, in the colour word_402A6 (0x48), at rows 11-15 of the 16 x 16 cell
static const uint16_t GLYPHS[26] = {0xF6DE, 0x4924, 0xE7CE, 0xE59E, 0xB792, 0xF39E, 0xF3DE, 0xE4A4, 0xF7DE, 0xF79E, 0xF7DA, 0xD75C, 0xF24E, 0xD6DC, 0xF34E,
									0xF348, 0xF2DE, 0xB7DA, 0xE92E, 0x24DE, 0xB75A, 0x924E, 0xBEDA, 0x03DA, 0x03DE, 0xF7C8};

static void packGlyph(Framebuffer &screen, int x, int y, int glyph, int gx) {
	if (glyph < 0 || glyph >= 26)
		return;
	unsigned bits = GLYPHS[glyph];
	for (int row = 0; row < 5; ++row)
		for (int col = 0; col < 3; ++col, bits = (bits << 1) & 0xFFFF)
			if (bits & 0x8000) {
				int px = x + gx + col, py = y + 11 + row;
				if (px >= 0 && px < Framebuffer::WIDTH && py >= 0 && py < Framebuffer::HEIGHT)
					screen.pixels()[py * Framebuffer::WIDTH + px] = 0x48;
			}
}

void drawPackQuantity(Framebuffer &screen, int x, int y, int quantity) {
	// sub_152BD: one to four digits (none from 10000), the last at the column the table at ds:0517 gives
	static const int COLUMNS[4][4] = {{7, 0, 0, 0}, {9, 4, 0, 0}, {11, 7, 3, 0}, {13, 9, 5, 1}};
	int digits = quantity < 10 ? 1 : quantity < 100 ? 2 : quantity < 1000 ? 3 : quantity < 10000 ? 4 : 0;
	for (int k = 0; k < digits; ++k, quantity /= 10)
		packGlyph(screen, x, y, quantity % 10, COLUMNS[digits - 1][k]);
}

void drawPackKey(Framebuffer &screen, int x, int y, int quality) {
	packGlyph(screen, x, y, quality + 9, 7); // sub_15371 for type 0x40: the letter of the key
}

// sub_1DF06: a weight in tenths of a stone as the whole stones shown: rounded at five tenths, but any weight under a stone counts as one
int weightInStones(int tenths) {
	int whole = tenths / 10, rest = tenths % 10;
	return whole ? whole + (rest >= 5) : whole + (rest != 0);
}

// adjusted_strength (Martian Dreams): the strength less 3 for a thing under the 0x40 mark and for a psychic, plus 3 under 0x80, kept within 1 and 30
static int mdAdjustedStrength(const World &world, int actor) {
	const ObjList &a = world.actors;
	const int k = world.actorObject(actor);
	const int flags = k >= 0 ? world.objects[k].status : 0;
	const size_t g = 0x3E + 2 * (size_t)actor;
	const bool psychic = actor <= 15 && g < a.globals.size() && (a.globals[g] & 15);
	return std::max(1, std::min(30, a.strength[actor] - ((flags & 0x40) ? 3 : 0) - (psychic ? 3 : 0) + ((flags & 0x80) ? 3 : 0)));
}

// The inventory page of Martian Dreams (sub_3195D, sub_318E9, sub_315A4, sub_31137, sub_1FA0B) and of Savage Empire (sub_1EFF8, sub_1ECD1, sub_1E93F, sub_39437, the same with its own tiles: the
// ring 0x189, the empty place 0x188, the second hand 0x187, the doll 0x190-0x19B, the buttons 0x183, 0x180, 0x181, 0x184, 0x16C-0x170, the panel 0x48 and no pillars): the panel (colour 0xDC) with its pillars, the name centred in row 0, the doll (four tiles
// 0x113-0x116 at (200, 32) and the shape of MDINV.LZC over them), the eight places of what is readied around it (a ring, tile 0x110, behind the thing; an empty place is tile 0x111 alone; the
// second hand holds 0x112 under a two-handed thing), the person's own picture (or the container that is open) at (272, 16), the pack of 16 places four across from (248, 32), "E:" and "I:" in
// rows 9 and 10 with what is readied and everything carried against the strength, and the row of buttons at y 102 ending with the command box (tiles 0x11C-0x11F, the name of the member's
// command over it). APPROX(122): the keyboard's cursor is a rectangle round the place; the psychic state of the page (word_4115A & 0x10) is not drawn
static void drawBackpackPage(Framebuffer &screen, const World &world, int member, int selected, std::vector<int> &items, int &scroll, int holder, const std::function<int(int)> &shown) {
	const int actor = actorOfMember(world, member);
	const ObjList &a = world.actors;
	const bool se = world.game == GameId::SavageEmpire;
	const int PANEL = se ? 0x48 : 0xDC;
	const int RING = se ? 0x189 : 0x110, EMPTY = se ? 0x188 : 0x111, TWO = se ? 0x187 : 0x112;
	for (int y = se ? 6 : 2; y <= (se ? 118 : 119); ++y)
		for (int x = se ? 183 : 184; x <= 311; ++x)
			screen.pixels()[y * Framebuffer::WIDTH + x] = (uint8_t)PANEL;
	if (!se) {
		Ui::drawTile(screen, world, 0x124, 0xB8, 0);
		Ui::drawTile(screen, world, 0x125, 0x128, 0);
	}
	const int h = world.font.height();
	auto put = [&](int col, int row, const std::string &s, int colour = 0) { Ui::drawText(screen, world.font, 184 + col * 8, 8 + row * h, s, colour); };
	const std::string name = (const char *)a.partyNames[std::max(0, std::min(member, (int)a.partySize - 1))];
	put((17 - (int)name.size()) / 2, 0, name);

	// the doll (sub_1FA0B)
	const int ak = world.actorObject(actor);
	int dollTiles = 0x113; // the four tiles behind the shape (Savage Empire: three sets, by who the person is: sub_39437)
	if (se)
		dollTiles = actor == 1 || actor == 4 || actor == 7 ? 0x194 : actor == 6 || actor == 0x25 || actor == 0x30 ? 0x198 : 0x190;
	Ui::drawTile(screen, world, dollTiles, 0xC8, 0x20);
	Ui::drawTile(screen, world, dollTiles + 1, 0xD8, 0x20);
	Ui::drawTile(screen, world, dollTiles + 2, 0xC8, 0x30);
	Ui::drawTile(screen, world, dollTiles + 3, 0xD8, 0x30);
	auto drawShape = [&](const Shape &sh, int x, int y) {
		for (int j = 0; j < sh.height; ++j)
			for (int i = 0; i < sh.width; ++i) {
				const int px = x - sh.hotX + i, py = y - sh.hotY + j;
				const uint8_t v = sh.pixels[j * sh.width + i];
				if (v != Shape::TRANSPARENT && px >= 184 && px < 312 && py >= 2 && py < 120)
					screen.pixels()[py * Framebuffer::WIDTH + px] = v;
			}
	};
	Shape doll;
	if (!se && ak >= 0 && world.mdDoll(world.objects[ak].type, doll))
		drawShape(doll, 0xC8 + 0xD, 0x20 + 2);

	inventoryItems(world, member, items, holder);
	Equipment::Slots slots = Equipment::of(world, actor);
	int equipped = 0;
	for (int o : slots.object)
		equipped += o >= 0;
	auto tileOf = [&](int idx) {
		const int t = world.baseTile.firstTile[world.objects[idx].type] + world.objects[idx].frame;
		return shown ? shown(t) : t; // an animated tile (the pocketwatch) shows the frame it has now
	};
	// sub_333A6 / sub_334A7: the ring, the thing over it and, for a thing with a quantity, its digits (3 x 5 pixels at rows 11-15, the units first) in colour 0
	auto cell = [&](int idx, int x, int y, bool digitsToo) { // the places (sub_16B16, sub_333A6) have no digits, the cells of the pack (sub_16A53, sub_334A7) have
		Ui::drawTile(screen, world, RING, x, y);
		Ui::drawTile(screen, world, tileOf(idx), x, y);
		const World::Obj &o = world.objects[idx];
		if (digitsToo && Describe::quantityKind(world, o.type)) {
			static const int COLUMNS[4][4] = {{7, 0, 0, 0}, {9, 4, 0, 0}, {11, 7, 3, 0}, {13, 9, 5, 1}};
			int q = std::max(1, world.quantityOf(o));
			const int digits = q < 10 ? 1 : q < 100 ? 2 : q < 1000 ? 3 : q < 10000 ? 4 : 0;
			for (int k = 0; k < digits; ++k, q /= 10) {
				unsigned bits = GLYPHS[q % 10];
				for (int row = 0; row < 5; ++row)
					for (int col = 0; col < 3; ++col, bits = (bits << 1) & 0xFFFF)
						if (bits & 0x8000)
							screen.pixels()[(y + 11 + row) * Framebuffer::WIDTH + x + COLUMNS[digits - 1][k] + col] = 0;
			}
		}
	};
	// sub_31137: the places of what is readied
	static const int PLACE_X[8] = {0xD0, 0xB8, 0xB8, 0xB8, 0xE8, 0xE8, 0xE8, 0xD0};
	static const int PLACE_Y[8] = {0x10, 0x18, 0x28, 0x38, 0x18, 0x28, 0x38, 0x40};
	for (int k = 0; k < 8; ++k) {
		if (k == 5 && slots.twoHanded)
			Ui::drawTile(screen, world, TWO, PLACE_X[k], PLACE_Y[k]);
		else if (slots.object[k] >= 0)
			cell(slots.object[k], PLACE_X[k], PLACE_Y[k], false);
		else
			Ui::drawTile(screen, world, EMPTY, PLACE_X[k], PLACE_Y[k]);
	}
	// sub_315A4: the person's picture (the frame of direction 4 of the people 0x157-0x166) or the container that is open, and the pack
	int top;
	if (holder >= 0) {
		top = tileOf(holder);
	} else {
		int type = a.baseObjFrame[actor] & 0x3FF;
		if (!type && ak >= 0)
			type = world.objects[ak].type;
		int frame = 0;
		if (se) // sub_1A638 (direction 4): the people 0x136-0x146 frame 8, 0x120 17, 0x14F 9, 0x150 and 0x151 2
			frame = type >= 0x136 && type <= 0x146 ? 8 : type == 0x120 ? 17 : type == 0x14F ? 9 : type == 0x150 || type == 0x151 ? 2 : 0;
		else
			frame = type >= 0x157 && type <= 0x166 ? 8 : 0;
		top = world.baseTile.firstTile[type] + frame;
		if (shown)
			top = shown(top);
	}
	Ui::drawTile(screen, world, RING, 0x110, 0x10);
	Ui::drawTile(screen, world, top, 0x110, 0x10);
	std::vector<int> pack;
	for (size_t i = equipped; i < items.size(); ++i)
		if (world.objects[items[i]].location() != ObjRecord::READIED)
			pack.push_back(items[i]);
	const int packCount = (int)pack.size();
	int row = selected >= equipped ? (selected - equipped) / 4 : -1;
	if (row >= 0) {
		if (row * 4 < scroll)
			scroll = row * 4;
		else if (row * 4 >= scroll + 16)
			scroll = (row - 3) * 4;
	}
	if (scroll < 0 || scroll >= std::max(packCount, 1))
		scroll = 0;
	for (int n = 0; n < 16; ++n) {
		const int x = 0xF8 + (n & 3) * 16, y = 0x20 + (n >> 2) * 16;
		if (scroll + n < packCount) {
			cell(pack[scroll + n], x, y, true);
		} else {
			Ui::drawTile(screen, world, RING, x, y);
			Ui::drawTile(screen, world, EMPTY, x, y);
		}
	}
	if (selected >= 0 && selected < (int)items.size()) {
		int x, y;
		if (selected < equipped) {
			int k = 0;
			for (; k < 8; ++k)
				if (slots.object[k] == items[selected])
					break;
			x = PLACE_X[k < 8 ? k : 0];
			y = PLACE_Y[k < 8 ? k : 0];
		} else {
			const int n = selected - equipped - scroll;
			x = 0xF8 + (n & 3) * 16;
			y = 0x20 + (n >> 2) * 16;
		}
		for (int i = 0; i < 16; ++i)
			for (int j : {0, 15}) {
				screen.pixels()[(y + j) * Framebuffer::WIDTH + x + i] = 0x0F;
				screen.pixels()[(y + i) * Framebuffer::WIDTH + x + j] = 0x0F;
			}
	}
	// rows 9 and 10: what is readied and everything carried against the strength (adjusted_strength, sub_31566 rounds as the stones of the party list)
	char buf[40];
	const int strength = se ? a.strength[actor] : mdAdjustedStrength(world, actor);
	put(0, 9, "E:");
	std::snprintf(buf, sizeof buf, "%d/%ds", weightInStones(Equipment::readiedWeight(world, actor)), strength);
	put(2, 9, buf);
	put(0, 10, "I:");
	int total = world.carriedWeight(actor);
	{ // the weights are added up before the cells are drawn, and drawing a cell turns a quantity of 0 into 1: a thing that has a quantity and none yet weighs nothing the first time
		std::vector<int> inv;
		world.inventory(actor, inv, false);
		for (int i : inv)
			if (world.objects[i].location() != ObjRecord::READIED && Describe::quantityKind(world, world.objects[i].type) && world.quantityOf(world.objects[i]) == 0)
				total -= world.weightOfType(world.objects[i].type, 1);
	}
	if (holder >= 0) {
		total = Equipment::readiedWeight(world, actor);
		for (int i : items)
			if (world.objects[i].location() == ObjRecord::IN_CONTAINER)
				total += world.weightOf(i) + world.contentsWeight(i);
	}
	std::snprintf(buf, sizeof buf, "%d/%ds", weightInStones(total), strength * 2);
	put(2, 10, buf);
	// the buttons (sub_3195D 0x1B1-0x24A), then the command box (sub_30A7B)
	const bool avatar = actor == 1 || (ak >= 0 && (world.objects[ak].status & 0x80));
	if (member > 0)
		Ui::drawTile(screen, world, se ? 0x183 : 0x11A, 0xB8, 0x66);
	Ui::drawTile(screen, world, se ? 0x180 : 0x117, 0xC8, 0x66);
	Ui::drawTile(screen, world, se ? 0x181 : 0x118, 0xD8, 0x66);
	if (member < a.partySize - 1)
		Ui::drawTile(screen, world, se ? 0x184 : 0x11B, 0xE8, 0x66);
	Ui::drawTile(screen, world, se ? (avatar ? 0x16C : 0x16D) : (avatar ? 0x11C : 0x11D), 0xF8, 0x66);
	Ui::drawTile(screen, world, se ? 0x16E : 0x11E, 0x108, 0x66);
	Ui::drawTile(screen, world, se ? 0x16F : 0x11E, 0x118, 0x66);
	Ui::drawTile(screen, world, se ? 0x170 : 0x11F, 0x128, 0x66);
	for (int y = 0x68; y <= 0x6F; ++y)
		for (int x = 0x108; x <= 0x12F; ++x)
			screen.pixels()[y * Framebuffer::WIDTH + x] = (uint8_t)PANEL;
	static const char *const COMMANDS[9] = {"", "", "CMND", "", "RANGE", "", "WILD", "FLEE", ""};
	const int mode = a.unknown13f1[actor];
	if (mode == 8)
		put(10, 12, se ? "CLOSE" : "ATTK");
	else if (mode >= 0 && mode < 8)
		put(10, 12, COMMANDS[mode]);
}

// sub_21671 and sub_21833: the picture (NEWMAGIC.BMP, 144 x 82) at (168, 6) over a cleared 144 x 98 area, its page cleared again (176-303, 14-79), then in the text window's cells (8 x 8 from
// (176, 8)): the marker (character 0x1A) in column 0, the spell's name in column 1 and the reagents on hand in column 14 of each row from 1; the arrows (tile 0x19B plus 1 or 2 where the
// page can turn, a bare 0x19B where it cannot) at (192, 88) and (208, 88); and the circle's name in column 11 of row 10 above "level" in column 10 of row 11.
void drawSpellbookView(Framebuffer &screen, const World &world, const Magic::BookView &view) {
	const int bg = 0x31, fg = 0x48;
	screen.fillRect(168, 6, 144, 98, (uint8_t)bg);
	if (!world.spellPage.pixels.empty())
		screen.blit(168, 6, &world.spellPage.pixels[0], world.spellPage.width, world.spellPage.height, world.spellPage.width);
	screen.fillRect(176, 14, 128, 66, (uint8_t)bg);
	for (int r = 0; r < view.rows; ++r) {
		int y = 8 + 8 * (r + 1);
		const Magic::SpellInfo *s = Magic::byIndex(view.slots[r]);
		Ui::drawText(screen, world.font, 184, y, s ? s->name : "", fg, bg);
		if (s && (s->reagents || view.slots[r] == 7 || view.slots[r] == 0x70)) {
			char num[8];
			std::snprintf(num, sizeof num, "%d", view.counts[r] & 0x7F);
			Ui::drawText(screen, world.font, 176 + 8 * 14, y, num, fg, bg);
		}
		if (view.counts[r] & 0x80)
			Ui::drawText(screen, world.font, 176, y, std::string(1, (char)0x1A), fg, bg);
	}
	for (int i = 1; i < 3; ++i)
		Ui::drawTile(screen, world, 0x19B + (view.flags[i] != 255 ? i : 0), 176 + 16 * (i + 0), 88);
	static const char *const CIRCLE[8] = {"1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH"};
	if (view.firstCircle >= 0 && view.firstCircle < 8)
		Ui::drawText(screen, world.font, 176 + 8 * 11, 8 + 8 * 10, CIRCLE[view.firstCircle], fg, bg);
	Ui::drawText(screen, world.font, 176 + 8 * 10, 8 + 8 * 11, "level", fg, bg);
}

// sub_1DF45 / sub_1DB44: the name at the top; the doll's eight places for what is readied (the frame tile 0x19B behind the thing, 0x19A for a free place, 0x185 for the hand a two-handed
// weapon holds), the person in the corner, a pack of twelve places (four across, three down) that scrolls by rows of four with arrows when there is more, and the weights.
// APPROX(28): the cursor and the description line under the weights are not the original's
void drawInventoryView(Framebuffer &screen, const World &world, int member, int selected, std::vector<int> &items, int &scroll, int holder, const std::function<int(int)> &shown) {
	if (world.game != GameId::Ultima6) {
		drawBackpackPage(screen, world, member, selected, items, scroll, holder, shown);
		return;
	}
	Ui::restorePaper(screen, world.paper, 176, 8, 136, 96);
	const int FG = 0x48;
	screen.fillRect(168, 6, 145, 98, 0x31); // draw_inventory_view clears (168, 6)-(312, 103) with the paper's colour, over the ragged edge
	int actor = actorOfMember(world, member);
	std::string name;
	if (member >= 100) {
		ConverseScript script;
		if (world.script(actor, script))
			name = script.name();
		std::replace(name.begin(), name.end(), '_', '.');
	} else {
		name = (const char *)world.actors.partyNames[member];
	}
	Ui::drawText(screen, world.font, 176 + (17 - (int)name.size()) / 2 * 8, 8, name, FG);

	inventoryItems(world, member, items, holder);
	Equipment::Slots slots = Equipment::of(world, actor);
	int equipped = 0;
	for (int o : slots.object)
		equipped += o >= 0;
	auto tileOf = [&](int idx) { return world.baseTile.firstTile[world.objects[idx].type] + world.objects[idx].frame; };
	auto cell = [&](int idx, int x, int y) {
		Ui::drawTile(screen, world, 0x19B, x, y);
		Ui::drawTile(screen, world, tileOf(idx), x, y);
		const World::Obj &o = world.objects[idx];
		if (world.game != GameId::Ultima6) {
			if (Describe::quantityKind(world, o.type) && world.quantityOf(o) > 1)
				Ui::drawText(screen, world.font, x, y + 8, std::to_string(world.quantityOf(o) % 100), 0xFF);
		} else if (o.type == 0x40) { // sub_15371: a key shows the letter of its number, a thing that has a quantity the number, whatever it is (also 1)
			drawPackKey(screen, x, y, o.quality);
		} else if (Describe::quantityKind(world, o.type)) {
			drawPackQuantity(screen, x, y, world.quantityOf(o));
		}
	};
	for (int q = 0; q < 4; ++q) // sub_3973F: the figure in the middle of the doll (tiles 0x170-0x173)
		Ui::drawTile(screen, world, 0x170 + q, 192 + (q & 1) * 16, 32 + (q >> 1) * 16);
	drawDoll(screen, world, slots, 0, 0);
	Ui::drawText(screen, world.font, 176, 8 + 9 * 8, "E:", FG); // draw_inventory_view: before the two weights
	Ui::drawText(screen, world.font, 176 + 9 * 8, 8 + 9 * 8, "I:", FG);
	if (selected < 0 || selected >= (int)items.size()) { // the buttons (none for a victim of theft): the member before, the list, the stats, the member after, and the combat mode's mark and name (sub_1D40C).
		// The port's keyboard cursor shows the name of the chosen thing in their place
		if (member < 100) {
			if (member > 0)
				Ui::drawTile(screen, world, 0x183, 176, 88);
			Ui::drawTile(screen, world, 0x180, 192, 88);
			Ui::drawTile(screen, world, 0x181, 208, 88);
			if (member < world.actors.partySize - 1)
				Ui::drawTile(screen, world, 0x184, 224, 88);
			if (member > 0)
				Ui::drawTile(screen, world, 0x187, 240, 88);
			static const char *const MODES[7] = {"COMMAND", "FRONT", "REAR", "FLANK", "BERSERK", "RETREAT", "ASSAULT"}; // ds:07CF of the original
			const int mode = world.actors.unknown12f1[actor] - 2;
			if (mode >= 0 && mode < 7)
				Ui::drawText(screen, world.font, 176 + (10 + (8 - (int)std::strlen(MODES[mode])) / 2) * 8, 8 + 11 * 8, MODES[mode], FG);
		}
	}
	Ui::drawTile(screen, world, 0x19B, 272, 16);
	if (holder >= 0) // sub_1DF45 1E06B: the opened container takes the person's place in the corner
		Ui::drawTile(screen, world, tileOf(holder), 272, 16);
	else
		Ui::drawTile(screen, world, dollTile(world, actor), 272, 16);

	int packCount = (int)items.size() - equipped;
	int row = selected >= equipped ? (selected - equipped) / 4 : -1;
	if (row >= 0) {
		if (row * 4 < scroll)
			scroll = row * 4;
		else if (row * 4 >= scroll + 12)
			scroll = (row - 2) * 4;
	}
	if (scroll < 0 || scroll >= std::max(packCount, 1))
		scroll = 0;
	for (int n = 0; n < 12; ++n) {
		int x = 248 + (n & 3) * 16, y = 32 + (n >> 2) * 16;
		if (scroll + n < packCount)
			cell(items[equipped + scroll + n], x, y);
		else
			Ui::drawTile(screen, world, 0x19A, x, y);
	}
	if (scroll != 0)
		Ui::drawText(screen, world.font, 240, 32, std::string(1, (char)0x18), FG);
	if (packCount > scroll + 12)
		Ui::drawText(screen, world.font, 240, 72, std::string(1, (char)0x19), FG);

	if (!items.empty() && selected >= 0 && selected < (int)items.size()) {
		int x, y;
		if (selected < equipped) {
			int k = 0;
			for (; k < Equipment::SLOTS; ++k)
				if (slots.object[k] == items[selected])
					break;
			x = Equipment::SLOT_X[k < Equipment::SLOTS ? k : 0];
			y = Equipment::SLOT_Y[k < Equipment::SLOTS ? k : 0];
		} else {
			int n = selected - equipped - scroll;
			x = 248 + (n & 3) * 16;
			y = 32 + (n >> 2) * 16;
		}
		Ui::drawTile(screen, world, 0x16D, x, y);
		const World::Obj &o = world.objects[items[selected]];
		std::string d = Describe::object(world, o);
		Ui::drawText(screen, world.font, 176, 88, d.substr(0, 17), FG);
	}
	// sub_1DF45 2BA-31F: row 9 of the window under the pack, "%d/%ds" at column 2 (what is readied against the strength) and at column 11 (everything carried against twice the strength),
	// the weights in stones rounded by sub_1DF06
	char buf[40];
	int strength = world.actors.strength[actor];
	std::snprintf(buf, sizeof buf, "%d/%ds", weightInStones(Equipment::readiedWeight(world, actor)), strength);
	Ui::drawText(screen, world.font, 176 + 2 * 8, 8 + 9 * 8, buf, FG);
	int total = world.carriedWeight(actor);
	if (holder >= 0) { // weight_room for a container leaves the readied weight and counts what lies in it: that and nothing else is the pack's
		total = Equipment::readiedWeight(world, actor);
		for (int i : items)
			if (world.objects[i].location() == ObjRecord::IN_CONTAINER)
				total += world.weightOf(i) + world.contentsWeight(i);
	}
	std::snprintf(buf, sizeof buf, "%d/%ds", weightInStones(total), strength * 2);
	Ui::drawText(screen, world.font, 176 + 11 * 8, 8 + 9 * 8, buf, FG);
}

void drawTalkView(Framebuffer &screen, const World &world, int actor) {
	Ui::restorePaper(screen, world.paper, 176, 8, 136, 96);
	Bytes portrait;
	if (world.portrait(actor, portrait))
		screen.blit(176 + (136 - world.portraitW) / 2, 16, &portrait[0], world.portraitW, world.portraitH, world.portraitW);
}

void drawPartyListView(Framebuffer &screen, const World &world, int top) {
	const ObjList &a = world.actors;
	if (world.game == GameId::MartianDreams) {
		// sub_3080D (Martian Dreams): the panel (184-311, 2-119) is cleared to colour 0xDC and its two pillars (tiles 0x124, 0x125) are drawn again; a member's picture over tile 0x110 at
		// (192, 8 + 24 n), the name centred on column 9 of the text window at (184, 2) and the hit points in column 12 of the row below. The hit points' colour is
		// chosen by `sub_30773` (4 poisoned, 15 asleep, 12 under 10 hit points, 9 or 1 by the object's status bits 0x40 / 0x80, else 0) and the three psychic numbers
		// (ds:16B0, nibbles of globals[0x3E + 2 n]) are shown as the icons 0x120 (x 208) and 0x121 / 0x122 (x 224) when they are not zero
		for (int y = 2; y <= 119; ++y)
			for (int x = 184; x <= 311; ++x)
				screen.pixels()[y * Framebuffer::WIDTH + x] = 0xDC;
		Ui::drawTile(screen, world, 0x124, 0xB8, 0);
		Ui::drawTile(screen, world, 0x125, 0x128, 0);
		const int h = world.font.height();
		for (int i = top; i < a.partySize && i < top + 5; ++i) {
			const int actor = a.partyRoster[i], row = i - top;
			Ui::drawTile(screen, world, 0x110, 192, 8 + 24 * row);
			int type = a.baseObjFrame[actor] & 0x3FF; // sub_2B153: the picture faces south (frame 8) for the people 0x157-0x166
			if (!type) {
				const int k = world.actorObject(actor);
				type = k >= 0 ? world.objects[k].type : 0;
			}
			Ui::drawTile(screen, world, world.baseTile.firstTile[type] + (type >= 0x157 && type <= 0x166 ? 8 : 0), 192, 8 + 24 * row);
			char buf[16];
			std::snprintf(buf, sizeof buf, "%3d", a.hp[actor]);
			const int k = world.actorObject(actor);
			const int flags = k >= 0 ? world.objects[k].status : 0;
			int colour = 0;
			if (a.status[actor] & 8)
				colour = 4;
			else if (a.status[actor] & 1)
				colour = 15;
			else if (a.hp[actor] < 10)
				colour = 12;
			else if (flags & 0x40)
				colour = 9;
			else if ((flags & 0x80) && actor != 1)
				colour = 1;
			Ui::drawText(screen, world.font, 184 + 12 * 8, 8 + (row * 3 + 1) * h, buf, colour);
			const size_t g = 0x3E + 2 * (size_t)actor;
			if (actor <= 15 && g + 1 < a.globals.size()) {
				const int n0 = a.globals[g] & 15, n1 = a.globals[g] >> 4, n2 = a.globals[g + 1] & 15;
				if (n0) {
					Ui::drawTile(screen, world, 0x110, 208, 8 + 24 * row);
					Ui::drawTile(screen, world, 0x120, 208, 8 + 24 * row);
				}
				if (n1 || n2) {
					Ui::drawTile(screen, world, 0x110, 224, 8 + 24 * row);
					if (n2)
						Ui::drawTile(screen, world, 0x122, 224, 8 + 24 * row);
					if (n1)
						Ui::drawTile(screen, world, 0x121, 224, 8 + 24 * row);
				}
			}
			// (the name is written last: the tiles of the icons are opaque)
			const std::string name = (const char *)a.partyNames[i];
			Ui::drawText(screen, world.font, 184 + (9 - (int)name.size() / 2) * 8, 8 + row * 3 * h, name, 0);
		}
		return;
	}
	if (world.game == GameId::SavageEmpire) {
		// the party list of Savage Empire: a member's picture at (184, 8 + 16 n), the name in column 3 of the row beside it and the hit points in column 13 above (found by comparing with the original's
		// screen and the routine `sub_1E13A`)
		Ui::restorePaper(screen, world.paper, 184, 8, 128, 96);
		for (int i = top; i < a.partySize && i < top + 5; ++i) {
			const int actor = a.partyRoster[i], row = i - top;
			int type = a.baseObjFrame[actor] & 0x3FF;
			if (!type) {
				const int k = world.actorObject(actor);
				type = k >= 0 ? world.objects[k].type : 0;
			}
			Ui::drawTile(screen, world, world.baseTile.firstTile[type] + 8, 184, 8 + 16 * row); // (the picture faces south: frame 8)
			char buf[16];
			std::snprintf(buf, sizeof buf, "%3d", a.hp[actor]);
			// sub_1E13A: 2 when poisoned, 4 under 10 hit points, 9 with the bit 0x80 of the object's status (not for actor 1), else 0
			const int k = world.actorObject(actor);
			const int flags = k >= 0 ? world.objects[k].status : 0;
			int colour = 0;
			if (a.status[actor] & 8)
				colour = 2;
			else if (a.hp[actor] < 10)
				colour = 4;
			else if ((flags & 0x80) && actor != 1)
				colour = 9;
			Ui::drawText(screen, world.font, 184 + 13 * 8, 8 + 16 * row, buf, colour);
			Ui::drawText(screen, world.font, 184 + 3 * 8, 16 + 16 * row, std::string((const char *)a.partyNames[i]), 0);
		}
		return;
	}
	if (top > 0)
		Ui::drawText(screen, world.font, 21 * 8, 3 * 8, std::string(1, (char)0x18), 0x48);
	if (top < 16 && a.partySize > top + 5)
		Ui::drawText(screen, world.font, 21 * 8, 12 * 8, std::string(1, (char)0x19), 0x48);
	for (int i = top; i < a.partySize && i < top + 5; ++i) {
		const int actor = a.partyRoster[i], row = i - top;
		Ui::drawTile(screen, world, 0x19B, 176, 24 + 16 * row);
		Ui::drawTile(screen, world, dollTile(world, actor), 176, 24 + 16 * row);
		char buf[16];
		std::snprintf(buf, sizeof buf, "%3d", a.hp[actor]);
		const int colour = (a.status[actor] & 0x08) ? 0x0A : a.hp[actor] < 10 ? 0x0C : 0x48;
		Ui::drawText(screen, world.font, (22 + 14) * 8, (1 + 2 * row + 2) * 8, buf, colour);
		Ui::drawText(screen, world.font, (22 + 3) * 8, (1 + 2 * row + 3) * 8, std::string((const char *)a.partyNames[i]), 0x48);
	}
}

void drawStatsView(Framebuffer &screen, const World &world, int member, int minuteOfDay) {
	const ObjList &a = world.actors;
	Ui::restorePaper(screen, world.paper, 176, 8, 136, 96);
	if (world.game == GameId::Ultima6)
		screen.fillRect(168, 6, 145, 98, 0x31); // as the member's page (draw_inventory_view)
	int actor = a.partyRoster[member];
	const int FG = 0x48;
	char buf[40];

	std::string name = (const char *)a.partyNames[member];
	if (world.game == GameId::MartianDreams) {
		// draw_party_panel (0x30B61): the panel of the list again (colour 0xDC, the pillars), the name centred in row 0, a portrait (the landscape behind it and the face, `World::mdPortrait`) at
		// (185, 16), the labels in column 10 of rows 1-3 with the numbers in column 14 (coloured by the member's state), HP: (`sub_30773`), HM:, Lev:, Exper: and the experience, and the buttons
		// (tiles 0x11A, 0x117, 0x119, 0x11B) in a row at y 102. APPROX(121): the colour of a number by state is read from the code only
		for (int y = 2; y <= 119; ++y)
			for (int x = 184; x <= 311; ++x)
				screen.pixels()[y * Framebuffer::WIDTH + x] = 0xDC;
		Ui::drawTile(screen, world, 0x124, 0xB8, 0);
		Ui::drawTile(screen, world, 0x125, 0x128, 0);
		const int h = world.font.height();
		auto put = [&](int col, int row, const std::string &s, int colour = 0) { Ui::drawText(screen, world.font, 184 + col * 8, 8 + row * h, s, colour); };
		put((17 - (int)name.size()) / 2, 0, name);
		Shape back, face;
		if (world.mdPortrait(actor, back, face)) {
			auto drawShape = [&](const Shape &sh, int x, int y) {
				for (int j = 0; j < sh.height; ++j)
					for (int i = 0; i < sh.width; ++i) {
						const int px = x - sh.hotX + i, py = y - sh.hotY + j;
						const uint8_t v = sh.pixels[j * sh.width + i];
						if (v != Shape::TRANSPARENT && px >= 184 && px < 312 && py >= 2 && py < 120)
							screen.pixels()[py * Framebuffer::WIDTH + px] = v;
					}
			};
			if (back.width)
				drawShape(back, 0xB9 + 1, 0x10 + 2);
			drawShape(face, 0xB9, 0x10 + 2);
		}
		const int k = world.actorObject(actor);
		const int flags = k >= 0 ? world.objects[k].status : 0;
		const size_t g = 0x3E + 2 * (size_t)actor;
		const bool psychic = actor <= 15 && g < a.globals.size() && (a.globals[g] & 15);
		// adjusted_strength, defence_value (the dexterity), sub_182D0 (the intelligence)
		const int str = mdAdjustedStrength(world, actor);
		int dex = a.dexterity[actor];
		if (flags & 0x40)
			dex = std::max(1, dex - 3);
		if (flags & 0x80)
			dex = std::min(30, dex + 3);
		if (a.status[actor] & 4)
			dex = 1;
		int intel = a.intelligence[actor];
		if ((flags & 0x40) || ((flags & 0x80) && actor != 1))
			intel = std::max(1, intel - 3);
		const int strColour = psychic ? 0x0D : (flags & 0x80) ? 1 : (flags & 0x40) ? 9 : 0;
		const int dexColour = (flags & 0x40) ? 9 : (flags & 0x80) ? 1 : 0;
		const int intColour = (actor == 1 && !(flags & 0x40) && (flags & 0x80)) ? 0 : dexColour;
		char buf[40];
		put(10, 1, "STR:");
		std::snprintf(buf, sizeof buf, "%d", str);
		put(14, 1, buf, strColour);
		put(10, 2, "DEX:");
		std::snprintf(buf, sizeof buf, "%d", dex);
		put(14, 2, buf, dexColour);
		put(10, 3, "INT:");
		std::snprintf(buf, sizeof buf, "%d", intel);
		put(14, 3, buf, intColour);
		put(10, 4, "HP:");
		int hpColour = 0;
		if (a.status[actor] & 8)
			hpColour = 4;
		else if (a.status[actor] & 1)
			hpColour = 15;
		else if (a.hp[actor] < 10)
			hpColour = 12;
		else if (flags & 0x40)
			hpColour = 9;
		else if ((flags & 0x80) && actor != 1)
			hpColour = 1;
		std::snprintf(buf, sizeof buf, "%3d", a.hp[actor]);
		put(13, 4, buf, hpColour);
		std::snprintf(buf, sizeof buf, "HM:%3d", ActorStats::maxHealth(world, actor));
		put(10, 5, buf);
		std::snprintf(buf, sizeof buf, "Lev:%2d", ActorStats::level(world, actor));
		put(10, 6, buf);
		put(10, 7, "Exper:");
		std::snprintf(buf, sizeof buf, "  %4d", a.exp[actor]);
		put(10, 8, buf);
		if (member > 0)
			Ui::drawTile(screen, world, 0x11A, 0xB8, 0x66);
		Ui::drawTile(screen, world, 0x117, 0xC8, 0x66);
		Ui::drawTile(screen, world, 0x119, 0xD8, 0x66);
		if (member < a.partySize - 1)
			Ui::drawTile(screen, world, 0x11B, 0xE8, 0x66);
		return;
	}
	if (world.game == GameId::SavageEmpire) {
		// sub_1E384: the panel (y 6-118, from x 183) is filled with colour 0x48, the name centred in row 0, a portrait (the backdrop of the place where the person stands, `World::sePortrait`, and the
		// face) at (185, 16), "STR:%d" .. "INT:%d" in column 10 of rows 1-3 (the plain numbers), HP: with its number coloured (2 poisoned, 4 under 10 hit points), HM:, Lev:, Exper: and the
		// experience, and the buttons (tiles 0x183, 0x180, 0x182, 0x184) in a row at y 102
		for (int y = 6; y <= 118; ++y)
			for (int x = 183; x <= 311; ++x)
				screen.pixels()[y * Framebuffer::WIDTH + x] = 0x48;
		const int h = world.font.height();
		auto put = [&](int col, int row, const std::string &s, int colour = 0) { Ui::drawText(screen, world.font, 184 + col * 8, 8 + row * h, s, colour); };
		put((17 - (int)name.size()) / 2, 0, name);
		Shape back, face;
		if (world.sePortrait(actor, minuteOfDay, back, face)) {
			auto drawShape = [&](const Shape &sh, int x, int y) {
				for (int j = 0; j < sh.height; ++j)
					for (int i = 0; i < sh.width; ++i) {
						const int px = x - sh.hotX + i, py = y - sh.hotY + j;
						const uint8_t v = sh.pixels[j * sh.width + i];
						if (v != Shape::TRANSPARENT && px >= 184 && px < 312 && py >= 6 && py < 119)
							screen.pixels()[py * Framebuffer::WIDTH + px] = v;
					}
			};
			if (back.width)
				drawShape(back, 0xB9 + 1, 0x10 + 1);
			drawShape(face, 0xB9, 0x10);
		}
		char buf[40];
		std::snprintf(buf, sizeof buf, "STR:%d", a.strength[actor]);
		put(10, 1, buf);
		std::snprintf(buf, sizeof buf, "DEX:%d", a.dexterity[actor]);
		put(10, 2, buf);
		std::snprintf(buf, sizeof buf, "INT:%d", a.intelligence[actor]);
		put(10, 3, buf);
		put(10, 4, "HP:");
		std::snprintf(buf, sizeof buf, "%3d", a.hp[actor]);
		put(13, 4, buf, (a.status[actor] & 8) ? 2 : a.hp[actor] < 10 ? 4 : 0);
		std::snprintf(buf, sizeof buf, "HM:%3d", ActorStats::maxHealth(world, actor));
		put(10, 5, buf);
		std::snprintf(buf, sizeof buf, "Lev:%2d", ActorStats::level(world, actor));
		put(10, 6, buf);
		put(10, 7, "Exper:");
		std::snprintf(buf, sizeof buf, "  %4d", a.exp[actor]);
		put(10, 8, buf);
		if (member > 0)
			Ui::drawTile(screen, world, 0x183, 0xB8, 0x66);
		Ui::drawTile(screen, world, 0x180, 0xC8, 0x66);
		Ui::drawTile(screen, world, 0x182, 0xD8, 0x66);
		if (member < a.partySize - 1)
			Ui::drawTile(screen, world, 0x184, 0xE8, 0x66);
		return;
	}
	Ui::drawText(screen, world.font, 176 + (17 - (int)name.size()) / 2 * 8, 8, name, FG);

	Bytes portrait;
	if (world.portrait(actor, portrait))
		screen.blit(176, 16, &portrait[0], world.portraitW, world.portraitH, world.portraitW);

	const int X = 176 + 10 * 8;
	std::snprintf(buf, sizeof buf, "STR:%d", a.strength[actor]);
	Ui::drawText(screen, world.font, X, 8 + 2 * 8, buf, FG);
	std::snprintf(buf, sizeof buf, "DEX:%d", a.dexterity[actor]);
	Ui::drawText(screen, world.font, X, 8 + 3 * 8, buf, FG);
	std::snprintf(buf, sizeof buf, "INT:%d", a.intelligence[actor]);
	Ui::drawText(screen, world.font, X, 8 + 4 * 8, buf, FG);

	Ui::drawText(screen, world.font, X, 8 + 6 * 8, "Magic", FG);
	std::snprintf(buf, sizeof buf, "%2d/%d", a.unknown13f1[actor], ActorStats::maxMagic(world, actor));
	Ui::drawText(screen, world.font, X, 8 + 7 * 8, buf, FG);

	Ui::drawText(screen, world.font, X, 8 + 8 * 8, "Health", FG);
	int hpColour = (a.status[actor] & 0x08) ? 10 : a.hp[actor] < 10 ? 12 : FG; // poisoned: green, nearly dead: red
	std::snprintf(buf, sizeof buf, "%3d", a.hp[actor]);
	Ui::drawText(screen, world.font, X, 8 + 9 * 8, buf, hpColour);
	std::snprintf(buf, sizeof buf, "/%d", ActorStats::maxHealth(world, actor));
	Ui::drawText(screen, world.font, X + 3 * 8, 8 + 9 * 8, buf, FG);

	Ui::drawText(screen, world.font, X, 8 + 10 * 8, "Lev/Exp", FG);
	std::snprintf(buf, sizeof buf, "%d/%d", ActorStats::level(world, actor), a.exp[actor]);
	Ui::drawText(screen, world.font, X, 8 + 11 * 8, buf, FG);

	// the buttons: previous member, (two icons), next member
	if (member > 0)
		Ui::drawTile(screen, world, 0x183, 0xB0, 0x58);
	Ui::drawTile(screen, world, 0x180, 0xC0, 0x58);
	Ui::drawTile(screen, world, 0x182, 0xD0, 0x58);
	if (member < a.partySize - 1)
		Ui::drawTile(screen, world, 0x184, 0xE0, 0x58);
}

} // namespace Ultima6
} // namespace Ultima6
