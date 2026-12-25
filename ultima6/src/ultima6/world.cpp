#include "ultima6/world.h"

#include "files/lib_n.h"
#include "files/shape.h"
#include "files/lzw.h"

#include "files/portrait.h"
#include "ultima6/describe.h"
#include "ultima6/game_tables.h"
#include "ultima6/stats_view.h"
#include "ultima6/gypsy.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <map>

namespace Ultima6 {
namespace Ultima6 {

static uint32_t positionKey(int x, int y, int z) {
	return ((uint32_t)z << 20) | ((uint32_t)y << 10) | (uint32_t)x;
}

bool World::loadBlock(const Bytes &data, int level) {
	ObjBlock block;
	if (!block.load(data))
		return false;
	size_t base = objects.size();
	for (size_t i = 0; i < block.objects.size(); ++i) {
		const ObjRecord &r = block.objects[i];
		Obj o;
		o.status = r.status;
		o.x = r.x;
		o.y = r.y;
		o.z = r.z;
		o.type = r.type();
		o.frame = r.frame();
		o.quantity = r.quantity;
		o.quality = r.quality;
		o.actor = -1;
		o.parent = -1;
		if (r.location() == ObjRecord::IN_CONTAINER)
			o.parent = (int)(base + r.containerIndex());
		else if (r.location() != ObjRecord::ON_MAP)
			o.parent = r.x; // owning actor
		objects.push_back(o);
	}
	(void)level;
	return true;
}

bool World::load(const std::string &dir, const NewCharacter *newGame, const std::string &saveDir) {
	selectTables(game);
	Bytes d, d2, d3, d4;
	if (!readFile(joinPath(dir, "TILEFLAG"), d) || !flags.load(d))
		return fail("TILEFLAG");
	if (!readFile(joinPath(dir, "BASETILE"), d) || !baseTile.load(d))
		return fail("BASETILE");
	anim.count = 0;
	if (readFile(joinPath(dir, "ANIMDATA"), d) && !anim.load(d))
		anim.count = 0; // without it nothing moves
	const bool spinoff = game != GameId::Ultima6;
	Bytes mapTiles, maskType, objTiles, index;
	Bytes raw;
	if (!spinoff) {
		if (!readFile(joinPath(dir, "U6PAL"), d) || !palette.load(d))
			return fail("U6PAL");
		if (!readFile(joinPath(dir, "U6.CH"), d) || !font.load(d))
			return fail("U6.CH");
		if (!paper.load(joinPath(dir, "PAPER.BMP")))
			return fail("PAPER.BMP");
		spellPage.load(joinPath(dir, "NEWMAGIC.BMP")); // (the book shows without its picture if it is missing)
		if (!readFile(joinPath(dir, "MAPTILES.VGA"), raw) || !lzwDecompress(raw, 0, mapTiles))
			return fail("MAPTILES.VGA");
		if (!readFile(joinPath(dir, "MASKTYPE.VGA"), raw) || !lzwDecompress(raw, 0, maskType))
			return fail("MASKTYPE.VGA");
		if (!readFile(joinPath(dir, "OBJTILES.VGA"), objTiles))
			return fail("OBJTILES.VGA");
	} else {
		// Martian Dreams and Savage Empire: their palette files hold two palettes of 768 bytes, the pixel data is in one-item archives (docs/spinoffs.md), the font is
		// not read yet (the glyphs stay blank) and there is no PAPER.BMP: the play screen has no frame yet
		if (!readFile(joinPath(dir, game == GameId::MartianDreams ? "MDPAL" : "SEPAL"), d) || !palette.load(d))
			return fail("palette");
		std::memset(font.glyph, 0, sizeof font.glyph);
		{
			// FONTS.LZC (MD) / SAVAGE.FNT (SE): one item, a WOU font (see Font::loadWou)
			LibN fontLib;
			Bytes fontData;
			if (readFile(joinPath(dir, game == GameId::MartianDreams ? "FONTS.LZC" : "SAVAGE.FNT"), raw) && fontLib.load(raw, true) && fontLib.get(0, fontData))
				font.loadWou(fontData);
			// the text of the play screen is the 8 x 8 font of item 3 of SYSTEM.LZC (128 glyphs), as the original's text windows draw it (compared with its screens); the WOU font is the front ends'
			if (readFile(joinPath(dir, "SYSTEM.LZC"), raw) && fontLib.load(raw, true) && fontLib.get(3, fontData) && fontData.size() == 1024) {
				std::memset(font.glyph, 0, sizeof font.glyph);
				std::memcpy(font.glyph, &fontData[0], 1024);
				font.wou = false;
			}
		}
		paper.width = 320;
		paper.height = 200;
		paper.pixels.assign(320 * 200, 0);
		LibN lib;
		{
			// the frame of the play screen: item 0 of MDSCREEN.LZC / SCREEN.LZC (an archive whose own header is 4 / 8 bytes, then a 320 x 200 shape)
			Bytes item;
			Shape frame;
			if (readFile(joinPath(dir, game == GameId::MartianDreams ? "MDSCREEN.LZC" : "SCREEN.LZC"), raw) && lib.load(raw, true) && lib.get(0, item)) {
				size_t skip = game == GameId::MartianDreams ? 4 : 8;
				if (item.size() > skip && frame.load(&item[skip], item.size() - skip) && frame.width == 320 && frame.height == 200) {
					std::fill(paper.pixels.begin(), paper.pixels.end(), 0);
					for (int i = 0; i < 320 * 200; ++i)
						if (frame.pixels[i] != Shape::TRANSPARENT)
							paper.pixels[i] = frame.pixels[i];
				}
			}
		}
		if (game == GameId::MartianDreams) {
			// the sky strip: item 2 of MDSCREEN.LZC holds four pictures behind a table of four offsets (two icons, then the 302 x 11 skies of the two half days), each picture four bytes before its offset
			Bytes item;
			if (readFile(joinPath(dir, "MDSCREEN.LZC"), raw) && lib.load(raw, true) && lib.get(2, item) && item.size() > 16) {
				for (int e = 0; e < 4; ++e) {
					uint32_t o = item[e * 4] | (item[e * 4 + 1] << 8) | (item[e * 4 + 2] << 16) | ((uint32_t)item[e * 4 + 3] << 24);
					Shape s;
					if (o >= 4 && o < item.size() && s.load(&item[o - 4], item.size() - (o - 4))) {
						if (e < 2 && s.width == 12 && s.height == 24)
							mdLever[e] = s.pixels;
						else if (e >= 2 && s.width == 302 && s.height == 11)
							mdSky[e - 2] = s.pixels;
					}
				}
			}
		}
		if (!readFile(joinPath(dir, "MAPTILES.VGA"), raw) || !lib.load(raw, true) || !lib.get(0, mapTiles))
			return fail("MAPTILES.VGA");
		if (!readFile(joinPath(dir, "MASKTYPE.VGA"), raw) || !lib.load(raw, true) || !lib.get(0, maskType))
			return fail("MASKTYPE.VGA");
		if (!readFile(joinPath(dir, "OBJTILES.VGA"), objTiles))
			return fail("OBJTILES.VGA");
	}
	if (!readFile(joinPath(dir, "TILEINDX.VGA"), index) || !tiles.load(mapTiles, maskType, objTiles, index))
		return fail("tile set");
	if (!readFile(joinPath(dir, "MAP"), d) || !readFile(joinPath(dir, "CHUNKS"), d2) || !map.load(d, d2))
		return fail("MAP/CHUNKS");

	if (!spinoff) {
		static const char *const PORTRAIT_FILES[3] = {"PORTRAIT.A", "PORTRAIT.B", "PORTRAIT.Z"};
		for (int i = 0; i < 3; ++i)
			if (!readFile(joinPath(dir, PORTRAIT_FILES[i]), portraits[i]))
				return fail(PORTRAIT_FILES[i]);
		Bytes lz;
		if (!readFile(joinPath(dir, "LOOK.LZD"), lz) || !lzwDecompress(lz, 0, d) || !look.load(d))
			return fail("LOOK.LZD");
	} else {
		// LOOK.LZC: one item, stored plain; the descriptions are in the format of Ultima VI's LOOK.LZD
		LibN lib;
		if (!readFile(joinPath(dir, "LOOK.LZC"), raw) || !lib.load(raw, true) || !lib.get(0, d) || !look.load(d))
			return fail("LOOK.LZC");
	}

	readFile(joinPath(dir, "BOOK.DAT"), book); // optional: the text of books, scrolls and signs
	if (!readFile(joinPath(dir, "SCHEDULE"), d) || !schedule.load(d))
		return fail("SCHEDULE");
	if (!spinoff && (!readFile(joinPath(dir, "CONVERSE.A"), converse[0]) || !readFile(joinPath(dir, "CONVERSE.B"), converse[1])))
		return fail("CONVERSE");
	if (spinoff) {
		readFile(joinPath(dir, "TALK.LZC"), talk);
		if (game == GameId::MartianDreams)
			readFile(joinPath(dir, "MDTEXT.LZC"), mdText);
		if (game == GameId::MartianDreams) {
			readFile(joinPath(dir, "MDMAP.LZC"), mdMap);
			for (int f = 0; f < 15; ++f)
				readFile(joinPath(dir, std::string("MIDGAME") + "123456789ABCDEF"[f] + ".LZC"), mdMidgame[f]);
			readFile(joinPath(dir, "MDREAM.LZC"), mdDream);
		}
		readFile(joinPath(dir, game == GameId::MartianDreams ? "MDFACES.LZC" : "FACES.LZC"), faces);
		if (game == GameId::MartianDreams) {
			readFile(joinPath(dir, "MDBACK.LZC"), mdBack);
			readFile(joinPath(dir, "MDSCREEN.LZC"), mdScreen);
		} else if (game == GameId::SavageEmpire)
			readFile(joinPath(dir, "BKGRND.LZC"), seBack);
		if (game == GameId::MartianDreams)
			readFile(joinPath(dir, "MDINV.LZC"), mdInv);
	}

	objects.clear();
	_locSeen.clear();
	_stamp.clear();
	_stampCounter = 0;
	if (newGame) {
		// A new game is built from LZOBJBLK (the 64 surface blocks, one after another) and LZDNGBLK
		// (the 5 dungeon blocks and then the objlist), as U.EXE's installer does.
		Bytes lz, plain;
		if (!readFile(joinPath(dir, "LZOBJBLK"), lz) || !lzwDecompress(lz, 0, plain))
			return fail("LZOBJBLK");
		size_t pos = 0;
		for (int i = 0; i < 64; ++i) {
			if (pos + 2 > plain.size())
				return fail("LZOBJBLK");
			size_t len = 2 + (size_t)get16(&plain[pos]) * 8;
			if (pos + len > plain.size() || !loadBlock(Bytes(plain.begin() + pos, plain.begin() + pos + len), 0))
				return fail("LZOBJBLK");
			pos += len;
		}
		if (!readFile(joinPath(dir, "LZDNGBLK"), lz) || !lzwDecompress(lz, 0, plain))
			return fail("LZDNGBLK");
		pos = 0;
		for (int level = 1; level <= MapData::DUNGEON_LEVELS; ++level) {
			size_t len = 2 + (size_t)get16(&plain[pos]) * 8;
			if (pos + len > plain.size() || !loadBlock(Bytes(plain.begin() + pos, plain.begin() + pos + len), level))
				return fail("LZDNGBLK");
			pos += len;
		}
		Bytes objlist(plain.begin() + pos, plain.end());
		if (!newGame->applyTo(objlist) || !actors.load(objlist))
			return fail("new game objlist");
	} else {
		std::string save = saveDir.empty() ? joinPath(dir, "SAVEGAME") : saveDir;
		if (!objlistOverride.empty())
			d = objlistOverride;
		else if (!readFile(joinPath(save, "OBJLIST"), d))
			return fail("SAVEGAME/OBJLIST");
		if (spinoff && d.size() >= 0x15F1) {
			// Martian Dreams and Savage Empire have one more 256-byte array in front of the movement points (0x14F1): everything after it is 0x100 further on than in Ultima VI
			_spinoffExtra.assign(d.begin() + 0x14F1, d.begin() + 0x15F1);
			d.erase(d.begin() + 0x14F1, d.begin() + 0x15F1);
		}
		if (!actors.load(d))
			return fail("SAVEGAME/OBJLIST");
		for (int row = 0; row < 8; ++row) {
			for (int col = 0; col < 8; ++col) {
				if (!readFile(joinPath(save, ObjBlock::surfaceFileName(col, row)), d) || !loadBlock(d, 0))
					return fail(ObjBlock::surfaceFileName(col, row));
			}
		}
		for (int level = 1; level <= MapData::DUNGEON_LEVELS; ++level) {
			if (!readFile(joinPath(save, ObjBlock::dungeonFileName(level)), d) || !loadBlock(d, level))
				return fail(ObjBlock::dungeonFileName(level));
		}
	}

	// what the vehicle actor 0 carries are the skiffs and rafts stowed in the party's ship (the original keeps them as its children): the game keeps them as a list
	stowed.clear();
	for (Obj &o : objects)
		if (game == GameId::Ultima6 && !o.deleted && o.location() == ObjRecord::IN_INVENTORY && o.parent == 0 && (o.type == 0x19E || o.type == 0x19F)) {
			stowed.push_back(std::make_pair((int)o.type, (int)o.frame));
			o.deleted = true;
		}

	_actorObject.assign(ObjList::ACTORS, -1);
	// The actors' bodies: objects 0-255 of the original. An actor without a type is not in the world.
	for (int a = 0; a < ObjList::ACTORS; ++a) {
		if (actors.objType(a) == 0)
			continue;
		Obj o;
		int x, y, z;
		actors.position(a, x, y, z);
		o.status = actors.objStatus[a];
		o.x = x;
		o.y = y;
		o.z = z;
		o.type = actors.objType(a);
		o.frame = actors.frame(a);
		o.quantity = actors.objQuantity[a] & 0xFF;
		o.quality = actors.objQuantity[a] >> 8;
		o.actor = a;
		o.parent = -1;
		_actorObject[a] = (int)objects.size();
		objects.push_back(o);
	}

	_byPosition.clear();
	for (size_t i = 0; i < objects.size(); ++i) {
		const Obj &o = objects[i];
		if (o.onMap())
			_byPosition.push_back(std::make_pair(positionKey(o.x, o.y, o.z), (int)i));
	}
	std::stable_sort(_byPosition.begin(), _byPosition.end(),
					 [](const std::pair<uint32_t, int> &a, const std::pair<uint32_t, int> &b) { return a.first < b.first; });
	// The files hold the original's chain: the first thing of a square is the one on top (add_block_objects keeps the file's order of equal squares; sub_1C93C puts each thing it
	// draws in front of those already in the cell, draw_map_view takes them in chain order, redraw_screen draws a cell's list from the front: the first of the chain ends up
	// last, on top; put_thing_on_square puts a new thing in front of the square's chain). Here the top thing of a square is the last of objectsAt, so every square's run is turned round.
	for (size_t a = 0; a < _byPosition.size();) {
		size_t b = a + 1;
		while (b < _byPosition.size() && _byPosition[b].first == _byPosition[a].first)
			++b;
		std::reverse(_byPosition.begin() + a, _byPosition.begin() + b);
		// the people are on top of what lies on their square when a game is loaded (the original's actors are the objects 0-255 and are put on their squares last, in front of the chain:
		// the party in the throne room stands on the carpet, not under it; found by comparing with the original run, docs/original_comparison.md)
		auto people = std::stable_partition(_byPosition.begin() + a, _byPosition.begin() + b, [this](const std::pair<uint32_t, int> &e) { return objects[e.second].actor < 0; });
		std::reverse(people, _byPosition.begin() + b); // (of people on one square the highest numbered was put there last: seen on a stacked party in the running originals)
		a = b;
	}
	return true;
}

void World::objectsAt(int x, int y, int z, std::vector<int> &out) const {
	out.clear();
	uint32_t key = positionKey(x & 0x3FF, y & 0x3FF, z);
	auto it = std::lower_bound(_byPosition.begin(), _byPosition.end(), std::make_pair(key, -1));
	for (; it != _byPosition.end() && it->first == key; ++it)
		out.push_back(it->second);
}

bool World::portrait(int actor, Bytes &pixels) const {
	if (game != GameId::Ultima6) {
		// MDFACES.LZC: item = actor number (the Avatar's is 0 for a woman and 1 for a man); FACES.LZC: item = actor number - 1; the picture is a shape 4 / 8 bytes into the item
		LibN lib;
		Bytes item;
		int n = game == GameId::MartianDreams ? (actor == 1 ? (actors.globals.size() > 0x37 && actors.globals[0x36] ? 0 : 1) : actor) : actor - 1;
		if (n < 0 || !lib.load(faces, true) || !lib.present(n) || !lib.get(n, item))
			return false;
		size_t skip = game == GameId::MartianDreams ? 4 : 8;
		Shape s;
		if (item.size() <= skip || !s.load(&item[skip], item.size() - skip))
			return false;
		pixels = s.pixels;
		for (uint8_t &p : pixels)
			if (p == Shape::TRANSPARENT)
				p = 0;
		portraitW = s.width;
		portraitH = s.height;
		return true;
	}
	portraitW = 56;
	portraitH = 64;
	int k = actorObject(actor);
	int type = k >= 0 ? objects[k].type : 0;
	int avatar = actors.globals.size() > 0x81 ? actors.globals[0x81] : 0; // objlist +0x1C72
	PortraitRef ref;
	if (!Portrait::locate(actor, type, avatar, ref))
		return false;
	return Portrait::decode(portraits[ref.file == 'A' ? 0 : ref.file == 'B' ? 1 : 2], ref.item, pixels);
}

// sub_1F548 (Martian Dreams): the landscape of MDBACK.LZC that the table at ds:0AF4 gives for the person (a nibble each; the ones above 0x79 take a random one, the first here) is drawn at
// (x + 1, y + 2) and the face of MDFACES.LZC over it at (x, y + 2); both are shapes at their hot spots
bool World::mdPortrait(int actor, Shape &back, Shape &face) const {
	static const uint8_t BACK[64] = {0x22, 0x17, 0x50, 0x00, 0x00, 0x00, 0x00, 0x00, 0x56, 0x27, 0x00, 0x00, 0x55, 0x45, 0x70, 0x00, 0x53, 0x25, 0x45, 0x15, 0x17, 0x37, 0x45, 0x32, 0x24, 0x53, 0x21, 0x42, 0x13,
	                                 0x66, 0x61, 0x20, 0x67, 0x23, 0x15, 0x60, 0x00, 0x00, 0x00, 0x00, 0x37, 0x45, 0x32, 0x24, 0x75, 0x73, 0x50, 0x12, 0x51, 0x02, 0x65, 0x61, 0x45, 0x46, 0x31, 0x00, 0x24, 0x77,
	                                 0x06, 0x50, 0x00, 0x6D, 0x64, 0x66};
	LibN lib;
	Bytes item;
	int n = actor == 1 ? (actors.globals.size() > 0x37 && actors.globals[0x36] ? 0 : 1) : actor;
	if (n < 0 || !lib.load(faces, true) || !lib.present(n) || !lib.get(n, item) || item.size() <= 4 || !face.load(&item[4], item.size() - 4))
		return false;
	const int b = actor > 0x79 ? 0 : (BACK[actor >> 1] >> ((actor & 1) ? 0 : 4)) & 15;
	LibN back2;
	Bytes bitem;
	if (!back2.load(mdBack, true) || !back2.present(b) || !back2.get(b, bitem) || bitem.size() <= 4 || !back.load(&bitem[4], bitem.size() - 4))
		back.width = back.height = 0;
	return true;
}

// sub_39003 / sub_391AD (Savage Empire): the backdrop is item 0xA underground at level 3, 9 above ground levels, else the one the table of 27 rectangles at ds:2699 gives for the place
// (the last covers everything), plus 4 from 18:01 to 5:59 when it is below 5; it is drawn at (x + 1, y + 1) and the face of FACES.LZC (item = actor - 1) at (x, y)
bool World::sePortrait(int actor, int minuteOfDay, Shape &back, Shape &face) const {
	static const int RECTS[27][5] = {{488, 520, 647, 607, 4}, {224, 608, 263, 647, 12}, {320, 192, 391, 239, 12}, {360, 536, 415, 575, 12}, {656, 792, 711, 847, 12}, {392, 264, 439, 319, 12},
	                                 {976, 304, 1015, 359, 12}, {544, 288, 607, 351, 12}, {552, 96, 607, 143, 12}, {240, 168, 775, 303, 1}, {504, 64, 599, 143, 1}, {472, 320, 519, 359, 1},
	                                 {832, 232, 1023, 479, 1}, {304, 304, 359, 423, 1}, {360, 464, 521, 551, 1}, {88, 616, 144, 680, 1}, {280, 64, 319, 119, 1}, {640, 784, 671, 807, 1},
	                                 {352, 248, 543, 423, 11}, {560, 352, 711, 487, 11}, {256, 72, 351, 167, 11}, {376, 256, 456, 303, 11}, {288, 176, 319, 223, 11}, {424, 120, 495, 183, 11},
	                                 {168, 568, 256, 639, 11}, {328, 552, 447, 647, 11}, {0, 0, 1023, 1023, 2}};
	const int k = actorObject(actor);
	if (k < 0)
		return false;
	const int x = objects[k].x, y = objects[k].y, z = objects[k].z;
	int item = 0x10;
	if (z == 3) {
		item = 10;
	} else if (z > 0) {
		item = 9;
	} else {
		for (const auto &r : RECTS)
			if (r[0] < x && r[1] < y && r[2] > x && r[3] > y) {
				item = r[4];
				break;
			}
		if ((minuteOfDay >= 0x439 || minuteOfDay <= 0x167) && item < 5)
			item += 4;
	}
	LibN lib;
	Bytes data;
	int n = actor < 0x40 ? actor - 1 : actor < 0x98 ? (actor - 0x40) / 4 + 0x40 : -1;
	if (n < 0 || !lib.load(faces, true) || !lib.present(n) || !lib.get(n, data) || data.size() <= 8 || !face.load(&data[8], data.size() - 8))
		return false;
	LibN lib2;
	Bytes bitem;
	if (!lib2.load(seBack, true) || !lib2.present(item) || !lib2.get(item, bitem) || bitem.size() <= 8 || !back.load(&bitem[8], bitem.size() - 8))
		back.width = back.height = 0;
	return true;
}

bool World::seConversationFrame(Shape &frame) const {
	LibN lib;
	Bytes item;
	return lib.load(seBack, true) && lib.present(0) && lib.get(0, item) && item.size() > 8 && frame.load(&item[8], item.size() - 8);
}

bool World::mdConversationFrame(Shape &frame) const {
	LibN lib;
	Bytes item;
	return lib.load(mdScreen, true) && lib.present(1) && lib.get(1, item) && item.size() > 4 && frame.load(&item[4], item.size() - 4);
}

// sub_1FA0B: item 1 of MDINV.LZC for type 0x126, 2 for 0x127, the type less 0x156 for 0x156-0x166, else 0x11
bool World::mdDoll(int type, Shape &doll) const {
	const int n = type == 0x126 ? 1 : type == 0x127 ? 2 : type >= 0x156 && type <= 0x166 ? type - 0x156 : 0x11;
	LibN lib;
	Bytes item;
	return lib.load(mdInv, true) && lib.present(n) && lib.get(n, item) && item.size() > 4 && doll.load(&item[4], item.size() - 4);
}

void World::setQuantity(Obj &o, int q) const {
	o.quantity = q & 0xFF;
	if (o.type == 0x58)
		o.quality = (q >> 8) & 0xFF; // gold keeps a word
}

bool World::isStackable(int type) const {
	return Describe::quantityKind(*this, type) != 0;
}

// Gives the objects that came into somebody's hands since the last look a stamp (the first look is the baseline: everything is as loaded).
void World::noteLocations() const {
	const bool baseline = _locSeen.empty();
	_locSeen.resize(objects.size(), 0xFFFFFFFFu);
	_stamp.resize(objects.size(), 0);
	for (size_t i = 0; i < objects.size(); ++i) {
		int loc = objects[i].deleted ? 0xFE : objects[i].location();
		if (game == GameId::Ultima6 && loc == ObjRecord::READIED) // (readying changes a flag of Ultima VI's thing, not its place in the list: compared with the running original)
			loc = ObjRecord::IN_INVENTORY;
		const bool held = loc != ObjRecord::ON_MAP && loc != 0xFE;
		const uint32_t seen = (uint32_t)loc | (held ? (uint32_t)(objects[i].parent + 1) << 8 : 0);
		if (_locSeen[i] == seen)
			continue;
		if (!baseline && held)
			_stamp[i] = ++_stampCounter;
		_locSeen[i] = seen;
	}
}

void World::newestFirst(std::vector<int> &list) const {
	noteLocations();
	std::stable_sort(list.begin(), list.end(), [this](int a, int b) { return _stamp[a] > _stamp[b]; });
}

void World::inventory(int actor, std::vector<int> &out, bool nested) const {
	out.clear();
	noteLocations();
	std::vector<int> owners;
	for (size_t i = 0; i < objects.size(); ++i) {
		const Obj &o = objects[i];
		if (o.deleted || o.location() == ObjRecord::ON_MAP || o.location() == ObjRecord::IN_CONTAINER)
			continue;
		if (o.parent == actor) {
			out.push_back((int)i);
			owners.push_back((int)i);
		}
	}
	std::stable_sort(out.begin(), out.end(), [this](int a, int b) { return _stamp[a] > _stamp[b]; });
	if (!nested)
		return;
	// containers inside: objects whose location is "container" and whose parent is an object already collected
	bool grew = true;
	std::vector<bool> taken(objects.size(), false);
	for (int i : out)
		taken[i] = true;
	while (grew) {
		grew = false;
		for (size_t i = 0; i < objects.size(); ++i) {
			const Obj &o = objects[i];
			if (taken[i] || o.deleted || o.location() != ObjRecord::IN_CONTAINER || o.parent < 0)
				continue;
			if (o.parent < (int)taken.size() && taken[o.parent]) {
				out.push_back((int)i);
				taken[i] = true;
				grew = true;
			}
		}
	}
}

// sub_1D8B1: block-3 weight times the quantity (gold and the reagents, the nine types of ds:081F, divided by ten); 255 means "cannot be moved" (10000)
bool World::script(int actor, ConverseScript &out) const {
	if (game == GameId::Ultima6) {
		int k = actorObject(actor);
		ConverseRef ref;
		return ConverseScript::locate(actor, k >= 0 ? objects[k].type : 0, ref) && out.load(converse[ref.second ? 1 : 0], ref.item);
	}
	// the scripts of TALK.LZC carry their actor number in their second byte (the items are not numbered by actor in Savage Empire); the first item of Martian Dreams is a batch file
	LibN lib;
	Bytes item;
	if (actor <= 0 || actor >= ObjList::ACTORS || !lib.load(talk, true))
		return false;
	if (_talkItem.empty()) {
		_talkItem.assign(ObjList::ACTORS, -1);
		for (size_t i = 0; i < lib.count(); ++i)
			if (lib.present(i) && lib.get(i, item) && item.size() > 2 && item[0] == ConverseScript::SIDENT && _talkItem[item[1]] < 0)
				_talkItem[item[1]] = (int)i;
	}
	return _talkItem[actor] >= 0 && lib.get(_talkItem[actor], item) && out.fromBytes(item);
}

bool World::mdMapItem(int n, Bytes &out) const {
	LibN lib;
	return n >= 0 && !mdMap.empty() && lib.load(mdMap, true) && lib.present((size_t)n) && lib.get((size_t)n, out);
}

bool World::mdMidgameItem(int file, int n, Bytes &out) const {
	LibN lib;
	return file >= 0 && file < 15 && n >= 0 && !mdMidgame[file].empty() && lib.load(mdMidgame[file], true) && lib.present((size_t)n) && lib.get((size_t)n, out);
}

bool World::mdDreamItem(int n, Bytes &out) const {
	LibN lib;
	return n >= 0 && !mdDream.empty() && lib.load(mdDream, true) && lib.present((size_t)n) && lib.get((size_t)n, out);
}

std::string World::mdTextItem(int n) const {
	LibN lib;
	Bytes item;
	if (n < 0 || mdText.empty() || !lib.load(mdText, true) || !lib.present((size_t)n) || !lib.get((size_t)n, item))
		return "";
	return std::string(item.begin(), item.end());
}

bool World::resurrect(int dead) {
	if (dead <= 0 || dead >= ObjList::ACTORS || !(actors.status[dead] & 0x10))
		return false;
	// sub_22B02 (after actor_restore_from_body): not dead, one hit point, the magic points of its kind, the conditions (the low bits of the status: protected, paralysed, asleep, poisoned) cleared,
	// and, below a karma of 98, the experience cut to karma / 100 of what it was
	if (game == GameId::Ultima6) {
		actors.status[dead] = (uint8_t)(actors.status[dead] & 0xE0 & ~0x10);
		actors.hp[dead] = 1;
		actors.unknown13f1[dead] = (uint8_t)ActorStats::maxMagic(*this, dead);
		if (actors.globals.size() > 8 && actors.globals[8] < 0x62)
			actors.exp[dead] = (uint16_t)((uint32_t)actors.exp[dead] * actors.globals[8] / 100);
	} else {
		actors.status[dead] &= ~0x10;
		actors.hp[dead] = (uint8_t)ActorStats::maxHealth(*this, dead);
	}
	if (!(actors.status[dead] & 0x80))
		actors.worktype[dead] = 0x81;
	int ak = actorObject(dead);
	for (size_t b = 0; b < objects.size(); ++b) {
		int bt = objects[b].type;
		if (objects[b].deleted || !(bt == 339 || bt == 0x154 || bt == 0x155 || bt == 0x162) || objects[b].quality != dead || !objects[b].onMap())
			continue;
		if (ak >= 0) { // the actor stands where the body lay, in its own shape again (sub_1B112)
			Obj &o = objects[ak];
			o.deleted = false;
			o.status = (uint8_t)(o.status & ~ObjRecord::LOCATION_MASK);
			o.x = objects[b].x;
			o.y = objects[b].y;
			o.z = objects[b].z;
			o.type = actors.baseObjFrame[dead] & 0x3FF;
			o.frame = (uint8_t)(actors.baseObjFrame[dead] >> 10);
			if (game == GameId::Ultima6 && canEnter) {
				// sub_22B02 (22B80-22CFC): the first square, going round the body at 1, 2, 3 and 4 squares (the four sides in turn for each step along them: the top from the left, the left from the
				// top, the bottom from the right, the right from the bottom) where it may stand; the body's own square if there is none
				int mask = o.z == 0 ? 0x3FF : 0xFF, bx = o.x, by = o.y;
				bool found = false;
				for (int d = 1; d < 5 && !found; ++d)
					for (int v = 0; v < 2 * d + 1 && !found; ++v) {
						const int cand[4][2] = {{bx - d + v, by - d}, {bx - d, by - d + v}, {bx + d - v, by + d}, {bx + d, by + d - v}};
						for (const auto &c : cand) {
							int cx = c[0] & mask, cy = c[1] & mask;
							if (canEnter(ak, cx, cy, o.z)) {
								o.x = (uint16_t)cx;
								o.y = (uint16_t)cy;
								found = true;
								break;
							}
						}
					}
			}
			addToMap(ak);
		}
		for (size_t i = 0; i < objects.size(); ++i)
			if (!objects[i].deleted && objects[i].location() == ObjRecord::IN_CONTAINER && objects[i].parent == (int)b) {
				// (the thing 0x4C is held in the hand again, the rest in the pack)
				objects[i].status = (uint8_t)((objects[i].status & ~ObjRecord::LOCATION_MASK) | (objects[i].type == 0x4C ? ObjRecord::READIED : ObjRecord::IN_INVENTORY));
				objects[i].parent = dead;
			}
		deleteObject((int)b);
		break;
	}
	if (actors.status[dead] & 0x80)
		joinParty(dead); // a member of the party who died comes back into it (sub_22B02 ends with join_party)
	return true;
}

// sub_1EF66: the actor is added to the roster with its name (13 letters at most) and the party flag; it follows (worktype 1) and, once resurrected or joined, fights in the front line
// (objlist +0x12F1 = 3); a Gargoyle figure of type 0x188 becomes 0x182
int World::joinParty(int actor) {
	for (int i = 0; i < actors.partySize; ++i)
		if (actors.partyRoster[i] == actor)
			return 3;
	if (actors.partySize >= 8 || actors.partySize >= ObjList::PARTY_NAMES)
		return 2;
	int i = actors.partySize++;
	actors.partyRoster[i] = (uint8_t)actor;
	ConverseScript s;
	std::string name = this->script(actor, s) ? s.name() : "";
	std::replace(name.begin(), name.end(), '_', '.');
	std::memset(actors.partyNames[i], 0, ObjList::NAME_SIZE);
	std::memcpy(actors.partyNames[i], name.data(), std::min<size_t>(name.size(), ObjList::NAME_SIZE - 1));
	actors.status[actor] |= 0x80;
	if (!(actors.status[actor] & 0x60))
		actors.status[actor] = (uint8_t)((actors.status[actor] & 0x9F) | 0x40);
	actors.worktype[actor] = 1;
	if (game == GameId::Ultima6) {
		actors.unknown12f1[actor] = 3;
	} else { // the spin-offs' join (sub_56895, sub_1FB60): the flag goes, the combat mode is Assault
		actors.unknown12f1[actor] &= 0x7F;
		actors.unknown13f1[actor] = 8;
	}
	int k = actorObject(actor);
	if (k >= 0 && objects[k].type == 0x188)
		objects[k].type = 0x182;
	return 0;
}

std::string World::bookText(int n) const {
	if (n < 1 || n > 128 || book.size() < 256)
		return "";
	size_t off = book[(n - 1) * 2] | (book[(n - 1) * 2 + 1] << 8);
	std::string out;
	for (size_t i = off; i < book.size() && book[i]; ++i)
		out += (char)book[i];
	return out;
}

int World::weightOfType(int type, int quantity) const {
	int w = flags.block3[type & (TileFlags::BLOCK3 - 1)];
	if (isStackable(type) && quantity)
		w *= quantity;
	else if (isStackable(type))
		w *= 1;
	if (game == GameId::MartianDreams) {
		// sub_30F0D / sub_2031E: the types of ds:0DB2 weigh a tenth
		static const uint16_t TENTH[18] = {0x39, 0x3A, 0x3B, 0x3C, 0x3F, 0x40, 0x5B, 0x5D, 0x5C, 0x6B, 0x83, 0x49, 0x4A, 0x4B, 0x4D, 0x14B, 0x18, 0x84};
		for (uint16_t t : TENTH)
			if (t == type)
				w /= 10;
	} else if (game == GameId::SavageEmpire) {
		// zero_weight_ok (1E6B2): the seventeen types of ds:08DF weigh a tenth
		static const uint16_t TENTH[17] = {0x29, 0x36, 0x37, 0x38, 0x47, 0x40, 0x49, 0x4A, 0x7B, 0x81, 0x82, 0x86, 0xBF, 0x45, 0x78, 0x48, 0x30};
		for (uint16_t t : TENTH)
			if (t == type)
				w /= 10;
	} else if (type == 0x58 || (type >= 0x41 && type <= 0x48))
		w /= 10;
	if (w == 0xFF)
		w = 10000;
	return w;
}

int World::weightOf(int index) const {
	return weightOfType(objects[index].type, quantityOf(objects[index]));
}

// sub_1D957: what the things inside an object weigh
int World::moveCost(int x, int y, int z) const {
	int mask = z == 0 ? 0x3FF : 0xFF;
	int cost = 5;
	int f = flags.flags1[map.tile(z, x & mask, y & mask) & (TileFlags::TILES - 1)];
	if (!(f & 2))
		cost += f >> 4;
	std::vector<int> here;
	objectsAt(x & mask, y & mask, z, here);
	for (int i : here) {
		const Obj &o = objects[i];
		int g = flags.flags1[(baseTile.firstTile[o.type] + o.frame) & (TileFlags::TILES - 1)];
		if (!(g & 2))
			cost += g >> 4;
	}
	return cost;
}

void World::spendMoves(int actor, int cost) {
	int k = actorObject(actor);
	if (k >= 0 && objects[k].type == 0x1AF)
		cost >>= 1; // a horse
	if (cost < 1)
		cost = 1;
	actors.moves[actor] = (uint8_t)(actors.moves[actor] - cost);
}

int World::contentsWeight(int index) const {
	int total = 0;
	for (size_t i = 0; i < objects.size(); ++i) {
		const Obj &o = objects[i];
		if (!o.deleted && o.location() == ObjRecord::IN_CONTAINER && o.parent == index)
			total += weightOf((int)i) + contentsWeight((int)i);
	}
	return total;
}

// sub_1D998: worn things count their bare type weight, everything else carried its weight with its contents
int World::carriedWeight(int actor) const {
	std::vector<int> inv;
	inventory(actor, inv, false);
	int total = 0;
	for (int i : inv) {
		if (objects[i].location() == ObjRecord::READIED)
			total += flags.block3[objects[i].type & (TileFlags::BLOCK3 - 1)];
		else
			total += weightOf(i) + contentsWeight(i);
	}
	return total;
}

int World::addToInventory(int actor, int type, int quality, int quantity) {
	bool stack = isStackable(type);
	if (stack) {
		std::vector<int> inv;
		inventory(actor, inv, false);
		for (int i : inv) {
			Obj &o = objects[i];
			if (o.type == type && o.frame == 0 && o.location() == ObjRecord::IN_INVENTORY) {
				int q = quantityOf(o) + quantity;
				setQuantity(o, q);
				return i;
			}
		}
	}
	Obj o;
	o.status = ObjRecord::IN_INVENTORY | 0x01; // carried, may be taken
	o.x = o.y = 0;
	o.z = 0;
	o.type = type;
	o.frame = 0;
	o.actor = -1;
	o.parent = actor;
	o.quantity = 1;
	o.quality = (uint8_t)quality; // (it was left undefined for a stack: whatever the stack held in memory)
	if (stack)
		setQuantity(o, quantity);
	objects.push_back(o);
	return (int)objects.size() - 1;
}

int World::removeFromInventory(int actor, int type, int quality, int quantity) {
	std::vector<int> inv;
	inventory(actor, inv);
	int taken = 0;
	for (int i : inv) {
		Obj &o = objects[i];
		if (o.type != type || (quality && o.quality != quality && !isStackable(type)))
			continue;
		int have = quantityOf(o);
		int take = quantity <= 0 ? have : std::min(have, quantity - taken);
		if (take <= 0)
			break;
		if (take >= have)
			deleteObject(i);
		else {
			setQuantity(o, have - take);
		}
		taken += take;
		if (quantity > 0 && taken >= quantity)
			break;
	}
	return taken;
}

void World::deleteObject(int index) {
	Obj &o = objects[index];
	if (o.onMap()) {
		auto it = std::find(_byPosition.begin(), _byPosition.end(), std::make_pair(positionKey(o.x, o.y, o.z), index));
		if (it != _byPosition.end())
			_byPosition.erase(it);
	}
	o.deleted = true;
}

// APPROX(41): not the original's exact behaviour, see docs/approximations.md
bool World::save(const std::string &saveDir) {
	// bring the actors' arrays up to date with their bodies
	for (int a = 0; a < ObjList::ACTORS; ++a) {
		int k = _actorObject.empty() ? -1 : _actorObject[a];
		if (k < 0)
			continue;
		const Obj &o = objects[k];
		actors.objStatus[a] = o.status;
		actors.setPosition(a, o.x, o.y, o.z);
		actors.objFrame[a] = (uint16_t)(o.type | (o.frame << 10));
		actors.objQuantity[a] = (uint16_t)(o.quantity | (o.quality << 8));
	}
	Bytes list;
	actors.save(list);
	if (game != GameId::Ultima6 && _spinoffExtra.size() == 0x100 && list.size() >= 0x14F1)
		list.insert(list.begin() + 0x14F1, _spinoffExtra.begin(), _spinoffExtra.end());
	if (!writeFile(joinPath(saveDir, "OBJLIST"), list))
		return false;

	// which block each object goes to: 0-63 surface (row * 8 + col), 64-68 dungeon levels
	std::vector<int> block(objects.size(), -1);
	auto blockOfPosition = [](int x, int y, int z) { return z == 0 ? (y >> 7) * 8 + (x >> 7) : 63 + z; };
	std::function<int(size_t)> resolve = [&](size_t i) -> int {
		if (block[i] >= 0)
			return block[i];
		const Obj &o = objects[i];
		int b = 0;
		if (o.location() == ObjRecord::ON_MAP) {
			b = blockOfPosition(o.x, o.y, o.z);
		} else if (o.location() == ObjRecord::IN_CONTAINER) {
			b = o.parent >= 0 ? resolve((size_t)o.parent) : 0;
		} else {
			int k = o.parent >= 0 && o.parent < ObjList::ACTORS ? _actorObject[o.parent] : -1;
			b = k >= 0 ? blockOfPosition(objects[k].x, objects[k].y, objects[k].z) : 0;
		}
		return block[i] = b;
	};
	std::vector<std::vector<size_t>> members(64 + MapData::DUNGEON_LEVELS);
	for (size_t i = 0; i < objects.size(); ++i) {
		const Obj &o = objects[i];
		if (o.deleted || o.actor >= 0)
			continue;
		int b = resolve(i);
		if (b >= 0 && b < (int)members.size())
			members[b].push_back(i);
	}
	for (size_t b = 0; b < members.size(); ++b) {
		std::vector<size_t> &m = members[b];
		// the file holds the chain of the original: the top thing of a square first (see load): the things of a square change places among the ones that they occupy
		{
			std::map<uint32_t, std::vector<size_t>> slots; // position -> places in m
			for (size_t n = 0; n < m.size(); ++n) {
				const Obj &o = objects[m[n]];
				if (o.onMap())
					slots[positionKey(o.x, o.y, o.z)].push_back(n);
			}
			std::vector<int> here;
			for (auto &s : slots) {
				if (s.second.size() < 2)
					continue;
				const Obj &o0 = objects[m[s.second[0]]];
				objectsAt(o0.x, o0.y, o0.z, here);
				std::vector<size_t> order; // the things of the block, bottom first
				for (int k : here)
					if (std::find(m.begin(), m.end(), (size_t)k) != m.end())
						order.push_back((size_t)k);
				if (order.size() != s.second.size())
					continue;
				for (size_t n = 0; n < order.size(); ++n)
					m[s.second[n]] = order[order.size() - 1 - n];
			}
		}
		// the things of a pack or a container are written in the order they are listed (a load lists them as the file has them): they change places among the ones that they occupy
		{
			std::map<std::pair<bool, int>, std::vector<size_t>> holders; // (in a container, holder) -> places in m
			for (size_t n = 0; n < m.size(); ++n) {
				const Obj &o = objects[m[n]];
				if (!o.onMap())
					holders[{o.location() == ObjRecord::IN_CONTAINER, o.parent}].push_back(n);
			}
			for (auto &h : holders) {
				std::vector<int> list;
				for (size_t n : h.second)
					list.push_back((int)m[n]);
				newestFirst(list);
				for (size_t n = 0; n < list.size(); ++n)
					m[h.second[n]] = (size_t)list[n];
			}
		}
		std::vector<int> indexInBlock(objects.size(), -1);
		for (size_t n = 0; n < m.size(); ++n)
			indexInBlock[m[n]] = (int)n;
		Bytes out(2 + m.size() * ObjBlock::RECORD_SIZE, 0);
		out[0] = m.size() & 0xFF;
		out[1] = (m.size() >> 8) & 0xFF;
		for (size_t n = 0; n < m.size(); ++n) {
			const Obj &o = objects[m[n]];
			uint8_t *r = &out[2 + n * ObjBlock::RECORD_SIZE];
			int x = o.x, y = o.y, z = o.z;
			if (o.location() == ObjRecord::IN_CONTAINER) {
				x = o.parent >= 0 ? indexInBlock[o.parent] : 0;
				y = z = 0;
			} else if (o.location() != ObjRecord::ON_MAP) {
				x = o.parent;
				y = z = 0;
			}
			r[0] = o.status;
			r[1] = x & 0xFF;
			r[2] = (uint8_t)(((x >> 8) & 0x03) | ((y & 0x3F) << 2));
			r[3] = (uint8_t)(((y >> 6) & 0x0F) | ((z & 0x0F) << 4));
			r[4] = (o.type | (o.frame << 10)) & 0xFF;
			r[5] = (o.type | (o.frame << 10)) >> 8;
			r[6] = o.quantity;
			r[7] = o.quality;
		}
		if (b == 0 && !stowed.empty()) {
			// the skiffs and rafts stowed in the ship are things carried by the vehicle actor 0 (the original's children of it)
			for (const auto &sw : stowed) {
				uint16_t tf = (uint16_t)(sw.first | (sw.second << 10));
				uint8_t rec[ObjBlock::RECORD_SIZE] = {(uint8_t)ObjRecord::IN_INVENTORY, 0, 0, 0, (uint8_t)(tf & 0xFF), (uint8_t)(tf >> 8), 1, 0};
				out.insert(out.end(), rec, rec + ObjBlock::RECORD_SIZE);
			}
			size_t count = (out.size() - 2) / ObjBlock::RECORD_SIZE;
			out[0] = count & 0xFF;
			out[1] = (count >> 8) & 0xFF;
		}
		std::string name = b < 64 ? ObjBlock::surfaceFileName((int)(b % 8), (int)(b / 8)) : ObjBlock::dungeonFileName((int)(b - 63));
		if (!writeFile(joinPath(saveDir, name), out))
			return false;
	}
	return true;
}

void World::addToMap(int index) {
	const Obj &o = objects[index];
	std::pair<uint32_t, int> e(positionKey(o.x, o.y, o.z), index);
	auto at = std::upper_bound(_byPosition.begin(), _byPosition.end(), e,
							   [](const std::pair<uint32_t, int> &a, const std::pair<uint32_t, int> &b) { return a.first < b.first; });
	_byPosition.insert(at, e);
}

int World::addActor(int actor, int type, int x, int y, int z) {
	Obj o;
	o.status = 0;
	o.x = (uint16_t)x;
	o.y = (uint16_t)y;
	o.z = (uint8_t)z;
	o.type = (uint16_t)type;
	o.frame = 0;
	o.quantity = 1;
	o.quality = 0;
	o.actor = actor;
	o.parent = -1;
	objects.push_back(o);
	int k = (int)objects.size() - 1;
	_actorObject[actor] = k;
	actors.objFrame[actor] = (uint16_t)type; // (sub_1AA00: the picture, and the one it returns to when it wakes)
	actors.baseObjFrame[actor] = (uint16_t)type;
	addToMap(k);
	return k;
}

void World::moveObject(int index, int x, int y, int z) {
	Obj &o = objects[index];
	if (o.onMap()) {
		auto it = std::find(_byPosition.begin(), _byPosition.end(), std::make_pair(positionKey(o.x, o.y, o.z), index));
		if (it != _byPosition.end())
			_byPosition.erase(it);
	}
	int fromX = o.x, fromY = o.y;
	o.x = x;
	o.y = y;
	o.z = z;
	if (o.onMap()) {
		std::pair<uint32_t, int> e(positionKey(o.x, o.y, o.z), index);
		auto at = std::upper_bound(_byPosition.begin(), _byPosition.end(), e,
								   [](const std::pair<uint32_t, int> &a, const std::pair<uint32_t, int> &b) { return a.first < b.first; });
		_byPosition.insert(at, e);
		if (game == GameId::Ultima6 && o.actor >= 0 && (o.type == 0x176 || o.type == 0x19B || o.type >= 0x1AA)) // put_thing_on_square: its pieces go with it
			moveParts(index, fromX, fromY, false);
		if (game == GameId::Ultima6 && o.actor >= 0 && o.type == 0x177)
			updateSlimeFrames();
		if (game == GameId::Ultima6 && o.actor >= 0 && o.type == 0x19D && (fromX != o.x || fromY != o.y))
			moveSerpentPieces(index, fromX, fromY, false);
	}
}

// sub_1A62D: for each of the eight directions (the giant's pieces) or the four it points to (the flags 0x80 north, 0x40 east, 0x20 south, 0x10 west of the tile of its picture, and the
// dragon's), the piece on the square next to where the creature was is looked for among the things there: for the giant one of type 0x1A9 whose frame / 4 is that direction, for the dragon one
// of type 0x19B whose frame is the one the table at ds:17CE gives for the way the head faces, for the others one of the creature's own type (not a person) whose tile points back. It goes
// to the same side of where the creature is now.
void World::moveSerpentPieces(int head, int oldX, int oldY, bool remove) {
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	static const uint8_t KEEP[16] = {127, 0, 191, 0, 223, 0, 239, 0, 7, 5, 12, 3, 9, 11, 0, 1};      // ds:0747
	static const uint8_t JOIN[16] = {0, 7, 5, 12, 3, 9, 11, 0, 1, 13, 8, 0, 10, 0, 0, 0};            // ds:074E
	const int mask = objects[head].z == 0 ? 0x3FF : 0xFF, z = objects[head].z, actor = objects[head].actor;
	auto flagsOf = [&](int frame) { return (int)flags.flags1[(baseTile.firstTile[0x19D] + frame) & (TileFlags::TILES - 1)]; };
	auto towards = [&](int f, int keep) { // the side a tile's flags point to: the direction its neighbour lies back
		return (f & 0x80) ? 4 : (f & 0x40) ? 6 : (f & 0x20) ? 0 : (f & 0x10) ? 2 : keep;
	};
	int hflags = flagsOf(objects[head].frame);
	int back = towards(hflags, 0), face = back;
	if (objects[head].x > oldX) {
		face = 2;
		hflags |= 0x40;
	} else if (objects[head].x < oldX) {
		face = 6;
		hflags |= 0x10;
	} else if (objects[head].y > oldY) {
		face = 4;
		hflags |= 0x20;
	} else if (objects[head].y < oldY) {
		face = 0;
		hflags |= 0x80;
	}
	objects[head].frame = (uint8_t)face;
	int seq = objects[head].quality + 1, px = oldX, py = oldY, last = head, second = head, lastFrame = 0;
	for (;;) {
		std::vector<int> there;
		objectsAt((px - DX[back]) & mask, (py - DY[back]) & mask, z, there);
		int found = -1;
		for (int i : there)
			if (objects[i].actor < 0 && objects[i].type == 0x19D && objects[i].quality == (seq & 0xFF) && objects[i].quantity == (actor & 0xFF)) {
				found = i;
				break;
			}
		if (found < 0)
			break;
		second = last;
		last = found;
		lastFrame = objects[found].frame;
		++seq;
		objects[found].quality = (uint8_t)seq;
		px = objects[found].x;
		py = objects[found].y;
		back = towards(flagsOf(objects[found].frame) & KEEP[back], back);
		if (remove)
			deleteObject(found);
		if ((lastFrame & 0xF) < 8)
			break;
	}
	if (remove)
		return;
	if (second != head) { // the piece before the last becomes the end of the body
		int f = flagsOf(objects[second].frame) & KEEP[(lastFrame & 0xF) ^ 5];
		if (f & 0x80)
			objects[second].frame = 1;
		else if (f & 0x40)
			objects[second].frame = 3;
		else if (f & 0x20)
			objects[second].frame = 5;
		else if (f & 0x10)
			objects[second].frame = 7;
	}
	if (last != head) { // the last piece goes to the square the head left and joins on to it
		objects[last].frame = second != head ? JOIN[(hflags >> 4) & 15] : (uint8_t)(objects[head].frame + 1);
		moveObject(last, oldX, oldY, z);
		objects[last].quality = (uint8_t)(objects[head].quality + 1);
	}
}

void World::updateSlimeFrames() {
	static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
	auto slimeAt = [&](int x, int y, int z) { // first_living_actor_at from 0xE0, the first of the type
		for (int a = 0xE0; a < ObjList::ACTORS; ++a) {
			int k = actorObject(a);
			if (k < 0 || objects[k].deleted || (actors.status[a] & 0x10) || !objects[k].onMap())
				continue;
			if (objects[k].x == x && objects[k].y == y && objects[k].z == z && objects[k].type == 0x177)
				return true;
		}
		return false;
	};
	for (int a = 0xE0; a < ObjList::ACTORS; ++a) {
		int k = actorObject(a);
		if (k < 0 || objects[k].deleted || objects[k].type != 0x177 || (actors.status[a] & 0x10))
			continue;
		const int mask = objects[k].z == 0 ? 0x3FF : 0xFF;
		int bits = 0;
		for (int d = 0; d < 4; ++d)
			if (slimeAt((objects[k].x + DX[d]) & mask, (objects[k].y + DY[d]) & mask, objects[k].z))
				bits |= 1 << d;
		objects[k].frame = (uint8_t)bits;
	}
}

void World::moveParts(int head, int fromX, int fromY, bool remove) {
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	static const uint8_t SIDE[8] = {0x80, 0, 0x40, 0, 0x20, 0, 0x10, 0};
	static const uint8_t DRAGON[16] = {8, 32, 16, 24, 26, 10, 34, 18, 20, 28, 12, 36, 38, 22, 30, 14};
	const Obj h = objects[head];
	const int want = h.type == 0x176 ? 0x1A9 : h.type;
	const int mask = h.z == 0 ? 0x3FF : 0xFF;
	auto flagsOf = [&](int type, int frame) { return flags.flags1[(baseTile.firstTile[type & (BaseTile::TYPES - 1)] + frame) & (TileFlags::TILES - 1)]; };
	const int headFlags = flagsOf(h.type, h.frame);
	for (int d = 0; d < 8; ++d) {
		if (want != 0x1A9 && ((d & 1) || !(SIDE[d] & headFlags)))
			continue;
		std::vector<int> there;
		objectsAt((fromX + DX[d]) & mask, (fromY + DY[d]) & mask, h.z, there);
		int found = -1;
		for (int i : there) {
			const Obj &c = objects[i];
			if (i == head)
				continue;
			if (want == 0x19B) {
				if (c.type == 0x19B && (c.frame & 0x3E) == DRAGON[(d >> 1) + ((h.frame & 6) << 1)]) {
					found = i;
					break;
				}
			} else if (c.actor < 0 && c.type == want) {
				if (want == 0x1A9 ? (c.frame >> 2) == d : (flagsOf(c.type, c.frame) & SIDE[d ^ 4]) != 0) {
					found = i;
					break;
				}
			}
		}
		if (found < 0)
			continue;
		if (remove)
			deleteObject(found);
		else
			moveObject(found, (h.x + DX[d]) & mask, (h.y + DY[d]) & mask, h.z);
	}
}

// The path of one bolt of sub_37CBD: a straight line of pixels (16 to a square) from the middle of the start square to the middle of the goal square. Squares are
// collected in order until one lies beyond the reach (the distance table at ds:196C, at most `reach`) or blocks the bolt: flags2 bit 0x20 on the terrain (but not on a square
// next to the start whose terrain has bit 8 as well) or on any thing there, the far halves of double-sized things included (sub_19A8x's parts). Returns whether the goal
// square was reached. (The rounding below gives the squares of the original's Bresenham, error 2 * minor - major.)
bool World::boltPath(int z, int cx, int cy, int gx, int gy, int reach, std::vector<std::pair<int, int>> &squares, std::pair<int, int> *struck) const {
	static const uint8_t REACH[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {1, 1, 2, 3, 4, 5, 6, 7}, {2, 2, 2, 3, 4, 5, 6, 7}, {3, 3, 3, 4, 5, 6, 7, 7},
										{4, 4, 4, 5, 6, 7, 7, 8}, {5, 5, 5, 6, 7, 7, 8, 8}, {6, 6, 6, 7, 7, 8, 8, 8}, {7, 7, 7, 7, 8, 8, 8, 8}};
	int dxp = (gx - cx) * 16, dyp = (gy - cy) * 16;
	int major = std::max(std::abs(dxp), std::abs(dyp));
	int lastX = cx, lastY = cy;
	for (int step = 1; step <= major; ++step) {
		int sx = cx * 16 + 8 + (2 * dxp * step + (dxp < 0 ? -major : major)) / (2 * major);
		int sy = cy * 16 + 8 + (2 * dyp * step + (dyp < 0 ? -major : major)) / (2 * major);
		int qx = sx >> 4, qy = sy >> 4;
		if (qx == lastX && qy == lastY)
			continue;
		lastX = qx;
		lastY = qy;
		int adx = std::abs(qx - cx), ady = std::abs(qy - cy);
		if (adx > 7 || ady > 7 || REACH[adx][ady] > reach)
			return false;
		const uint8_t ground = flags.flags2[map.tile(z, qx, qy) & (TileFlags::TILES - 1)];
		if ((ground & 0x20) && !(adx <= 1 && ady <= 1 && (ground & 8)))
			return false;
		// the things of the square: those on it, and the parts that reach in from the square to the east (a double width), to the south (a double height) and to the south-east
		bool blocked = false;
		std::vector<int> there;
		for (int k = 0; k < 4 && !blocked; ++k) {
			const int mask = z == 0 ? 0x3FF : 0xFF;
			objectsAt((qx + (k & 1)) & mask, (qy + (k >> 1)) & mask, z, there);
			for (int i : there) {
				const int tile = (baseTile.firstTile[objects[i].type] + objects[i].frame) & (TileFlags::TILES - 1);
				const int shape = flags.flags2[tile];
				int part = 0;
				if (k == 1) {
					if (!(shape & 0x80))
						continue;
					part = 1;
				} else if (k == 2) {
					if (!(shape & 0x40))
						continue;
					part = (shape & 0x80) ? 2 : 1;
				} else if (k == 3) {
					if ((shape & 0xC0) != 0xC0)
						continue;
					part = 3;
				}
				blocked |= (flags.flags2[(tile - part) & (TileFlags::TILES - 1)] & 0x20) != 0;
			}
		}
		if (blocked) {
			if (struck) // (what stops it there is still met: it is looked at before it is found to be in the way)
				*struck = std::make_pair(qx, qy);
			return false;
		}
		squares.push_back(std::make_pair(qx, qy));
	}
	return true;
}

// sub_2F4CD: whether something that lands on the square is lost: the terrain is water (tiles 0xF-0x1B, 0xAA, 0xAB, sub_2E61C) or one of the 68 of the table at ds:0F80 (sub_29071), or
// impassable (flags 1 and 2), and nothing at all lies there
bool World::seLostAt(int z, int x, int y) const {
	static const uint16_t HOLES[68] = {0x5,  0x6,  0x8,  0x9,  0xa,  0xb,  0xd,  0xe,  0x1e, 0x31, 0x32, 0x35, 0x36, 0x37, 0x3d, 0x3e, 0x3f, 0x62, 0x63, 0x64, 0x65, 0x67, 0x68, 0x69, 0x70, 0x71, 0x73, 0x74, 0x75, 0x76,
									   0x77, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 0x80, 0x83, 0x84, 0x85, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 0x93, 0x94, 0x96, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6,
									   0xd7, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf};
	int tile = map.tile(z, x, y) & 0xFF;
	int f1 = flags.flags1[tile & (TileFlags::TILES - 1)];
	bool pit = (f1 & 1) && (f1 & 2);
	if (!pit) {
		pit = (tile >= 0xF && tile <= 0x1B) || tile == 0xAA || tile == 0xAB;
		for (uint16_t h : HOLES)
			pit |= h == tile;
	}
	if (!pit)
		return false;
	std::vector<int> there;
	objectsAt(x, y, z, there);
	for (int i : there)
		if (!objects[i].deleted)
			return false;
	return true;
}

// thing_lost_at of Martian Dreams (the routine before cmd_drop): the terrain has both of the first two bits of its flags (water that cannot be walked on) and no thing on the square is a surface or
// has the third bit of the third flags byte
bool World::mdLostAt(int z, int x, int y) const {
	const int tile = map.tile(z, x, y) & (TileFlags::TILES - 1);
	if (!(flags.flags1[tile] & 1) || !(flags.flags1[tile] & 2))
		return false;
	std::vector<int> there;
	objectsAt(x, y, z, there);
	for (int i : there) {
		const Obj &o = objects[i];
		if (!o.deleted && (flags.flags3[(baseTile.firstTile[o.type] + o.frame) & (TileFlags::TILES - 1)] & 6))
			return false;
	}
	return true;
}

} // namespace Ultima6
} // namespace Ultima6
