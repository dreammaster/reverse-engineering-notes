#include "ultima6/describe.h"
#include "ultima6/equipment.h"
#include "ultima6/session.h"
#include "files/shape.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Ultima6 {
namespace Ultima6 {

#include "ultima6/md_use_tables.inc"

namespace {

const int NONE = 0xFFFF, ANYTHING = 0xFFFE;

// sub_35D73: whether a partner of the given type is taken by a list of types
bool listTakes(const uint16_t *list, int type) {
	if (list[0] == ANYTHING)
		return true;
	if (list[0] == NONE && type == NONE)
		return true;
	for (int i = 0; i < 9 && list[i] != NONE; ++i)
		if (list[i] == type)
			return true;
	return false;
}

// sub_35E47: how specific a list is by its first entry
int specificity(int first) {
	return first == ANYTHING ? 0 : first == NONE ? 1 : 2;
}

} // namespace

// the recipes an object takes part in (sub_35C31)
std::vector<int> Game::mdRecipesOf(int type) const {
	std::vector<int> out;
	for (const auto &rec : MD_USE_OBJECTS) {
		if (rec.type != type)
			continue;
		for (int i = 0; i < rec.count && out.size() < 10; ++i)
			out.push_back(rec.recipes[i]);
	}
	std::vector<int> unique; // duplicates go (sub_35BFA)
	for (int r : out)
		if (std::find(unique.begin(), unique.end(), r) == unique.end())
			unique.push_back(r);
	return unique;
}

bool Game::mdUsable(int type) const {
	for (const auto &rec : MD_USE_OBJECTS)
		if (rec.type == type)
			return true;
	return false;
}

// sub_35F0D after the object is chosen: the recipes of the object; if none take a partner the best one is carried out; else "On - " asks for the first partner (and "To -" for a
// second), the recipes that do not take the partner are dropped, and the one that is most particular about its partners is carried out with (item, first, second).
// APPROX(76): only some of the 75 recipe actions are ported (mdAction); the others do nothing. Recipe 0 (the tent, sub_59480: checks, then sub_553F7 = Martian Dreams' whole Rest command with the tent objects and the dreams) is not ported.
void Game::mdUseObject(int idx) {
	pageLines(); // cmd_use of Martian Dreams (sub_361AC)
	_mdItem = idx;
	_mdAsync = false;
	_mdRecipes = mdRecipesOf(_world.objects[idx].type);
	_mdFirst = _mdSecond = -1;
	if (_mdRecipes.empty()) {
		message(bareName(_world.objects[idx]) + " can't be used.\n");
		return;
	}
	mdContinue(1, -1);
}

// the stages of Use: `stage` 1 = the first partner is wanted, 2 = the second; `partner` is the object chosen (-2 given up) when called again
void Game::mdContinue(int stage, int partner) {
	auto needs = [&](int which) {
		for (int r : _mdRecipes)
			if ((which == 1 ? MD_USE_RECIPES[r].first[0] : MD_USE_RECIPES[r].second[0]) != NONE)
				return true;
		return false;
	};
	auto filter = [&](int which, int type) {
		std::vector<int> kept;
		for (int r : _mdRecipes)
			if (listTakes(which == 1 ? MD_USE_RECIPES[r].first : MD_USE_RECIPES[r].second, type))
				kept.push_back(r);
		_mdRecipes = kept;
		return !kept.empty();
	};
	const World::Obj &item = _world.objects[_mdItem];
	if (stage == 1 && partner == -1) {
		if (needs(1)) {
			message("On - ");
			_mdStage = 1;
			_pending = 'Z';
			_cursor = true;
			_cx = _cy = 5;
			return;
		}
	} else if (partner == -2) {
		if (_mdAsync)
			prompt();
		return;
	} else if (stage == 1) {
		bool ground = partner == -3; // a square without an object: its type is not any of the recipes' (the original reads a stray word)
		_mdFirst = ground ? -1 : partner;
		int type = ground ? 0 : _world.objects[partner].type;
		if (!filter(1, type)) {
			message("\n" + Describe::object(_world, item) + " has no effect on " + (ground ? mdGroundName(_mdSqX[1], _mdSqY[1]) : Describe::object(_world, _world.objects[partner])) + ".\n");
			if (_mdAsync)
				prompt();
			return;
		}
		if (needs(2)) {
			message("To -\n");
			_mdStage = 2;
			_pending = 'Z';
			_cursor = true;
			_cx = _cy = 5;
			return;
		}
	} else {
		bool ground = partner == -3;
		_mdSecond = ground ? -1 : partner;
		int type = ground ? 0 : _world.objects[partner].type;
		if (!filter(2, type)) {
			message("\n" + Describe::object(_world, item) + " on " + (_mdFirst >= 0 ? Describe::object(_world, _world.objects[_mdFirst]) : mdGroundName(_mdSqX[1], _mdSqY[1])) + " to " +
					(ground ? mdGroundName(_mdSqX[2], _mdSqY[2]) : Describe::object(_world, _world.objects[partner])) + " has no effect.\n");
			if (_mdAsync)
				prompt();
			return;
		}
	}
	// sub_35E6D: the recipe with the most particular partners (the last of equals)
	int best = -1, bestScore = -1;
	for (int r : _mdRecipes) {
		int score = specificity(MD_USE_RECIPES[r].first[0]) + specificity(MD_USE_RECIPES[r].second[0]);
		if (score >= bestScore) {
			bestScore = score;
			best = r;
		}
	}
	message("\n");
	if (best >= 0)
		mdAction(best, _mdItem, _mdFirst, _mdSecond);
	if (_keyHook || _pending == 'Z') // (the action waits for a key or a location: mdFinish / mdChosen end the command)
		return;
	_world.spendMoves(actingActor(), 5);
	if (_mdAsync)
		prompt();
}

// a recipe that waits for keys: the hook gets each one; the command ends when it says so
void Game::mdAskKey(std::function<bool(int)> hook) {
	_mdAsync = true;
	_keyHook = hook;
}

// A line typed after a question (sub_34E71): the digits and letters are echoed, Enter gives the line to `done`, Escape drops it
void Game::mdAskText(std::function<void(const std::string &)> done) {
	auto line = std::make_shared<std::string>();
	mdAskKey([this, line, done](int key) {
		if (key == KEY_ESC) {
			message("\n");
			return true;
		}
		if (key == KEY_ENTER) {
			message("\n");
			done(*line);
			return true;
		}
		if (key >= ' ' && key < 127 && line->size() < 9) {
			line->push_back((char)key);
			message(std::string(1, (char)key));
		}
		return false;
	});
}

// The psychic powers of a member (Martian Dreams): three numbers of 0-10 in the globals from ds:16B0 on, two bytes a member (the low and the high half of the first byte, the low half of the second):
// 0 is raised by the berry 0x49, 1 by 0x4A (and is the power over the dreamstuff hoard), 2 by 0x4B; sub_22B27 keeps them within 10
int Game::mdPsychic(int actor, int which) const {
	size_t at = 0x3E + 2 * (size_t)actor + (which == 2 ? 1 : 0); // ds:16B0 is globals[0x3E]: the globals are read to ds:1672 (the loader, sub_32B..)
	if (actor < 0 || actor > 15 || at >= _world.actors.globals.size())
		return 0;
	uint8_t b = _world.actors.globals[at];
	return which == 1 ? b >> 4 : b & 15;
}

void Game::mdSetPsychic(int actor, int which, int value) {
	size_t at = 0x3E + 2 * (size_t)actor + (which == 2 ? 1 : 0); // ds:16B0 is globals[0x3E]: the globals are read to ds:1672 (the loader, sub_32B..)
	if (actor < 0 || actor > 15 || at >= _world.actors.globals.size())
		return;
	uint8_t &b = _world.actors.globals[at];
	b = (uint8_t)(which == 1 ? (b & 0x0F) | (value << 4) : (b & 0xF0) | (value & 15));
}

// sub_1B2B8: the distance between two squares, a table (ds:06C0) of 0-9 over the two differences (each wrapped round the map, sub_26469, 9 from 8 on)
int Game::mdDistance(int x1, int y1, int x2, int y2) const {
	static const uint8_t TABLE[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {1, 1, 2, 3, 4, 5, 6, 7}, {2, 2, 2, 3, 4, 5, 6, 7}, {3, 3, 3, 4, 5, 6, 7, 7},
		{4, 4, 4, 5, 6, 7, 7, 8}, {5, 5, 5, 6, 7, 7, 8, 8}, {6, 6, 6, 7, 7, 8, 8, 8}, {7, 7, 7, 7, 8, 8, 8, 8}};
	auto delta = [](int a, int b) {
		int d = std::abs(a - b);
		return d > 0x200 ? 0x400 - d : d;
	};
	int dx = delta(x1, x2), dy = delta(y1, y2);
	return dx >= 8 || dy >= 8 ? 9 : TABLE[dx][dy];
}

// How far the acting member's Use reaches (sub_361AC, sub_35972): one square, and as many more as the level when the first psychic power (telekinesis) is there
int Game::mdReach() const {
	int actor = actingActor();
	return 1 + (mdPsychic(actor, 0) ? _world.actors.level[actor] : 0);
}

// Is the square within reach of the acting member? Says "Out of range!" if not; a farther one makes the telekinetic sound
bool Game::mdInReach(int tx, int ty) {
	int a = _world.actorObject(actingActor());
	if (a < 0)
		return true;
	int dist = mdDistance(_world.objects[a].x, _world.objects[a].y, tx, ty);
	_mdDist = dist;
	if (mdReach() < dist) {
		message("Out of range!\n");
		return false;
	}
	if (dist > 1)
		mdSfx(0x32);
	return true;
}

void Game::mdFinish() {
	_world.spendMoves(actingActor(), 5);
	if (_mdAsync)
		prompt();
}

// The object the cursor chose: the one on top of the square (a person too), -2 when nothing is there.
void Game::mdChosen(int tx, int ty) {
	_mdAsync = true; // the command goes on after a key: this one prints the prompt
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int pick = -1;
	for (size_t i = here.size(); i-- > 0;)
		if (!_world.objects[here[i]].invisible()) {
			pick = here[i];
			break;
		}
	_mdSqX[_mdStage] = tx;
	_mdSqY[_mdStage] = ty;
	if (_mdStage == 3) { // the location of a seed
		mdPlant(tx, ty);
		return;
	}
	if (pick < 0) { // the ground (sub_35972 returns -1 and leaves the square): its name, and it must be within reach
		message(mdGroundName(tx, ty) + ".\n");
		if (!mdInReach(tx, ty)) {
			mdSfx(5);
			mdContinue(_mdStage, -2);
			return;
		}
		mdContinue(_mdStage, -3);
		return;
	}
	message(Describe::object(_world, _world.objects[pick]) + ".\n");
	_mdDist = 1;
	if (!carriedObject(_world.objects[pick]) && !mdInReach(tx, ty)) {
		mdSfx(5);
		mdContinue(_mdStage, -2);
		return;
	}
	mdContinue(_mdStage, pick);
}

// sub_2CFE2: an object is put on a square of the map, from wherever it was (a pack, a container) or from another square
void Game::mdPlace(int idx, int x, int y, int zz) {
	World::Obj &o = _world.objects[idx];
	if (!o.onMap()) {
		o.status = (uint8_t)(o.status & ~ObjRecord::LOCATION_MASK);
		o.parent = -1;
		o.x = (uint16_t)x;
		o.y = (uint16_t)y;
		o.z = (uint8_t)zz;
		_world.addToMap(idx);
	} else {
		_world.moveObject(idx, x, y, zz);
	}
}

// sub_5CC45 after the location: the ground must be of a class that can be dug (sub_3231F), then the seed (one of a stack) lies there
void Game::mdPlant(int tx, int ty) {
	int mask = z == 0 ? 0x3FF : 0xFF;
	int tile = _world.map.tile(z, tx & mask, ty & mask);
	bool ground = (tile >= 0x20 && tile <= 0x24) || tile == 0x0C || tile == 0x0D || (tile >= 0x28 && tile <= 0x3F) || tile == 0x7C || tile == 0x7D || tile == 0x7F;
	if (!ground) {
		message("Won't grow there!\n");
		mdSfx(5);
		mdFinish();
		return;
	}
	World::Obj &seed = _world.objects[_mdItem];
	if (seed.quantity > 1) {
		--seed.quantity;
		seMake(0x9E, tx, ty, z, 1);
	} else {
		mdPlace(_mdItem, tx, ty, z);
	}
	message("Now it just needs watering.\n");
	mdFinish();
}

// the terrain of a square with its article (sub_2F774 of the tile sub_263B2 finds)
std::string Game::mdGroundName(int tx, int ty) const {
	int mask = z == 0 ? 0x3FF : 0xFF;
	int tile = _world.map.tile(z, tx & mask, ty & mask);
	return Describe::article(_world, tile) + Describe::tileName(_world, tile, false);
}

// sub_5A35B: a hole (0x101) on the square lets go of what is in it
void Game::mdSpill(int x, int y) {
	int hole = seFind(0x101, x, y);
	if (hole >= 0)
		searchHere(hole);
}

// sub_5D62E: a source of fire (arg_4: a match, a lit thing) lights a lamp, candle or torch (arg_2). It says "(using ...)", a lamp without fuel (quality 0) takes what an oil lamp (0x73) or a
// lantern (0x75) can have from a can of lamp oil (0x7C) of the member ("There is no fuel." else) and a fuel number (0xFF for an oil lamp, 0x64 for a 0x71, 0xB4 for the rest); the thing
// turns into its lit kind (0x6D, 0x6F, 0x71, 0x73, 0x75 -> one more), and a match is used up. APPROX(76): the torch stack handling and "Your hands are full." of the carried torch are left out
void Game::mdLight(int lighter, int target) {
	World::Obj &t = _world.objects[target];
	World::Obj &f = _world.objects[lighter];
	message(std::string("(using ") + (f.type == 0x6B ? "a match" : Describe::object(_world, f)) + ")");
	static const int UNLIT[5] = {0x6D, 0x6F, 0x71, 0x73, 0x75};
	bool lightable = false;
	for (int u : UNLIT)
		lightable |= t.type == u;
	if (!lightable)
		return;
	if (t.quality == 0) {
		if (t.type == 0x73 || t.type == 0x75) {
			int can = findInInventory(0x7C);
			if (can < 0) {
				message("\nThere is no fuel.\n");
				return;
			}
			if (_world.quantityOf(_world.objects[can]) > 1)
				_world.setQuantity(_world.objects[can], _world.quantityOf(_world.objects[can]) - 1);
			else
				_world.deleteObject(can);
			t.quality = t.type == 0x73 ? 0xFF : 0xB4;
		} else {
			t.quality = t.type == 0x71 ? 0x64 : 0xB4;
		}
	}
	t.type = (uint16_t)(t.type + 1);
	if (f.type == 0x6B) {
		if (_world.quantityOf(f) > 1)
			_world.setQuantity(f, _world.quantityOf(f) - 1);
		else
			_world.deleteObject(lighter);
	}
}

// MD's look (sub_14ED4 15119-157F5) after the name and the full stop: a lamp, candle or torch says how much fuel or wick is left, a growing plant how it grows, a ship's part whether it is
// loose or not installed, a robot's heart stone, a clock the time. APPROX(76): the other kinds (the loads of a gun, the controls' purposes, the piles) are not ported
std::string Game::mdLookExtra(const World::Obj &o) const {
	static const int LIT[5] = {0x6E, 0x70, 0x72, 0x74, 0x76}, UNLIT[5] = {0x6D, 0x6F, 0x71, 0x73, 0x75};
	int t = o.type;
	bool lamp = false;
	for (int i = 0; i < 5; ++i)
		lamp |= t == LIT[i] || t == UNLIT[i];
	std::string nl(1, 10);
	if (lamp) {
		if ((t == 0x6D || t == 0x6E) && _world.quantityOf(o) > 1)
			return "";
		bool oil = t == 0x73 || t == 0x75 || t == 0x74 || t == 0x76;
		int q = o.quality;
		std::string out;
		if (q > 0x1E)
			out = nl + "Plenty of ";
		else if (q > 6)
			out = nl + "It has " + std::to_string(q) + " more minutes of ";
		else if (q > 0)
			out = nl + "It's almost out of " + nl;
		else
			out = nl + (oil ? "No " : "Plenty of ");
		return out + (oil ? "fuel." : "wick.") + nl;
	}
	if (t == 0xFB && o.frame <= 3)
		return o.quality == 0x0F ? "It is growing." + nl : o.quality == 0x10 ? "It is ripe." + nl : "It is not growing." + nl;
	if (t == 0x19B)
		return o.quality == 1 ? nl + "It seems to be loose." + nl : o.quality == 2 ? nl + "It is not installed." + nl : "";
	if (t == 0x1CA) { // controls: what they are for, by their quantity (4 to 7), else by the frame
		switch (o.quantity) {
		case 4:
			return "It appears to control a dream machine." + nl;
		case 5:
			return "It appears to control a spray system." + nl;
		case 6:
			return "It appears to control the ruby lens system." + nl;
		case 7:
			return "It appears to control the cistern valves." + nl;
		case 0:
			return o.frame == 0 ? "These appear to be mechanical controls." + nl : o.frame == 1 ? "These appear to be valve controls." + nl : o.frame == 2 ? "These appear to be electrical controls." + nl : "";
		default:
			return "You cannot decipher its purpose." + nl;
		}
	}
	if (t == 0x19A || t == 0x10C) { // a wheelbarrow or a rail car: empty, or so many loads (the quantity) of what the quality names
		if (o.quantity == 0)
			return "It is empty." + nl;
		static const char *const LOAD[4] = {"dirt.", "rock.", "iron ore.", "coal."};
		std::string out = "It has " + std::to_string(o.quantity) + " load" + (o.quantity == 1 ? "" : "s") + " of ";
		if (o.quality >= 1 && o.quality <= 4)
			out += std::string(LOAD[o.quality - 1]) + nl;
		return out;
	}
	if (t == 0x2D || t == 0xF0 || t == 0xF1) { // a ray gun: its setting (quality 0 the combination, 1 the rifle, more the shotgun) and, but for the 0x2D, its charges
		std::string out = std::string("It is set to '") + (o.quality == 0 ? "Combination" : o.quality > 1 ? "Shotgun" : "Rifle") + "'";
		if (t == 0x2D)
			return out + ".\n";
		return out + ", and has " + std::to_string((int)o.quantity) + " charge" + (o.quantity == 1 ? "" : "s") + " left.\n";
	}
	if (t == 0x81 || t == 0x105) { // a gun: what it is loaded with (the tile name of type 0x77 with a quality, 0x80 without) and its charges
		int tile = _world.baseTile.firstTile[o.quality ? 0x77 : 0x80];
		return "It's loaded with " + Describe::tileName(_world, tile, true) + ", and has " + std::to_string((int)o.quantity) + " charge" + (o.quantity == 1 ? "" : "s") + " left.\n";
	}
	if (t == 0x114) { // the sprayer: rubber (quality bit 1) and, once the story flag 0x20 of actor 0x3E is set, its colour (bit 2)
		int q = o.quality;
		bool story = (_world.actors.talkFlags[0x3E] & 0x20) != 0;
		if (!(q & 1))
			return std::string("There is no rubber in the sprayer system.\n") + (story && !(q & 2) ? "It is also not flesh-colored.\n" : "");
		if (story && !(q & 2))
			return "The rubber in the sprayer system is not flesh-colored.\n";
		return "It is ready to use.\n";
	}
	if (t == 0xAC && z == 0) { // a marker of a place: its name by the quality (1-12), then where it is (Mars' degrees: latitude (y - 512) * 240 / 1024, longitude (x - 512) * 360 / 1024)
		static const char *const NAMES[13] = {"", "Coprates Chasma", "Arsia Mons", "Pavonis Mons", "Ascraeus Mons", "Alber Tholus", "Elysium Mons", "Hecates Tholus", "Terra Sirenum", "Noctis Labyrinthus", "Deuteronicus Mensae", "Syrtis Major Planum", "Olympus Mons"};
		std::string out = o.quality > 12 ? "Aargh!\n" : NAMES[o.quality];
		int lat = ((int)o.y - 512) * 240 / 1024, lon = ((int)o.x - 512) * 360 / 1024;
		out += lat > 0 ? " " + std::to_string(lat) + "S " : lat < 0 ? " " + std::to_string(-lat) + "N " : " 0 ";
		if (lon == 180 || lon == -180 || lon == 0)
			out += std::to_string(lon) + "\n";
		else if (lon > 0)
			out += " " + std::to_string(180 - lon) + "W\n";
		else
			out += " " + std::to_string(lon + 180) + "E\n";
		return out;
	}
	if (t == 0xE8) // a plaque: quality 1 is its name, a larger one a slip
		return o.quality > 1 ? "Aargh!\n" : o.quality == 1 ? "Test Plaque\n" : "";
	if (t == 0x14D) // the cannon, when it is loaded (quality)
		return o.quality ? "The cannon will fire steel cannon balls." + nl : "";
	if (t == 0x13A) { // a panel: loose (quality bit 1, when it is not carried) and broken (bit 2)
		std::string out;
		if ((o.quality & 1) && !carriedObject(o))
			out += "It appears to be loose." + nl;
		if (o.quality & 2)
			out += "It appears to be broken." + nl;
		return out;
	}
	if (t == 0x1C9) { // the remote controls
		static const char *const TEXT[7] = {"a mechanical system", "a valve system", "an electrical system", "this dream machine", "this spray system", "the ruby lens system", "the cistern valves"};
		if (o.quality >= 1 && o.quality <= 7)
			return std::string("It appears to control ") + TEXT[o.quality - 1] + "." + nl;
		return "You cannot decipher what it controls." + nl;
	}
	if (t == 0xB3 || t == 0xE3) { // doors: locked (quality bit 0x80), rusted shut when the bits 0xC0 are set
		if (!(o.quality & 0x80))
			return "";
		return (o.quality & 0x7F) >= 0x40 ? "It is apparently rusted shut." + nl : "It is apparently locked." + nl;
	}
	if (t == 0x11F)
		return o.quality ? "It has a heartstone." + nl : "";
	if (t == 0x5B || t == 0x62) {
		int h = gameClock.hour, m = gameClock.minute;
		char buf[32];
		if (h == 0)
			std::snprintf(buf, sizeof buf, "12:%02d A.M.", m);
		else if (h < 12)
			std::snprintf(buf, sizeof buf, "%d:%02d A.M.", h, m);
		else if (h == 12)
			std::snprintf(buf, sizeof buf, "12:%02d P.M.", m);
		else
			std::snprintf(buf, sizeof buf, "%d:%02d P.M.", h - 12, m);
		return nl + nl + "The time is " + buf + nl;
	}
	return "";
}

// The actions of the recipes (the far pointers of seg060 +0x20, resolved through the overlay thunks to sub_598F6 ...), with (item, first partner, second partner).
void Game::mdAction(int recipe, int item, int first, int second) {
	(void)second;
	World::Obj &o = _world.objects[item];
	switch (recipe) {
	case 3:
	case 57: { // sub_5F166: an instrument (or the hammer-like 0xE7 on one: the instrument is then the first partner) is played
		int inst = o.type == 0xE7 ? first : item;
		if (inst < 0)
			break;
		int t = _world.objects[inst].type;
		switch (t) {
		case 0x11A:
			message("Thump! Thump!\n");
			mdSfx(0x34);
			mdSfx(0x34);
			break;
		case 0x118:
			message("Ching!\n");
			mdSfx(0x36);
			break;
		case 0x119:
			message("Shing!\n");
			mdSfx(0x35);
			break;
		case 0x11B:
			message("Wheeeeze\n");
			mdSfx(0x37);
			break;
		case 0x12A:
			message("GONG!!!!\n");
			mdSfx(0xF);
			break;
		default:
			message("You play the " + Describe::object(_world, _world.objects[inst]) + ".\n");
			break;
		}
		break;
	}
	case 4: { // sub_59964: a switch bar (first): a loose one (quality 1) is fastened if its base (0x19D, up and to the left) is there, else it is made loose
		if (first < 0)
			break;
		World::Obj &sw = _world.objects[first];
		if (sw.quality == 1) {
			int base = seFind(0x19D, sw.x - 1, sw.y - 1);
			if (base < 0) {
				message("This switch cannot be fixed.\n");
				mdSfx(5);
				break;
			}
			sw.frame = _world.objects[base].frame;
			sw.quality = 0;
			mdSfx(0x1F);
			message("The switch is fastened.\n");
		} else {
			sw.quality = 1;
			mdSfx(0x1F);
			message("The switch is loose.\n");
		}
		break;
	}
	case 5: { // sub_59A5E: a drill (first) is installed onto the drill cart (0x1B7) on its square: both go and a drill cart with a drill (0x1B9, frame 1) takes their place
		if (first < 0)
			break;
		int dx = _world.objects[first].x, dy = _world.objects[first].y;
		int cart = seFind(0x1B7, dx, dy);
		if (cart < 0) {
			message("The drill must be installed onto a drill cart.\n");
			break;
		}
		int n = seMake(0x1B9, dx, dy, z, 1);
		_world.objects[n].frame = 1;
		_world.deleteObject(first);
		_world.deleteObject(cart);
		mdSfx(0x1F);
		message("The drill's power is connected.\n");
		break;
	}
	case 6: { // sub_59B41: a control panel (first), not carried: loose (quality 0 -> 1); installed onto the cabinet (0x1C9) on its square if the cabinet wants this kind; "It must be repaired first." with quality bit 2
		if (first < 0)
			break;
		World::Obj &pn = _world.objects[first];
		if (carriedObject(pn)) {
			message("It has no effect.\n");
			break;
		}
		int q = pn.quality, kind = pn.quantity;
		if (q == 0) {
			pn.quality = 1;
			mdSfx(0x1F);
			message("The panel is loose.\n");
			break;
		}
		if (q & 2) {
			message("It must be repaired first.\n");
			mdSfx(5);
			break;
		}
		int cab = seFind(0x1C9, pn.x, pn.y);
		if (cab < 0) {
			message("Panels are only installed onto cabinets.\n");
			mdSfx(5);
			break;
		}
		int cq = _world.objects[cab].quality;
		bool fits;
		if (cq == 0)
			fits = kind == 0;
		else if (cq <= 3 && kind == 0)
			fits = pn.frame == cq - 1;
		else
			fits = cq == kind;
		if (!fits) {
			message("This cabinet requires a different type of panel.\n");
			mdSfx(5);
			break;
		}
		pn.quality = (uint8_t)(pn.quality - 1);
		mdSfx(0x1F);
		message("The panel is fastened.\n");
		if (pn.quality == 4) { // (the original tests the quality it has just left)
			_world.actors.talkFlags[0x74] |= 8;
			if (_world.actors.talkFlags[0x74] & 1)
				_world.actors.talkFlags[0x60] |= 4;
		}
		break;
	}
	case 7: // sub_59CC9: a sledge hammer (item) on a track: the first partner is used up and the second becomes the mended rail (0x19E)
		mdSfx(0x20);
		message("Which section of rail needs fixing -\n");
		if (first >= 0)
			_world.deleteObject(first);
		if (second >= 0) {
			_world.objects[second].type = 0x19E;
		}
		break;
	case 9:
	case 64: { // sub_5A27E: what the thing says when it is used by itself, by its type
		static const struct {
			int type;
			const char *text;
		} SAYS[] = {{0x41, "You can't dig any deeper.\n"}, {0x42, "You can't dig any deeper.\n"}, {0x43, "You can't dig any deeper.\n"}, {0x4D, "The berries are not edible.\n"}, {0x4E, "The berries are not edible.\n"},
					{0x83, "You will chew it instinctively.\n"}, {0xB8, "The plate in the camera has already been exposed.\n"}, {0xC7, "You need to use pliers to attach the cable.\n"},
					{0x107, "You can't dig any deeper.\n"}, {0x10B, "You can't dig any deeper.\n"}, {0x120, "The control panel operates the dream machine.\n"}, {0x125, "You can't determine how to read the time.\n"},
					{0x143, "You don't know how it works.\n"}, {0x147, "You can't dig any deeper.\n"}, {0x1AB, "You can't dig any deeper.\n"}, {0x1BA, "You must use a shovel to move that.\n"},
					{0x1BB, "You must use a shovel to move that.\n"}, {0x1BC, "You must use a shovel to move that.\n"}};
		const char *text = "It has no effect.\n";
		for (const auto &e : SAYS)
			if (e.type == o.type)
				text = e.text;
		message(text);
		break;
	}
	case 41: { // sub_5BC07: steel cannon balls (item) into the cannon (first), once
		if (first < 0)
			break;
		World::Obj &cannon = _world.objects[first];
		if (cannon.quality != 0) {
			message("It already has steel cannon balls.\n");
		} else {
			cannon.quality = 1;
			message("The cannon will fire steel cannon balls.\n");
			_world.deleteObject(item);
		}
		break;
	}
	case 51: { // sub_5F06C: rubber (0x14C) or dye (0x7B) into the sprayer system (first)
		if (first < 0)
			break;
		World::Obj &sp = _world.objects[first];
		if (o.type == 0x14C) {
			_world.deleteObject(item);
			sp.quality |= 1;
			message("The sprayer system now has rubber.\n");
		} else if (o.type == 0x7B) {
			_world.deleteObject(item);
			sp.quality |= 2;
			message("The sprayer system now has dye.\n");
		}
		break;
	}
	case 56: { // sub_5F0DE: a door that works by itself: rusted shut (quality bits 0xC0), locked (0x80), or without power (flags of actor 0x73: 4 for the 0xE3, 0x10 for the 0xB3)
		message("`It is automatic and can't be opened by hand.\n");
		int q = o.quality, f = _world.actors.talkFlags[0x73];
		if ((q & 0xC0) == 0xC0)
			message("It is apparently rusted shut.\n");
		else if (q & 0x80)
			message("It is apparently locked.\n");
		else if ((o.type == 0xE3 && !(f & 4)) || (o.type == 0xB3 && !(f & 0x10)))
			message("It has no power.\n");
		break;
	}
	case 73: { // sub_5B412: a radium chip (item) into the mechanical man (actor 0x75): one is used up, the man changes (frame + 9) and his flag 8 is set; anyone else is told he has it
		if (first < 0 || _world.objects[first].actor != 0x75) {
			message("This mechanical man already has radium.\n");
			break;
		}
		consumeOne(item);
		_world.objects[first].frame = (uint8_t)(_world.objects[first].frame + 9);
		_world.actors.talkFlags[0x75] |= 8;
		break;
	}
	case 21: { // sub_5A17C: a hammer on a geode (first) that is whole (frame 0): it breaks (frame 1) and 2 to 100 of the stuff inside (0x83) fall out, in the pack of whoever has it or on its square
		if (first < 0)
			break;
		World::Obj &geode = _world.objects[first];
		if (geode.frame != 0) {
			message("It has no effect.\n");
			break;
		}
		mdSfx(0x20);
		geode.frame = 1;
		int n = seRoll(1, 50) + seRoll(1, 50);
		bool held = carriedObject(geode);
		int holder = geode.parent, gx = geode.x, gy = geode.y, gz = geode.z;
		if (held) {
			if (!seGive(holder, 0x83, n)) {
				int a = _world.actorObject(holder);
				seMake(0x83, a >= 0 ? _world.objects[a].x : gx, a >= 0 ? _world.objects[a].y : gy, z, n);
			}
		} else {
			seMake(0x83, gx, gy, gz, n);
		}
		break;
	}
	case 27: { // sub_5EC84: the battle frenzy elixir: only in combat; the member gets the flag 0x80 (wild) and the elixir is used up
		if (_world.actors.globals.size() <= 0x34 || !_world.actors.globals[0x34]) {
			message("That would be a waste outside of combat.\n");
			mdSfx(5);
			break;
		}
		int me = _world.actorObject(actingActor());
		if (me >= 0 && !(_world.objects[me].status & 0x80)) {
			message(_combat.nameOf(actingActor()) + " enters a battle frenzy!\n");
			mdSfx(0x32);
		}
		if (me >= 0)
			_world.objects[me].status |= 0x80;
		consumeOne(item);
		break;
	}
	case 30: { // sub_5D93E: lamp oil (item) into a lamp (first): lamps 0x75 / 0x76 take it up to 0x7E (then 0xB4), 0x73 / 0x74 up to 0xB2 (then 0xFF)
		if (first < 0)
			break;
		World::Obj &lamp = _world.objects[first];
		int t = lamp.type, q = lamp.quality;
		if (((t == 0x75 || t == 0x76) && q >= 0x7E) || ((t == 0x73 || t == 0x74) && q >= 0xB2)) {
			message("\nIt's already full.\n");
			mdSfx(5);
			break;
		}
		consumeOne(item);
		_world.objects[first].quality = (t == 0x75 || t == 0x76) ? 0xB4 : 0xFF;
		break;
	}
	case 63: { // sub_5D4B0: a lit light used on itself: a torch that is not readied burns out, a lamp or candle is put out (0x70 -> 0x6F, 0x72 -> 0x71, 0x74 -> 0x73, 0x76 -> 0x75); on another thing "It's already lit."
		if (item != first) {
			message("It's already lit.\n");
			break;
		}
		if (o.type == 0x6E) {
			if ((o.status & 0x18) == 0x18) {
				message("No.\n");
			} else {
				_world.deleteObject(item);
				message("A torch burns out.\n");
			}
			break;
		}
		static const int OUT[7] = {0x6F, -1, 0x71, -1, 0x73, -1, 0x75};
		int d = o.type - 0x70;
		if (d >= 0 && d <= 6 && OUT[d] >= 0)
			o.type = (uint16_t)OUT[d];
		message("The " + Describe::object(_world, o) + " is extinguished.\n");
		break;
	}
	case 71: { // sub_5F25E: the contents of a bucket (the frame says what is in it) poured into another that is empty
		int a = item, b = first;
		if (b < 0)
			break;
		if (a == b) {
			message("\n\nAn item can't be placed inside itself!\n");
			mdSfx(5);
			break;
		}
		int fa = _world.objects[a].frame, fb = _world.objects[b].frame;
		if (fa == 0 && fb > 0) {
			std::swap(a, b);
			std::swap(fa, fb);
		}
		if (fb > 0) {
			message("There is already something in the bucket.\n");
			mdSfx(5);
			break;
		}
		if (fa == 0) {
			message("There is nothing in the bucket.\n");
			mdSfx(5);
			break;
		}
		_world.objects[b].frame = (uint8_t)fa;
		_world.objects[a].frame = 0;
		break;
	}
	case 11: { // sub_5A5C5: a hoe, pick or shovel on a square: the terrain decides what is dug (soil: a hole 0x101 and a dirt pile 0x102, ice: a hole in the ice 0xFF and a chunk 0x100), the pile goes on the first free square of the eight round the member
		if (first >= 0) {
			const World::Obj &t = _world.objects[first];
			if (!(_world.flags.flags2[(_world.baseTile.firstTile[t.type & 0x3FF] + t.frame) & (TileFlags::TILES - 1)] & 0x10)) {
				message("The ground is not clear for digging.\n");
				break;
			}
		}
		int mask = z == 0 ? 0x3FF : 0xFF;
		int sx = _mdSqX[1], sy = _mdSqY[1];
		int tile = _world.map.tile(z, sx & mask, sy & mask);
		int cls = ((tile >= 0x20 && tile <= 0x24) || tile == 0x0C || tile == 0x0D || (tile >= 0x28 && tile <= 0x3F)) ? 0x102 : (tile == 0x7C || tile == 0x7D || tile == 0x7F) ? 0x100 : 0; // sub_3231F
		if (cls == 0) {
			message("It has no effect.\n");
			break;
		}
		int hole = seMake(cls == 0x102 ? 0x101 : 0xFF, sx, sy, z, 1);
		int me = _world.actorObject(actingActor());
		static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		int at = -1, nx = 0, ny = 0;
		for (int i = 0; i < 8 && at < 0 && me >= 0; ++i) {
			nx = (_world.objects[me].x + DX[i]) & mask;
			ny = (_world.objects[me].y + DY[i]) & mask;
			std::vector<int> here;
			_world.objectsAt(nx, ny, z, here);
			if (!here.empty())
				continue;
			if (_world.flags.flags1[_world.map.tile(z, nx, ny) & (TileFlags::TILES - 1)] & 2)
				continue;
			at = i;
		}
		if (at < 0) {
			message("You can't dig here.\n");
			_world.deleteObject(hole);
			break;
		}
		seMake(cls, nx, ny, z, 1);
		mdSfx(0x1B);
		break;
	}
	case 12: { // sub_5A9C5: a shovel moves a pile (first: rocks, iron ore, coal) onto an empty, passable square (the second partner's): what was under it is let go
		if (first < 0)
			break;
		int mask = z == 0 ? 0x3FF : 0xFF;
		int tx = _mdSqX[2] & mask, ty = _mdSqY[2] & mask;
		std::vector<int> there;
		_world.objectsAt(tx, ty, z, there);
		if ((_world.flags.flags1[_world.map.tile(z, tx, ty) & (TileFlags::TILES - 1)] & 2) || !there.empty()) {
			message("That is not possible.\n");
			mdSfx(5);
			_mdFail = -1;
			break;
		}
		mdSfx(0x1B);
		int ox = _world.objects[first].x, oy = _world.objects[first].y;
		_world.moveObject(first, tx, ty, z);
		_world.objects[first].frame = 0;
		mdSpill(ox, oy);
		break;
	}
	case 62: { // sub_5A93C: a dirt pile (first) shovelled into a hole (second): if the hole holds something that is let go, else both go and the hole under the pile spills
		if (first < 0 || second < 0)
			break;
		int inside = -1;
		for (size_t i = 0; i < _world.objects.size() && inside < 0; ++i)
			if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == second)
				inside = (int)i;
		if (inside >= 0) {
			searchHere(second);
			_mdFail = 1;
			break;
		}
		int px = _world.objects[first].x, py = _world.objects[first].y;
		mdSpill(px, py);
		_world.deleteObject(first);
		_world.deleteObject(second);
		mdSfx(0x1B);
		mdSfx(0x1B);
		message("You filled in the hole.\n");
		break;
	}
	case 16: { // sub_5ADA9: a pile (first) shovelled into the furnace (second): the pile goes; coal (0x1BC) into a furnace that is not yet full (frame below 4) sets the belt going (APPROX(76): the animation of sub_4EEB0 is left out)
		if (first < 0 || second < 0)
			break;
		int t = _world.objects[first].type, fr = _world.objects[second].frame;
		mdSfx(0x1B);
		_world.deleteObject(first);
		if (t != 0x1BC) {
			message("It has no effect.\n");
		} else if (fr < 4) {
			message("The coal begins moving down the belt.\n");
			_world.actors.talkFlags[0x73] |= 4;
			_world.actors.talkFlags[0x71] |= 8;
			mdBelt(false);
		}
		break;
	}
	case 13: { // sub_5A7BF: a pile (first: dirt 0x102, rocks, iron ore, coal) shovelled into a wheelbarrow (0x10C: one load) or a rail car (0x19A: up to seven of one kind); the quality says which kind (sub_5987C)
		if (first < 0 || second < 0)
			break;
		auto kind = [](int type) { // sub_5987C
			return type == 0x1BA ? 2 : type == 0x1BB ? 3 : type == 0x1BC ? 4 : 1;
		};
		int k = kind(_world.objects[first].type);
		std::string what = Describe::object(_world, _world.objects[first]);
		World::Obj &box = _world.objects[second];
		if (box.type == 0x10C) {
			if (box.quantity == 1) {
				message("There is no more room.\n");
				mdSfx(5);
				_mdFail = 1;
				break;
			}
			mdSfx(0x1B);
			box.quantity = 1;
			box.quality = (uint8_t)k;
			message("You put the " + what + " into the wheelbarrow.\n");
			_world.deleteObject(first);
		} else if (box.type == 0x19A) {
			int n = box.quantity;
			if (n == 7) {
				message("There is no more room.\n");
				mdSfx(5);
				_mdFail = 1;
				break;
			}
			if (n != 0 && k != box.quality) {
				message("You can't mix different things in the same load!\n");
				mdSfx(5);
				_mdFail = 1;
				break;
			}
			++n;
			box.quality = (uint8_t)k;
			box.frame = (uint8_t)((box.frame & 1) + (n == 7 ? 4 : 2));
			box.quantity = (uint8_t)n;
			mdSfx(0x1B);
			message("You put the " + what + " into the rail car.\n");
			_world.deleteObject(first);
		}
		break;
	}
	case 1: { // sub_59641: reading a book, note or sign: quality 0 is the affidavit that vouches for the member (signed by those whose flag 8 is set: actors 5, 0x19, 0x1A), else MDTEXT.LZC item quality - 1. APPROX(76): the text window of the original (a page of its own, "Press any key...") is the scroll here
		int q = o.quality;
		pageLines(); // recipe_read_text
		if (q == 0) {
			message("--Affidavit--\n\nThe undersigned do hereby vouch for the trust-\nworthiness of " + _combat.nameOf(actingActor()) + ", who bears this chit, commending same to the members of the Olympus Mons outpost.\n\nSigned:\n");
			const ObjList &a = _world.actors;
			message((a.talkFlags[5] & 8) ? " Richard Sherman\n" : "");
			message((a.talkFlags[0x19] & 8) ? " Capt. Gregory Duprey\n" : "");
			message((a.talkFlags[0x1A] & 8) ? " Doctor David Yellin\n" : "");
			message("\n");
			break;
		}
		std::string text = _world.mdTextItem(q - 1);
		if (text.empty()) {
			message("You can't read it.\n");
			break;
		}
		std::string out;
		for (size_t i = 0; i < text.size(); ++i) {
			char c = text[i];
			if (c == '\r')
				continue;
			if (c == '*') { // (a page break)
				out += "\n";
				continue;
			}
			out += c;
		}
		message(out + "\n");
		break;
	}
	case 14: { // sub_5AE03: a shovel unloads a wheelbarrow or rail car (first): a pile of its kind (sub_598BF: 1 dirt, 2 rocks, 3 iron ore, 4 coal) appears on its square and is put to the second partner as the loading recipes would (the ground: 12, a container: 13, the furnace: 16, a hole: 62); if that does not work the pile goes again, else the load is down by one
		if (first < 0)
			break;
		_mdFail = 0;
		int cx = _world.objects[first].x, cy = _world.objects[first].y, cq = _world.objects[first].quality;
		if (_world.objects[first].quantity == 0) {
			message("There is nothing to unload.\n");
			mdSfx(5);
			break;
		}
		int pile = seMake(cq == 2 ? 0x1BA : cq == 3 ? 0x1BB : cq == 4 ? 0x1BC : 0x102, cx, cy, _world.objects[first].z, 1);
		int t = second >= 0 ? _world.objects[second].type : -1;
		if (second < 0)
			mdAction(12, item, pile, -1);
		else if (t == 0x10C || t == 0x19A)
			mdAction(13, item, pile, second);
		else if (t == 0xE9)
			mdAction(16, item, pile, second);
		else if (t == 0x101)
			mdAction(62, item, pile, second);
		else
			message("It has no effect.\n"); // APPROX(76): the recipe 15 (sub_5AAA1: a pile onto anything) is not ported
		if (_mdFail != 0 || !(t == -1 || t == 0x10C || t == 0x19A || t == 0xE9 || t == 0x101)) {
			if (!_world.objects[pile].deleted)
				_world.deleteObject(pile);
			break;
		}
		World::Obj &box = _world.objects[first];
		box.quantity = (uint8_t)(box.quantity - 1);
		if (box.type == 0x19A)
			box.frame = (uint8_t)((box.frame & 1) + (box.quantity == 0 ? 0 : 2));
		break;
	}
	case 31: { // sub_5DA12: a switch bar turns over (frame 0 <-> 1) together with its base (0x19D) up and to the left; the rail car (0x19A) on that square turns with it; a loose bar (quality 1) only turns loosely
		int bx = o.x - 1, by = o.y - 1;
		int base = -1, car = -1;
		std::vector<int> there;
		_world.objectsAt(bx, by, z, there);
		for (int i : there) {
			if (_world.objects[i].type == 0x19D)
				base = i;
			else if (_world.objects[i].type == 0x19A)
				car = i;
		}
		if (base < 0) {
			message("It has no effect.\n");
			mdSfx(5);
			break;
		}
		int next = o.frame == 0 ? 1 : 0;
		o.frame = (uint8_t)next;
		if (o.quality == 1) {
			message("It turns loosely.\n");
			break;
		}
		_world.objects[base].frame = (uint8_t)next;
		if (car >= 0) {
			int f = _world.objects[car].frame;
			_world.objects[car].frame = (uint8_t)((f & 1) ? f - 1 : f + 1);
		}
		break;
	}
	case 38: { // sub_5E7E8: a lens (0xCE: socket frame 0, else frame 1; once each) put into its socket (0xCA of that frame) on or next to the thing chosen; a broken one (quality bit 2) will not go
		if (first < 0)
			break;
		if (o.quality & 2) {
			message("The " + Describe::object(_world, o) + " is broken.\n");
			break;
		}
		int slot = o.type == 0xCE ? 0 : 1;
		uint8_t &done = _world.actors.talkFlags[slot == 0 ? 0x2E : 0x39];
		if (done & 0x80) {
			message("It has no effect.\n");
			break;
		}
		int sock = first;
		if (_world.objects[first].frame != slot) {
			sock = -1;
			int fx = _world.objects[first].x, fy = _world.objects[first].y;
			for (int dx = -1; dx <= 1; ++dx)
				for (int dy = -1; dy <= 1; ++dy) {
					std::vector<int> here;
					_world.objectsAt(fx + dx, fy + dy, z, here);
					for (int i : here)
						if (_world.objects[i].type == 0xCA && _world.objects[i].frame == slot && sock < 0)
							sock = i;
				}
			if (sock < 0) {
				message("You cannot install it there.\n");
				break;
			}
		}
		int sx = _world.objects[sock].x, sy = _world.objects[sock].y;
		mdPlace(item, sx, sy, z);
		_world.objects[item].quality = 0;
		done |= 0x80;
		break;
	}
	case 48: { // sub_5C418: paint (0x77) into an empty spray gun (first: quality 0) gives 20 charges of green paint (quality 1); weed killer (0x80) into one with paint (quality not 0) 10 charges of weed killer (quality 0); else ten more charges up to thirty
		if (first < 0)
			break;
		World::Obj &gun = _world.objects[first];
		int ty = o.type, charges = gun.quantity, kind = gun.quality;
		if (ty == 0x77 && kind == 0) {
			message("The spray gun now contains 20 charges of green paint.\n");
			gun.quantity = 20;
			gun.quality = 1;
		} else if (ty == 0x80 && kind != 0) {
			message("The spray gun now contains 10 charges of weed killer.\n");
			gun.quantity = 10;
			gun.quality = 0;
		} else {
			charges = std::min(charges + 10, 30);
			gun.quantity = (uint8_t)charges;
			message("The spray gun has 10 more charges.\n");
		}
		_world.deleteObject(item);
		break;
	}
	case 50: { // sub_5C9F8: the oxium bin: twenty of the stuff (0x83) into the member's pack ("You are carrying too much already."); the flag 0x10 of actor 0x12 is set. APPROX(76): the line of sight to the bin ("Blocked!") is left out
		int actor = actingActor();
		if (!seGive(actor, 0x83, 20)) {
			message("You are carrying too much already.\n");
			break;
		}
		message("You get two handfuls of oxium from the bin.\n");
		_world.actors.talkFlags[0x12] |= 0x10;
		break;
	}
	case 49: { // sub_5C518: a spray gun (item) at something: empty "There is nothing in the gun."; with green paint (quality not 0) a person of type 0x91 or anything invisible becomes visible; with weed killer (quality 0) a plant (the types of ds:0E86) is killed: 0xCD sets a flag of actor 0x30 and goes, 0x198 becomes 0xA6, the others go. APPROX(76): weed killer on a person (sub_1A6F2) does nothing
		if (first < 0)
			break;
		int charges = o.quantity, kind = o.quality;
		if (charges == 0) {
			message("There is nothing in the gun.\n");
			break;
		}
		static const int PLANTS[8] = {0xCD, 0x198, 0xA8, 0xAA, 0xAB, 0x12C, 0x133, 0x12B};
		World::Obj &t = _world.objects[first];
		int ty = t.type;
		if (kind != 0) {
			o.quantity = (uint8_t)(charges - 1);
			if (t.actor >= 0 && ty == 0x91) {
				t.type = 0x16C;
				message("`" + Describe::object(_world, t) + " becomes visible!\n");
			} else if (t.status & 2) {
				t.status &= 0xFD;
				message("`" + Describe::object(_world, t) + " becomes visible!\n");
			} else {
				message("It has no effect.\n");
			}
			break;
		}
		if (t.actor >= 0)
			break;
		bool plant = false;
		for (int p : PLANTS)
			plant |= p == ty;
		o.quantity = (uint8_t)(charges - 1);
		if (!plant) {
			message("It has no effect.\n");
			break;
		}
		message("You killed the plant.\n");
		if (ty == 0xCD) {
			_world.actors.talkFlags[0x30] |= 0x80;
			_world.deleteObject(first);
		} else if (ty == 0x198) {
			t.type = 0xA6;
		} else {
			_world.deleteObject(first);
		}
		break;
	}
	case 2: { // sub_598F6 / sub_31E9C: a cue stick, rubber gloves or tongs (item): lying about it is taken ("You are carrying too much already.") and then readied by the Ready command: "Ready-" and the name, "Can't be readied!", "No place to put!" when the place is taken; tongs say "The tongs will now protect your hands."
		// APPROX(76): the hand state words of sub_31E9C (word_4E5B8, word_4E5BE), the splitting of a stack and the hidden thing readying 0xF on level 2 makes are left out
		int actor = actingActor();
		int idx = item;
		if (!carriedObject(_world.objects[idx])) {
			World::Obj copy = _world.objects[idx];
			if (_world.carriedWeight(actor) + _world.weightOfType(copy.type, copy.quantity) > _world.actors.strength[actor] * 20) {
				message("You are carrying too much already.\n");
				mdSfx(5);
				break;
			}
			idx = _world.addToInventory(actor, copy.type, copy.quality, copy.quantity);
			_world.objects[idx].frame = copy.frame;
			_world.deleteObject(item);
		}
		if (_world.objects[idx].location() == ObjRecord::READIED)
			break;
		message("Ready-" + bareName(_world.objects[idx]) + "\n");
		int cls = Equipment::slotClassOf(_world, idx);
		if (cls < 0) {
			message("\nCan't be readied!\n");
			break;
		}
		Equipment::Slots slots = Equipment::of(_world, actor);
		if (slots.object[Equipment::target(_world, slots, cls)] >= 0) {
			message("\nNo place to put!\n");
			break;
		}
		World::Obj &r = _world.objects[idx];
		r.status = (uint8_t)((r.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
		if (r.type == 0x88)
			message("The tongs will now protect your hands.\n");
		break;
	}
	case 32: { // sub_5DECB: the spyglass (item, 0x5E): not underground (only on the surface and levels 2 and 3), not at night on the surface (before five or after five in the evening), not with moving trees (0x198 with status 0x20) near; "Direction-" asks a direction, any other key than an arrow is "nowhere."
		// APPROX(76): the original scrolls the view up to 40 squares in that direction (until a blank cell) and back with redraws; only the checks and the direction are done
		static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
		if (z != 0 && z != 2 && z != 3) {
			message("Not while underground.\n");
			break;
		}
		if (z == 0 && (gameClock.hour < 5 || gameClock.hour > 17)) {
			message("Not at night!\n");
			break;
		}
		int mask = z == 0 ? 0x3FF : 0xFF;
		for (int sx = x - 6; sx <= x + 7; ++sx)
			for (int sy = y - 5; sy <= y + 5; ++sy) {
				std::vector<int> here;
				_world.objectsAt(sx & mask, sy & mask, z, here);
				for (int i : here)
					if (!_world.objects[i].deleted && _world.objects[i].type == 0x198 && (_world.objects[i].status & 0x20)) {
						message("There are too many moving trees nearby.\n");
						return;
					}
			}
		message("Direction-\n");
		mdAskKey([this](int key) {
			int dir = key == KEY_UP ? 0 : key == KEY_PGUP ? 1 : key == KEY_RIGHT ? 2 : key == KEY_PGDN ? 3 : key == KEY_DOWN ? 4 : key == KEY_END ? 5 : key == KEY_LEFT ? 6 : key == KEY_HOME ? 7 : -1;
			message(dir < 0 ? std::string("nowhere.\n") : std::string(NAMES[dir]) + ".\n");
			return true;
		});
		break;
	}
	case 42: { // sub_5E0F2: the bucket (item, 0xA0; frame 0 empty, 1 water, 2 ice). Ice is dumped out on a "Y". Water is taken from the ground where there is water (the tiles 1-4, or once the valve is on (flags 0x76 bit 0x20) the canal tiles 0x10-0x17 and 0xC0-0xC3 if bit 0x40 too), an empty bucket has "nothing in the bucket"; full, it is poured onto the ground ("is all wet"), onto a seed mound 0xFB with a seed (bit 8 of the mound's quality of the potash puzzle; "You pour the water onto the seed."), onto a seed 0x9E on soil (it sprouts: 0x9D) or a sprout 0x9D of frame 0 (frame 1), each with a growth number 10-15 in its quality, or into a canal 0x112; the bucket is then empty
		// APPROX(76): the wetting of the party (sub_30674) is left out; the original goes on to a second message when the ground is chosen, which looks like a slip of the programmers
		World::Obj &b = _world.objects[item];
		int bucket = item, fill = b.frame;
		int mask = z == 0 ? 0x3FF : 0xFF;
		int sx = _mdSqX[1] & mask, sy = _mdSqY[1] & mask;
		ObjList &al = _world.actors;
		if (fill == 2) {
			message("Dump out the ice? ");
			mdAskKey([this, bucket](int key) {
				if (key == 'y' || key == 'Y')
					_world.objects[bucket].frame = 0;
				message(std::string(1, (char)key) + "\n");
				return true;
			});
			break;
		}
		auto empty = [&]() { _world.objects[bucket].frame = 0; };
		auto bare = [&](const World::Obj &t) {
			std::string s = Describe::object(_world, t);
			for (const char *a : {"a ", "an ", "the "})
				if (s.compare(0, strlen(a), a) == 0)
					return s.substr(strlen(a));
			return s;
		};
		int tile = first < 0 ? _world.map.tile(z, sx, sy) : 0;
		bool canal = (tile >= 0x10 && tile <= 0x17) || (tile >= 0xC0 && tile <= 0xC3);
		bool water = first < 0 && (al.talkFlags[0x76] & 0x20) && ((tile >= 1 && tile <= 4) || ((al.talkFlags[0x76] & 0x40) && canal));
		if (water || (first >= 0 && _world.objects[first].type == 0x112)) {
			message("You fill the bucket with water.\n");
			_world.objects[bucket].frame = 1;
			break;
		}
		if (fill == 0) {
			message("There is nothing in the bucket.\n");
			mdSfx(5);
			break;
		}
		if (first < 0) {
			message("The " + Describe::tileName(_world, tile, false) + " is all wet.\n");
			empty();
			break;
		}
		int type = _world.objects[first].type;
		if (type == 0xFB) {
			int seed = seFind(0xFC, sx, sy);
			if (seed < 0) {
				int hole = seFind(0x101, sx, sy);
				for (size_t i = 0; i < _world.objects.size() && hole >= 0 && seed < 0; ++i) {
					const World::Obj &c = _world.objects[i];
					if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == hole && c.type == 0xFC)
						seed = (int)i;
				}
			}
			if (seed < 0) {
				message("You pour the water onto the ground.\n");
			} else {
				int q = _world.objects[first].quality | 8;
				_world.objects[first].quality = (uint8_t)q;
				mdSfx(4);
				message("You pour the water onto the seed.\n");
				if (q == 0xF && _world.objects[seed].frame == 0 && al.globals.size() > 7) {
					_world.objects[seed].quality = al.globals[6];
					_world.objects[seed].quantity = al.globals[7];
				}
			}
		} else if (type == 0x9E) {
			int t2 = _world.map.tile(z, sx, sy);
			bool soil = (t2 >= 0x20 && t2 <= 0x24) || t2 == 0x0C || t2 == 0x0D || (t2 >= 0x28 && t2 <= 0x3F) || t2 == 0x7C || t2 == 0x7D || t2 == 0x7F;
			if (!carriedObject(_world.objects[first]) && soil) {
				mdSfx(4);
				_world.objects[first].type = 0x9D;
				_world.objects[first].frame = 0;
				_world.objects[first].quality = (uint8_t)seRoll(10, 15);
			} else {
				message("It has no effect.\n");
			}
		} else if (type == 0x9D) {
			if (_world.objects[first].frame == 0) {
				mdSfx(4);
				_world.objects[first].frame = 1;
				_world.objects[first].quality = (uint8_t)seRoll(10, 15);
			} else {
				message("It has no effect.\n");
			}
		} else if (_world.objects[first].actor >= 0) {
			message(Describe::object(_world, _world.objects[first]) + " is all wet.\n");
		} else {
			message("The " + bare(_world.objects[first]) + " is all wet.\n");
		}
		empty();
		break;
	}
	case 23: { // sub_5C7C4: the barge's lever (item, 0x1A2) moves only once the story has come to it (flags 0x76 bits 0x20 and 0x40): "the lever seems stuck." else "Push lever to " and the direction it is pushed (the lever's frame is the direction halved: 0-3), any other key is "center." (frame 4)
		// APPROX(76): the original takes the direction from where the mouse was clicked (sub_32571); the arrow keys and the diagonals of the number pad do it here; the barge itself is moved by other code
		ObjList &al = _world.actors;
		if (!((al.talkFlags[0x76] & 0x20) && (al.talkFlags[0x76] & 0x40))) {
			message("the lever seems stuck.\n");
			break;
		}
		static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
		int lever = item;
		message("Push lever to ");
		mdAskKey([this, lever](int key) {
			int dir = key == KEY_UP ? 0 : key == KEY_PGUP ? 1 : key == KEY_RIGHT ? 2 : key == KEY_PGDN ? 3 : key == KEY_DOWN ? 4 : key == KEY_END ? 5 : key == KEY_LEFT ? 6 : key == KEY_HOME ? 7 : -1;
			mdSfx(0x11);
			if (dir < 0) {
				message("center.\n");
				_world.objects[lever].frame = 4;
			} else {
				message(std::string(NAMES[dir]) + ".\n");
				_world.objects[lever].frame = (uint8_t)(dir >> 1);
			}
			return true;
		});
		break;
	}
	case 68: // sub_5ED76: the manuscript (item, 0x58) on 0x54: the scene of actor 0x57 (his flag 0x40 is set and he talks)
		_world.actors.talkFlags[0x57] |= 0x40;
		startTalk(0x57);
		_talkEnd = [this]() { mdDreamFinish(0x57); }; // sub_3F615 / sub_3F61A: the dream scene ends
		break;
	case 43: { // sub_5EFB0 / sub_53C8D: a map (item, 0x96): the picture of MDMAP.LZC that its quality names fills the middle of the screen until a key is pressed ("Press any key...")
		Bytes pic;
		Shape shape;
		if (!_world.mdMapItem(o.quality, pic) || pic.size() <= 4 || !shape.load(&pic[4], pic.size() - 4))
			break;
		_mapPixels = shape.pixels;
		_mapW = shape.width;
		_mapH = shape.height;
		_mapShow = true;
		message("Press any key...");
		mdAskKey([this](int) {
			_mapShow = false;
			dissolve();
			message("\n");
			return true;
		});
		break;
	}
	case 72: { // sub_5D313: the valve (0xDC): "The canals are already working." (flag 0x40 of actor 0x76), or with flag 0x20 it is turned on (flag 0x40), else "There is no water pressure in the valve system."
		// APPROX(76): the water that then fills the canals (sub_14722, sub_3F7AC) is not done
		ObjList &al = _world.actors;
		if (al.talkFlags[0x76] & 0x40)
			message("The canals are already working.\n");
		else if (al.talkFlags[0x76] & 0x20)
			al.talkFlags[0x76] |= 0x40;
		else
			message("There is no water pressure in the valve system.\n");
		break;
	}
	case 45: { // sub_5C2E3: a panel (item, 0x1CA) works the cabinet (0x1C9) on its square by the cabinet's quality: 0-3 only say what happened, 4-6 are the scenes of sub_5BC53, sub_5BFBF and sub_5C183, 7 the valve; a broken (quality bit 2) or loose (bit 1) panel does nothing
		// APPROX(76): the scenes 5 and 6 are done (4 is the dream machine, md_dream.cpp); the midgame puzzle sub_53960 is not
		int q = o.quality;
		if (q & 2) {
			message("The panel is broken.\n");
			break;
		}
		if (q & 1) {
			message("The panel is not installed.\n");
			break;
		}
		int cabinet = seFind(0x1C9, o.x, o.y);
		if (cabinet < 0) {
			message("Panels are only installed onto cabinets.\n");
			break;
		}
		switch (_world.objects[cabinet].quality) {
		case 0:
			message("You are completely unsure what you just did.\n");
			break;
		case 1:
			message("You actuate the mechanism to no apparent effect.\n");
			break;
		case 2:
			message("Status lights change but you see no other effect.\n");
			break;
		case 3:
			message("Lights flash and change color but nothing else happens.\n");
			break;
		case 7:
			mdAction(72, item, first, second);
			break;
		case 4:
			mdDreamMachine(cabinet);
			break;
		case 5: // sub_5BFBF: the sprayer system (0x114 within five squares of the cabinet) treats Chsheket
		case 6: { // sub_5C183: the ruby lenses are aligned by typing the time
			if (_world.objects[cabinet].quality == 5) {
				int sp = -1;
				mdEach(o.x - 5, o.y - 5, o.x + 5, o.y + 5, [&](int i) {
					if (_world.objects[i].type == 0x114)
						sp = i;
					return false;
				});
				ObjList &al = _world.actors;
				if (sp < 0) {
					message("Funny, no sprayer near sprayer controls!\n");
					break;
				}
				int sq = _world.objects[sp].quality;
				if (!(sq & 1)) {
					message("There is no rubber in the sprayer system.\n");
				} else if (!(sq & 2)) {
					if (al.talkFlags[0x3E] & 0x10) {
						message("The rubber in the sprayer system is not flesh-colored.\n");
					} else {
						al.talkFlags[6] |= 4;
						startTalk(6);
					}
				} else {
					int who = -1;
					std::vector<int> here;
					_world.objectsAt(_world.objects[sp].x, _world.objects[sp].y, _world.objects[sp].z, here);
					for (int h : here)
						if (!_world.objects[h].deleted && _world.objects[h].actor >= 0)
							who = _world.objects[h].actor;
					int ck = _world.actorObject(6);
					if (who < 0) {
						message("Nobody is standing under the sprayer.\n");
					} else if (who != 6) {
						message("You don't think it would be safe to coat an animal or plant with rubber.\n");
					} else if (ck < 0 || _world.objects[ck].type != 0x165) {
						message("Chsheket has already been treated.\n");
					} else {
						_world.objects[ck].type = 0x162;
						al.talkFlags[6] |= 0x22;
						mdChsheketScene([this]() {
							startTalk(6);
							_talkEnd = [this]() { _world.actors.talkFlags[6] &= 0xDF; };
						});
					}
				}
				break;
			}
			ObjList &al = _world.actors;
			if (al.talkFlags[0x76] & 0x20) {
				message("The ruby lenses are already aligned.\n");
			} else if (!((al.talkFlags[0x2E] & 0x80) && (al.talkFlags[0x39] & 0x80) && (al.talkFlags[0x30] & 0x80))) {
				message("Some of the lenses are not responding.\n");
			} else {
				message("Alignment coordinate:\n");
				mdAskText([this](const std::string &text) {
					ObjList &t = _world.actors;
					int value = std::atoi(text.c_str()), now = gameClock.hour * 100 + gameClock.minute;
					if (!(now - 5 < value && now + 5 > value)) {
						message("It has no effect.\n");
						return;
					}
					if (gameClock.hour >= 0x12 || gameClock.hour <= 5) {
						message("You wait until dawn...*\n");
						_mdSleeping = true;
						int minutes = (0x1C - gameClock.hour) * 60 + (60 - gameClock.minute);
						advanceTime(minutes);
						_mdSleeping = false;
					}
					t.talkFlags[0x2E] |= 0x80;
					t.talkFlags[0x39] |= 0x80;
					t.talkFlags[0x30] |= 0x80;
					t.talkFlags[0x76] |= 0x20;
					mdMidgame(6, 3, [this]() {
						mdLensScene();
						_world.actors.talkFlags[5] |= 0x10;
						startTalk(5);
						_talkEnd = [this]() { _world.actors.talkFlags[5] &= 0xEF; };
					});
				});
			}
			break;
		}
		default:
			message("It has no effect.\n");
			break;
		}
		break;
	}
	case 67: { // sub_5CE4D: the ruby slippers (item, 0xC): on the ground they are picked up; in the pack each use (quality 0, 1) says "Click."; the third offers the Grand Finale
		// APPROX(76): picking up is not sub_3F8F0 (the Get command's weight and ownership checks); the Grand Finale (sub_3F789) is MARTIAN.EXE's ending, the way back to play (sub_3F77F) is its intermission
		World::Obj &s = _world.objects[item];
		if (!carriedObject(s)) {
			int holder = actingActor();
			World::Obj copy = s;
			int got = _world.addToInventory(holder, copy.type, copy.quality, copy.quantity);
			_world.objects[got].frame = copy.frame;
			_world.deleteObject(item);
			break;
		}
		if (s.quality < 2) {
			++s.quality;
			message("Click.\n");
			break;
		}
		message("You may use the ruby slippers to go home. If you choose to, you may now view the Grand Finale.\n\n");
		message("Afterwards, you will exit to DOS. You will be able to resume play from your last saved game.\n\n");
		message("Would you like to see the Grand Finale now? If so, press Y. To resume play now, hit N: (Y N)\n");
		mdAskKey([this](int key) {
			if (key != 'y' && key != 'Y' && key != 'n' && key != 'N')
				return false;
			if (key == 'y' || key == 'Y')
				_ending = 1; // sub_3F789: the Grand Finale (MARTIAN.EXE's ending), after which the game is over
			else
				_keyAfter = [this]() { mdMidgame(13, 1, nullptr); }; // sub_3F77F: the intermission of MIDGAMEE.LZC, then play goes on
			message(std::string(1, (char)key) + "\n");
			return true;
		});
		break;
	}
	case 24: { // sub_52F40: a lever or switch (0xC4, 0x137, 0x138): its quality says what it does (the table at cs:0062), its quantity is the number it shares with what it works. Quality 1 locks / unlocks the door (0xB3 or 0xE3 with that number in the low 7 bits of its quality) and sets the levers' frames; 2 opens / closes it (if the story has come to that: flag 0x73 bit 4 for the 0xE3, bit 0x10 for the 0xB3, else "the lever seems stuck.") and sets the levers' frames; 0xA, 0x14 and 0x15 are scenes (sub_3F5A0, sub_5328B, sub_53496; md_levers.cpp); another is "What an odd lever!"
		// APPROX(76): the three scenes and the part of quality 2 that is for a dream is done (the maze dream, 0x44); the scenes 0xA, 0x14 and 0x15 are in md_levers.cpp; the sound of the door (sub_3058D) is left out
		int q = o.quality, id = o.quantity;
		if (q == 0xA) {
			mdLeverBridge(item);
			break;
		}
		if (q == 0x14) {
			mdLeverPanel(item);
			break;
		}
		if (q == 0x15) {
			mdLeverWorld(item);
			break;
		}
		if (q != 1 && q != 2) {
			message("What an odd lever!\n");
			break;
		}
		int door = -1;
		std::vector<int> levers;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj &c = _world.objects[i];
			if (c.deleted || c.actor >= 0 || !c.onMap())
				continue;
			if (c.type == 0xB3 || c.type == 0xE3) {
				if ((c.quality & 0x7F) == id)
					door = (int)i;
			} else if ((c.type == 0x137 || c.type == 0x138 || c.type == 0xC4) && c.quality <= 2 && c.quantity == id && levers.size() < 4) {
				levers.push_back((int)i);
			}
		}
		if (door < 0) {
			message("Strangely, nothing happens.\n");
			break;
		}
		if (levers.empty()) {
			message("Strangely, it doesn't move.\n");
			break;
		}
		int state = 0;
		if (q == 1) {
			World::Obj &d = _world.objects[door];
			if (d.quality & 0x80) {
				d.quality &= 0x7F;
				state = 1;
			} else {
				d.quality |= 0x80;
			}
		} else {
			World::Obj &d = _world.objects[door];
			int f = d.frame;
			if ((d.type == 0xE3 && !(_world.actors.talkFlags[0x73] & 4)) || (d.type == 0xB3 && !(_world.actors.talkFlags[0x73] & 0x10))) {
				message("the lever seems stuck.\n");
				break;
			}
			if (f < 4) {
				d.frame = (uint8_t)((f & 2) + 9);
				state = 1;
			} else {
				d.frame = (uint8_t)((f & 2) + 1);
				if (_mdDreaming && _mdDreamId == 0x44) { // sub_52FB6: in the maze dream the first 0x18E decides: when it is at x 0x37 or more and y 0x37 or less (and the scene is not done) the scene of actor 0x54 ends the dream
					for (int a = 0xC0; a < ObjList::ACTORS; ++a) {
						int k = _world.actorObject(a);
						if (k < 0 || _world.objects[k].type != 0x18E)
							continue;
						const World::Obj &c = _world.objects[k];
						if (!(_world.actors.talkFlags[0x54] & 0x40) && c.z == z && c.x >= 0x37 && c.y <= 0x37) {
							mdDreamEnd(0x54);
							_world.actors.talkFlags[0x54] |= 2;
							startTalk(0x54);
							_talkEnd = [this]() { mdDreamWake(); };
							return;
						}
						break;
					}
				}
			}
		}
		for (int l : levers)
			_world.objects[l].frame = (uint8_t)state;
		mdSfx(0x11);
		break;
	}
	case 39: { // sub_5DB79: the drill (item, 0x1B9) bores the square its frame faces (frame 1 west, 3 north, 4 east, else south): an iron vein (0x1BD) gives iron ore (0x1BB), a coal vein (0x1BE) coal (0x1BC), the rock terrain 0xF0-0xFB rocks (0x1BA); somebody there is hurt (1-40); else "There is nothing to drill into." The ore lies on the first free square round the drill, starting by where it points ("There is no room left for the ore."), and a vein is used up by its quality
		static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		int mask = z == 0 ? 0x3FF : 0xFF;
		int actor = actingActor(), fr = o.frame, ix = o.x, iy = o.y;
		mdSfx(0x10);
		int fx = fr == 1 ? ix - 1 : fr == 4 ? ix + 1 : ix, fy = fr == 3 ? iy - 1 : fr == 1 || fr == 4 ? iy : iy + 1;
		fx &= mask;
		fy &= mask;
		std::vector<int> here;
		_world.objectsAt(fx, fy, z, here);
		int vein = -1, ore = -1;
		for (int i : here) {
			int t = _world.objects[i].type;
			if (!_world.objects[i].deleted && (t == 0x1BD || t == 0x1BE || t == 0xD5)) {
				vein = i;
				break;
			}
		}
		if (vein < 0) {
			int tile = _world.map.tile(z, fx, fy);
			if (tile >= 0xF0 && tile <= 0xFB) {
				ore = 0x1BA;
			} else {
				int victim = -1;
				for (size_t k = here.size(); k-- > 0 && victim < 0;) {
					const World::Obj &c = _world.objects[here[k]];
					if (!c.deleted && c.actor >= 0 && !(_world.actors.status[c.actor] & 0x10))
						victim = c.actor;
				}
				if (victim >= 0)
					_combat.applyDamage(actor, victim, seRoll(1, 40));
				else {
					message("There is nothing to drill into.\n");
					mdSfx(5);
				}
				break;
			}
		} else {
			int t = _world.objects[vein].type;
			ore = t == 0x1BD ? 0x1BB : t == 0x1BE ? 0x1BC : -1;
		}
		if (ore >= 0) {
			int start = fr == 1 ? 0 : fr == 3 ? 2 : fr == 4 ? 4 : 6, n = 0, ox = 0, oy = 0;
			for (; n < 8; ++n) {
				int d = (n + start) % 8;
				ox = (ix + DX[d]) & mask;
				oy = (iy + DY[d]) & mask;
				std::vector<int> there;
				_world.objectsAt(ox, oy, z, there);
				bool free = true;
				for (int i : there) {
					int t = _world.objects[i].type;
					if (!_world.objects[i].deleted && !(t >= 0x14E && t <= 0x150))
						free = false;
				}
				if (free && !(_world.flags.flags1[_world.map.tile(z, ox, oy) & (TileFlags::TILES - 1)] & 2))
					break;
			}
			if (n == 8) {
				message("There is no room left for the ore.\n");
				break;
			}
			seMake(ore, ox, oy, z, 1, 0);
		}
		if (vein >= 0) {
			if (ore < 0 || _world.objects[vein].quality == 1)
				_world.deleteObject(vein);
			else
				--_world.objects[vein].quality;
		}
		break;
	}
	case 53: { // sub_5D046: dreamstuff (item, 0x14B, a container) is imagined into what it holds: "You imagine nothing!" when empty; a thing (type below 0x156) is named and laid where the dreamstuff lay, or put in the pack of whoever has it, and the dreamstuff is used up
		// APPROX(76): a creature in the dreamstuff (a type from 0x156, brought to life by sub_2652C beside the party with the side that the quality names) is not done
		mdSfx(0x32);
		message("You imagine ");
		int inside = -1;
		for (size_t i = 0; i < _world.objects.size() && inside < 0; ++i)
			if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == item)
				inside = (int)i;
		if (inside < 0) {
			message("nothing!\n");
			break;
		}
		World::Obj thing = _world.objects[inside];
		if (thing.type >= 0x156)
			break;
		message(Describe::object(_world, thing) + "\n");
		World::Obj &d = _world.objects[item];
		if (!carriedObject(d)) {
			int dx = d.x, dy = d.y, dz = d.z;
			mdPlace(inside, dx, dy, dz);
		} else {
			const World::Obj *top = &d;
			while (top->location() == ObjRecord::IN_CONTAINER && top->parent >= 0)
				top = &_world.objects[top->parent];
			int holder = top->parent; // (the actor who has it)
			int got = _world.addToInventory(holder, thing.type, thing.quality, thing.quantity);
			_world.objects[got].frame = thing.frame;
			_world.deleteObject(inside);
		}
		_world.deleteObject(item);
		break;
	}
	case 35: { // sub_5B490: the pool table (item, 0x18F): a cue stick (0x191) must be in the hands; two balls (0x190, made with a random frame if missing) lie on the table's square and the one to the west; they are knocked about (random frames, clicks 0x1C-0x1E) until a roll of 0-40 is under the member's dexterity; then, with another such roll, "Good shot, old bean!"
		int actor = actingActor();
		bool cue = false;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj &c = _world.objects[i];
			cue |= !c.deleted && c.type == 0x191 && carriedObject(c) && c.location() == ObjRecord::READIED && c.parent == actor;
		}
		if (!cue) {
			message("You need a cue stick in your hands.\n");
			break;
		}
		int mask = z == 0 ? 0x3FF : 0xFF;
		int tx = o.x, ty = o.y;
		int frames = _world.baseTile.firstTile[0x191] - _world.baseTile.firstTile[0x190] - 1;
		auto ball = [&](int bx) {
			int b = seFind(0x190, bx, ty);
			if (b < 0) {
				b = seMake(0x190, bx, ty, z, 0, 0);
				_world.objects[b].frame = (uint8_t)seRoll(0, frames);
			}
			return b;
		};
		int b1 = ball((tx - 1) & mask), b2 = ball(tx);
		int dex = _world.actors.dexterity[actor];
		int ok = _world.actorObject(actor);
		if (ok >= 0) {
			int st = _world.objects[ok].status;
			if (st & 0x40)
				dex = std::max(1, dex - 3);
			if (st & 0x80)
				dex = std::min(30, dex + 3);
		}
		if (_world.actors.status[actor] & 4)
			dex = 1;
		for (int n = 0; n < 1000; ++n) {
			if (n)
				mdSfx(0x1C + seRoll(0, 2));
			mdSfx(0x1C + seRoll(0, 2));
			_world.objects[b1].frame = (uint8_t)seRoll(0, frames);
			_world.objects[b2].frame = (uint8_t)seRoll(0, frames);
			if (seRoll(0, 40) >= dex)
				continue;
			break;
		}
		if (seRoll(0, 40) < dex)
			message("Good shot, old bean!\n");
		break;
	}
	case 47:
	case 61: { // sub_5B0A0: radium. A chunk (0x1C0) used on itself on the ground uses the thing beneath it; touching it without tongs (0x88, worn), without telekinesis and not as the mechanical man poisons ("OUCH. It is very hot."). A chunk into a machine (0x122): "The radium has been installed." (frame + 1, flags 0x74 bit 4, and 0x60 bit 4 if 0x74 has bit 1); radium blocks (0x1C1) charge a battery (0xF0 / 0xF1: its quantity up to 0xF0, 30 a block, "fully charged" above 0xD2)
		// APPROX(76): the number of blocks is not asked (sub_159A9): all of them go in, up to what is needed
		int other = first, actor = actingActor();
		if (other < 0)
			break;
		int type = _world.objects[other].type;
		if (item == other && type == 0x1C0) {
			if (carriedObject(_world.objects[other])) {
				message("It has no effect.\n");
				break;
			}
			int under = -1;
			std::vector<int> here;
			_world.objectsAt(_world.objects[other].x, _world.objects[other].y, _world.objects[other].z, here);
			for (size_t i = 0; i < here.size(); ++i)
				if (here[i] == other && i > 0)
					under = here[i - 1];
			if (under < 0 || carriedObject(_world.objects[under])) {
				message("It has no effect.\n");
				break;
			}
			other = under;
			type = _world.objects[other].type;
		}
		bool tongs = false;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj &c = _world.objects[i];
			tongs |= !c.deleted && c.type == 0x88 && carriedObject(c) && c.location() == ObjRecord::READIED && c.parent == actor;
		}
		if (!mdPsychic(actor, 0) && !tongs && actor != 6) {
			_world.actors.status[actor] |= 8;
			message("OUCH. It is very hot.\n");
		}
		message("\n");
		const World::Obj &it = _world.objects[item];
		if (it.type == 0x1C0) {
			if (type != 0x122) {
				message("It has no effect.\n");
				break;
			}
			_world.deleteObject(item);
			mdSfx(4);
			message("The radium has been installed.\n");
			_world.objects[other].frame = 1;
			_world.actors.talkFlags[0x74] |= 4;
			if (_world.actors.talkFlags[0x74] & 1)
				_world.actors.talkFlags[0x60] |= 4;
		} else if (it.type == 0x1C1) {
			World::Obj &bat = _world.objects[other];
			int have = bat.quantity, blocks = _world.quantityOf(it);
			if (have > 0xD2) {
				message("The " + std::string(Describe::object(_world, bat)) + " is fully charged.\n");
				break;
			}
			if (have + blocks * 30 > 0xF0) {
				blocks = (0xF0 - have) / 30;
				message("The " + std::string(Describe::object(_world, bat)) + " only needed " + std::to_string(blocks) + " radium blocks.\n");
				message("The " + std::string(Describe::object(_world, bat)) + " is fully charged.\n");
			}
			bat.quantity = (uint8_t)(have + blocks * 30);
			if (_world.quantityOf(it) == blocks)
				_world.deleteObject(item);
			else
				_world.setQuantity(_world.objects[item], _world.quantityOf(it) - blocks);
		} else {
			message("It has no effect.\n");
		}
		break;
	}
	case 15: { // sub_5AAA1: a shovel (item) with a dirt pile (first) on another thing (second): on the ground it is recipe 12; things are buried in a hole (0x101) under them by throwing the pile over them: not people, not the shovel itself, not where there is a pile (0x102 or 0xFB) already, a hole is needed, only one seed (0xFC) at a time; everything above the hole goes into it, the pile covers it (a seed makes it a seed mound 0xFB: "You planted the Martian seed."), and what lay in the hole where the pile was spills out
		if (first < 0)
			break;
		if (second < 0) {
			mdAction(12, item, first, second);
			break;
		}
		auto fail = [&](const std::string &text) {
			message(text);
			mdSfx(5);
			_mdFail = 1;
		};
		const World::Obj target = _world.objects[second];
		if (target.actor >= 0) {
			fail("Don't bury people on Mars!\n");
			break;
		}
		if (item == second) {
			fail("You can't bury something using itself!\n");
			break;
		}
		int tx = target.x, ty = target.y;
		if (seFind(0x102, tx, ty) >= 0 || seFind(0xFB, tx, ty) >= 0) {
			fail("You can't pile any more dirt there.\n");
			break;
		}
		int hole = seFind(0x101, tx, ty);
		if (hole < 0) {
			message("You must bury the " + std::string(Describe::object(_world, target)) + " in a hole.\n");
			_mdFail = 1;
			break;
		}
		mdSfx(0x1B);
		std::vector<int> here, above;
		_world.objectsAt(tx, ty, z, here);
		int newType = 0x102, count = 0, seeds = 0;
		bool failed = false;
		for (size_t i = here.size(); i-- > 0 && !failed;) { // (from the top down to the hole)
			const World::Obj &o = _world.objects[here[i]];
			if (o.type == 0x101)
				break;
			++count;
			if (o.actor >= 0) {
				fail("Don't bury people on Mars!\n");
				failed = true;
			} else if (o.type == 0xFC) {
				if (seeds++) {
					fail("You can't bury anything here.\n");
					failed = true;
				}
				newType = 0xFB;
			}
			above.push_back(here[i]);
		}
		if (failed)
			break;
		for (int i : above) {
			World::Obj o = _world.objects[i];
			int tile = _world.baseTile.firstTile[o.type] + o.frame;
			if (_world.flags.flags3[tile & (TileFlags::TILES - 1)] & 0x10)
				continue; // (to be ignored)
			o.status = ObjRecord::IN_CONTAINER;
			o.parent = hole;
			o.x = o.y = 0;
			o.z = 0;
			_world.objects.push_back(o);
			_world.deleteObject(i);
		}
		int pile = first, ox = _world.objects[pile].x, oy = _world.objects[pile].y;
		mdPlace(pile, tx, ty, z);
		_world.objects[pile].frame = 0;
		_world.objects[pile].status &= 0xDF;
		mdSfx(0x1B);
		if (newType == 0xFB) {
			_world.objects[pile].type = 0xFB;
			message("You planted the Martian seed.\n");
		} else {
			message(count == 1 ? "It is covered with dirt.\n" : "They have been covered with dirt.\n");
		}
		mdSpill(ox, oy);
		break;
	}
	case 10: { // sub_5A39C: a digging tool (item) on a pod plant (first, 0xFB): a dirt pile (0x102) goes on the first free square round the member (none: "You can't dig here."), the seed (0xFC) in the hole under the plant (0x101) is laid on its square with frame 1, what else was in the hole is thrown away, and the plant is pulled up
		if (first < 0)
			break;
		int mask = z == 0 ? 0x3FF : 0xFF;
		int me = _world.actorObject(actingActor());
		static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		int nx = 0, ny = 0;
		bool found = false;
		for (int i = 0; i < 8 && !found && me >= 0; ++i) {
			nx = (_world.objects[me].x + DX[i]) & mask;
			ny = (_world.objects[me].y + DY[i]) & mask;
			std::vector<int> here;
			_world.objectsAt(nx, ny, z, here);
			if (!here.empty() || (_world.flags.flags1[_world.map.tile(z, nx, ny) & (TileFlags::TILES - 1)] & 2))
				continue;
			found = true;
		}
		if (!found) {
			message("You can't dig here.\n");
			break;
		}
		seMake(0x102, nx, ny, z, 1);
		int plant = first, px = _world.objects[plant].x, py = _world.objects[plant].y;
		int hole = seFind(0x101, px, py);
		if (hole < 0) {
			message("It has no effect.\n");
			break;
		}
		bool firstOne = true;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			World::Obj &c = _world.objects[i];
			if (c.deleted || c.location() != ObjRecord::IN_CONTAINER || c.parent != hole)
				continue;
			if (firstOne && c.type == 0xFC) {
				if (c.frame == 0)
					c.frame = 1;
				mdPlace((int)i, px, py, z);
			} else if (!firstOne) {
				_world.deleteObject((int)i);
			}
			firstOne = false;
		}
		if (_world.objects[plant].frame > 0)
			message("You uprooted the pod plant.\n");
		mdSfx(0x1B);
		_world.deleteObject(plant);
		break;
	}
	case 37: { // sub_5E445: a bottle of the potash puzzle (item 0xEB, its frame: 0 potash, 1 phosphorous, 2 acid, 3 nitrogen) on a mound (first, 0xFB) with a seed (0xFC) on its square or in the hole there (0x101): each of the three compounds can be poured once, bit 4, 2, 1 of the mound's quality; acid destroys the seed and turns the mound into a pile; the bottle is used up (also when there is no seed: "It has no effect."); with 0xF the seed gets the time as its growth stamp
		if (first < 0)
			break;
		int mound = first, mx = _world.objects[mound].x, my = _world.objects[mound].y, kind = _world.objects[item].frame;
		int seed = seFind(0xFC, mx, my);
		if (seed < 0) {
			int hole = seFind(0x101, mx, my);
			if (hole >= 0)
				for (size_t i = 0; i < _world.objects.size() && seed < 0; ++i) {
					const World::Obj &c = _world.objects[i];
					if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == hole && c.type == 0xFC)
						seed = (int)i;
				}
		}
		if (seed < 0) {
			_world.deleteObject(item);
			message("It has no effect.\n");
			break;
		}
		int q = _world.objects[mound].quality;
		auto pour = [&](int bit, const char *text) {
			if (!(q & bit)) {
				message(text);
				q |= bit;
			} else {
				message("It has no effect.\n");
			}
		};
		if (kind == 0) {
			pour(4, "You pour the potash mixture onto the mound.\n");
		} else if (kind == 1) {
			pour(2, "You pour the phosphorous solution onto the mound.\n");
		} else if (kind == 3) {
			pour(1, "You pour the nitrogen compound onto the mound.\n");
		} else if (kind == 2) {
			message("The seed is destroyed by acid.\n");
			mdSfx(5);
			_world.deleteObject(seed);
			_world.objects[mound].type = 0x102;
			_world.objects[mound].quantity = 0;
			q = 0;
		} else {
			message("It has no effect.\n");
		}
		_world.objects[mound].quality = (uint8_t)q;
		_world.deleteObject(item);
		if (q == 0xF && !_world.objects[seed].deleted && _world.objects[seed].frame == 0 && _world.actors.globals.size() > 7) {
			_world.objects[seed].quality = _world.actors.globals[6]; // (the time: byte_41126 / byte_41127)
			_world.objects[seed].quantity = _world.actors.globals[7];
		}
		break;
	}
	case 74: { // sub_5D357: a bottle of oxygenated air (item) on a member of the party or on a dead body (0x155, quality = the actor): the member is "revived!" with all the hit points, a body of a member (actor below 0x10) gets up, another is "beyond help" (and goes); one bottle is used up
		// APPROX(76): the body is raised by World::resurrect (spells), not by sub_4F360 (which looks for a free square round the body and gives the side 0x40)
		if (first < 0)
			break;
		const World::Obj &t = _world.objects[first];
		bool member = t.actor >= 0 && (_world.actors.status[t.actor] & 0x80);
		auto bare = [&](const World::Obj &o) {
			std::string s = Describe::object(_world, o);
			for (const char *a : {"a ", "an ", "the "})
				if (s.compare(0, strlen(a), a) == 0)
					return s.substr(strlen(a));
			return s;
		};
		if (t.type != 0x155 && !member) {
			message("The " + bare(t) + " doesn't need oxygenated air.\n");
			mdSfx(5);
			break;
		}
		if (t.type == 0x155) {
			int dead = t.quality;
			if (dead >= 0x10 || !_world.resurrect(dead)) {
				message("The " + bare(t) + " is beyond help.\n");
				mdSfx(5);
				if (dead >= 0x10)
					_world.deleteObject(first);
			} else {
				_world.actors.status[dead] = (uint8_t)((_world.actors.status[dead] & 0x9F & 0xF7) | 0x40);
				int k = _world.actorObject(dead);
				message(Describe::object(_world, _world.objects[k]) + " is revived!\n");
				mdSfx(4);
			}
		} else {
			message(Describe::object(_world, t) + " is revived!\n");
			mdSfx(4);
			_world.actors.hp[t.actor] = (uint8_t)ActorStats::maxHealth(_world, t.actor);
		}
		consumeOne(item);
		break;
	}
	case 52: { // sub_5C6C7: the headgear (item, 0x128) on a dream machine chair (0x120, or 0x121: the one at its square): the chair gets its headgear (a new thing 0x64, frame 1), the headgear is used up, and the story flags 0x74 bit 4 (and 0x60 bit 4 if 0x74 has bit 1) are set
		if (first < 0)
			break;
		int chair = first;
		if (_world.objects[chair].type == 0x121) {
			chair = seFind(0x120, _world.objects[chair].x, _world.objects[chair].y);
			if (chair < 0) {
				message("It has no effect.\n");
				break;
			}
		}
		int cx = _world.objects[chair].x, cy = _world.objects[chair].y;
		int head = seMake(0x64, cx, cy, z, 0, 0);
		_world.objects[head].status = 1;
		_world.objects[head].frame = 1;
		_world.deleteObject(item);
		message("The headgear is installed.\n");
		_world.actors.talkFlags[0x74] |= 0x10;
		if (_world.actors.talkFlags[0x74] & 1)
			_world.actors.talkFlags[0x60] |= 4;
		break;
	}
	case 46: { // sub_5B83A: a belt part (item, 0x90) on a roller (0xC0, first): from its leftmost roller whose frame is 0 on to the right every roller becomes 0xBC and every fifth gets a 0xBD by it; rollers that are not whole ("Ooops. These rollers can never be fixed!") do nothing; the item is used up and flag 4 of actor 0x72 set
		if (first < 0)
			break;
		int y0 = _world.objects[first].y, dx = _world.objects[first].x, r = first;
		int mask = z == 0 ? 0x3FF : 0xFF;
		while (r >= 0 && _world.objects[r].frame != 0 && _world.objects[r].type == 0xC0) { // (to the left until a roller with frame 0)
			dx = (_world.objects[r].x - 1) & mask;
			r = seFind(0xC0, dx, y0);
		}
		if (r < 0 || _world.objects[r].type != 0xC0) {
			message("Ooops. These rollers can never be fixed!\n");
			break;
		}
		int count = 4;
		while (r >= 0) {
			_world.objects[r].type = 0xBC;
			if (count == 0) {
				count = 4;
				int belt = seMake(0xBD, dx, y0, z, 0, 0);
				_world.objects[belt].status = 1;
			}
			--count;
			dx = (dx + 1) & mask;
			r = seFind(0xC0, dx, y0);
		}
		_world.deleteObject(item);
		_world.actors.talkFlags[0x72] |= 4;
		break;
	}
	case 19: { // sub_5D5A7: fire (a lit torch or lamp, item) on something: paper money (0x84) flares into a pyre; what is in the list of ds:0D94 is "incinerated"; anything else "It has no effect."
		// APPROX(76): the burning of the pyre (sub_513BC, which spreads the fire) and the burn of the carrier of paper money are not done
		if (first < 0)
			break;
		static const uint16_t BURNS[15] = {0x18, 0x84, 0xB9, 0x3E, 0x65, 0x6B, 0x94, 0x96, 0x97, 0x9E, 0xF3, 0xFC, 0x1BC, 0x1BF, 0x100};
		const World::Obj &t = _world.objects[first];
		if (t.type == 0x84) {
			message("The paper money flares into a great pyre!\n");
			if (!carriedObject(t)) {
				int px = t.x, py = t.y;
				seMake(0x85, px, py, z, 0, 0);
			}
			_world.deleteObject(first);
			break;
		}
		bool burns = false;
		for (uint16_t b : BURNS)
			burns |= b == t.type;
		if (burns) {
			std::string s = Describe::object(_world, t);
			for (const char *a : {"a ", "an ", "the "})
				if (s.compare(0, strlen(a), a) == 0) {
					s = s.substr(strlen(a));
					break;
				}
			message("\nYou incinerated the " + s + ".\n");
			mdSfx(9);
			_world.deleteObject(first);
		} else {
			message("It has no effect.\n");
			mdSfx(5);
		}
		break;
	}
	case 69: // sub_5EDA3: the mirror (0x93): only at one place (x 0x76-0x78, y 0xCA-0xCC, level 2) does it show somebody (flag 0x40 of actor 0x50, who talks); elsewhere "You see yourself."
		if (x >= 0x76 && x <= 0x78 && y >= 0xCA && y <= 0xCC && z == 2) {
			_world.actors.talkFlags[0x50] |= 0x40;
			startTalk(0x50);
			_talkEnd = [this]() { mdDreamFinish(0x50); };
		} else {
			message("You see yourself.\n");
		}
		break;
	case 0: // sub_59480: the folded tent: the camp (md_rest.cpp)
		mdTent(item);
		break;
	case 8: { // sub_59D15: pliers (item) on a cable spool (first, used up) to a tower top or a power cable (second): needs the story to be at the right point (flags 0x73 bit 4 and 0x71 bit 8), and rubber gloves (0x26) worn by the Avatar, else a shock; the others in the party only comment
		ObjList &al = _world.actors;
		if (_mdDist > 1) {
			message("The work is too precise to perform telekinetically.\n");
			break;
		}
		if (!(al.talkFlags[0x73] & 4) || (al.talkFlags[0x71] & 8)) {
			message("The cable does not need replacement.\n");
			break;
		}
		int actor = actingActor();
		if (actor != 1) {
			al.talkFlags[2] |= 0x10;
			_talkEnd = [this]() { _world.actors.talkFlags[2] &= 0xEF; };
			startTalk(actor);
			break;
		}
		int gloves = -1;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj &c = _world.objects[i];
			if (!c.deleted && c.type == 0x26 && carriedObject(c) && c.location() == ObjRecord::READIED && c.parent == actor)
				gloves = (int)i;
		}
		if (gloves < 0) { // the shock (sub_18F7D is its flash)
			_combat.applyDamage(actor, actor, seRoll(0, ActorStats::maxHealth(_world, actor) / 2));
			if (memberNear(2)) {
				al.talkFlags[2] |= 4;
				_talkEnd = [this]() { _world.actors.talkFlags[2] &= 4; };
				startTalk(2);
			}
			break;
		}
		mdSfx(0x1F);
		consumeOne(first);
		al.talkFlags[0x73] |= 0x10;
		mdLamps(); // sub_3F745
		mdSceneReset(); // sub_3F798
		break;
	}
	case 18: { // sub_59EE7: a tool (item) on the hatch (first, 0x1AB): only the Avatar is strong enough; the first time (flag 0x10 of actor 0x10 not yet set) the people nearby talk (flag 4), the next time the hatch breaks (0x1AC), another scene talks (actor 0x12, flags 0x48) and a minute goes by
		// APPROX(76): the broken hatch moves one square down and right (sub_2CFE2) as the original does
		ObjList &al = _world.actors;
		int actor = actingActor();
		if (actor != 1) {
			message(Describe::object(_world, _world.objects[_world.actorObject(actor)]) + " is not strong enough.\n");
			break;
		}
		if (!(al.talkFlags[0x10] & 0x10)) {
			al.talkFlags[0x10] |= 4;
			startTalk(0x10);
			break;
		}
		al.talkFlags[0x12] |= 0x48;
		int hatch = first;
		_talkEnd = [this, hatch]() { // after the talk
			World::Obj &h = _world.objects[hatch];
			h.type = 0x1AC;
			h.frame = 0;
			_world.actors.talkFlags[0x10] |= 0x20;
			int mask = z == 0 ? 0x3FF : 0xFF;
			mdPlace(hatch, (h.x + 1) & mask, (h.y + 1) & mask, h.z);
			advanceTime(1);
			mdMidgame(1, 2, nullptr); // sub_3F78E: the intermission of MIDGAME2.LZC
		};
		startTalk(0x12);
		break;
	}
	case 20: { // sub_5A01D: a knife (item) on a covered Martian seed (first, 0xFB): only a ripe one (frame 3) opens, and then (frame 4) an unconscious Martian (0x123) falls out and the seed is temporary; "It is not fully grown." / "The pod is already open." otherwise
		World::Obj &pod = _world.objects[first];
		if (pod.frame != 3) {
			message(pod.frame < 3 ? "It is not fully grown.\n" : "The pod is already open.\n");
			break;
		}
		pod.frame = 4;
		int px = pod.x, py = pod.y, pz = pod.z;
		if (_mdDreaming) { // in a dream the pod holds the person of the scene 0x56, who talks, and the dream is over
			int person = _world.actorObject(0x56);
			if (person >= 0)
				mdPlace(person, px, py, pz);
			mdSfx(3);
			_world.actors.talkFlags[0x56] |= 0x88;
			startTalk(0x56);
			_talkEnd = [this]() { mdDreamFinish(0x56); };
			break;
		}
		int martian = seMake(0x123, px, py, pz, 1, 0);
		(void)martian;
		message("An unconscious Martian falls out of the pod.\n");
		_world.objects[first].status |= 0x20;
		_world.actors.talkFlags[0x61] |= 8;
		break;
	}
	case 55: { // sub_5D298: the magical healing elixir (item) on somebody (first): on actor 0x68 it starts his scene (flag 0x40); on the Avatar it heals him to the full if he is hurt, "It has no effect." otherwise
		ObjList &al = _world.actors;
		int who = first >= 0 ? _world.objects[first].actor : -1;
		if (who == 0x68) {
			al.talkFlags[0x68] |= 0x40;
			startTalk(0x68);
		} else if (who == 1 && al.hp[1] < ActorStats::maxHealth(_world, 1)) {
			message("\n" + Describe::object(_world, _world.objects[_world.actorObject(1)]) + " is healed.\n");
			al.hp[1] = (uint8_t)ActorStats::maxHealth(_world, 1);
		} else {
			message("It has no effect.\n");
		}
		break;
	}
	case 26: { // sub_5E988: a Martian berry (0x49-0x4C) is eaten: the three psychic numbers of the acting member (ds:16B0, `mdPsychic`) go up by one (a number of 10 stays within 0-15 and wraps there), or the fourth kind makes the eater ill
		if (actingActor() == 6) {
			message("A mechanical person can't eat berries!\n");
			break;
		}
		int actor = actingActor(), kind = o.type - 0x49, sensed = 0;
		mdSfx(0x32);
		if (kind == 0)
			sensed = mdPsychic(actor, 0) ? _world.actors.level[actor] : 0;
		else if (kind == 1 || kind == 2)
			sensed = mdPsychic(actor, kind);
		else if (kind != 3) {
			message("You eat a Martian berry. You feel a strange feelings, like the berries were really odd.\n");
			break;
		}
		message(std::string("You eat a Martian berry. You feel ") + (sensed ? "an increase in the" : "a") + " strange ");
		if (kind == 0) {
			message("relationship with things around you.\n");
			mdSetPsychic(actor, 0, (mdPsychic(actor, 0) + 1) & 15);
		} else if (kind == 1) {
			message("sensitivity to the feelings of objects around you.\n");
			mdSetPsychic(actor, 1, (mdPsychic(actor, 1) + 1) & 15);
		} else if (kind == 2) {
			message("sense of your spatial location.\n");
			mdSetPsychic(actor, 2, (mdPsychic(actor, 2) + 1) & 15);
		} else {
			message("sudden flush, dizziness, and nausea.\n");
			_combat.applyDamage(actor, actor, seRoll(5, 20) + seRoll(5, 20));
			_world.actors.globals[0x14] = (uint8_t)(_world.actors.globals[0x14] + seRoll(1, 2)); // the counter of the dizziness (byte_41136 = globals[0x14]; Game::step)
			_world.actors.status[actor] &= 0xF7;
		}
		consumeOne(item);
		break;
	}
	case 54: { // sub_5CF05: the dreamstuff hoard (0x1C7): somebody with the second psychic power (the high half of ds:16B0) pulls out a vial (0x14B) holding one thing, 0x31-0x38 by chance or, the first time (quality not 0), 0x139
		// APPROX(76): the "Blocked!" line-of-sight test and the missile that carries the dreamstuff across a gap (sub_1B2B8, sub_18A0C) are left out; Use reaches one square
		int actor = actingActor();
		if (mdPsychic(actor, 1) == 0) {
			message("You lack the mental power to affect the dreamstuff hoard.\n");
			break;
		}
		if (_world.carriedWeight(actor) + _world.weightOfType(0x14B, 1) > _world.actors.strength[actor] * 20) {
			message("You are carrying too much already.\n");
			break;
		}
		int vial = _world.addToInventory(actor, 0x14B, 0, 1);
		message("You pull some of the dreamstuff from the hoard.\n");
		int thing = _world.objects[item].quality ? 0x139 : seRoll(0x31, 0x38);
		seFill(vial, thing, 1);
		_world.objects[item].quality = 0;
		break;
	}
	case 58: { // sub_5CAFA: the seed plant (item): from frame 1 on one seed (0x9E) can be taken, the plant starts again at frame 0 with a growth number of 10 to 15 in its quality
		if (o.frame < 1) {
			message("No seed to harvest yet.\n");
			break;
		}
		if (!seGive(actingActor(), 0x9E, 1)) {
			message("You are carrying too much already.\n");
			break;
		}
		World::Obj &plant = _world.objects[item];
		plant.frame = 0;
		plant.quality = (uint8_t)seRoll(10, 15);
		break;
	}
	case 40: { // sub_5AFA9: a ray gun (0x2D has no charges to count) says its setting and asks for a new one: R rifle (quality 1), S shotgun (2), C combination (0); Enter leaves it
		int q = o.quality;
		message(std::string("It is set to \"") + (q == 0 ? "Combination" : q > 1 ? "Shotgun" : "Rifle") + "\".");
		if (o.type != 0x2D)
			message("  It has " + std::to_string((int)o.quantity) + " charges left.");
		message("  New setting (R/S/C)?\n");
		int gun = item;
		mdAskKey([this, gun](int key) {
			int c = key >= 'a' && key <= 'z' ? key - 32 : key;
			if (c != 'S' && c != 'R' && c != 'C' && c != KEY_ENTER && c != '\n' && c != '\r')
				return false;
			if (c == 'C') {
				message("Combination\n");
				_world.objects[gun].quality = 0;
			} else if (c == 'R') {
				message("Rifle\n");
				_world.objects[gun].quality = 1;
			} else if (c == 'S') {
				message("Shotgun\n");
				_world.objects[gun].quality = 2;
			}
			return true;
		});
		break;
	}
	case 59: { // sub_5CC45: a seed (item): "Location: " asks for a square (the cursor; none is "nowhere."); the seed must go in ground that can be dug (the classes of sub_3231F), "Won't grow there!" else
		message("Location: ");
		_mdStage = 3;
		_pending = 'Z';
		_cursor = true;
		_cx = _cy = 5;
		_mdAsync = true;
		break;
	}
	case 36: { // sub_5B6F7: the pipe organ: organ music (0x199) on the organ (0xA5 next to it) or an organ with the music beside it (up and to the left) plays the Toccata; else the keys 1-0 play notes until another key is pressed. APPROX(76): the Toccata itself (sub_306A5) is only named
		int music = -1;
		int organ = item;
		if (o.type == 0x199) {
			if (carriedObject(o)) {
				message("Organ music must be played on a pipe organ.\n");
				break;
			}
			music = item;
			organ = seFind(0xA5, o.x + 1, o.y);
			if (organ < 0) {
				message("Organ music must be played on a pipe organ.\n");
				break;
			}
		}
		if (music < 0) {
			int ox = _world.objects[organ].x - 1, oy = _world.objects[organ].y;
			std::vector<int> there;
			_world.objectsAt(ox, oy, z, there);
			for (int i : there)
				if (_world.objects[i].type == 0x199 && music < 0)
					music = i;
		}
		if (music >= 0) {
			message("Tocatta and Fugue in D minor (J.S. Bach).\n");
			break;
		}
		message("Press keys 1-0 to play -");
		mdAskKey([this](int key) {
			if (key >= '0' && key <= '9') {
				mdSfx(key - 10);
				return false;
			}
			return true;
		});
		break;
	}
	case 25: { // sub_5B993: the cannon fires in the direction of its frame (0 north, 1 east, 2 south, 3 west): the ball flies up to six squares to the first square with a person; a door (0xAD, frame below 4) there is shaken (with steel balls, quality not 0: two frames on, "Kaboom! You blew the door down!" from frame 2) or "Splat!" without; the burst hurts everybody in the 3 x 3 squares (1-15 twice) and the things of ds:0E5C that have a quantity.
		// APPROX(76): a wall does not stop the ball here (the flight that is seen, sub_1E453's, does stop at it)
		static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		static const int BURSTS[5] = {0xB3, 0x184, 0x133, 0x12C, 0xD9};
		int mask = z == 0 ? 0x3FF : 0xFF;
		int dir = (o.frame & 3) * 2, cannon = item;
		message("\nFire!\n");
		mdSfx(0x30);
		int ex = (o.x + DX[dir]) & mask, ey = (o.y + DY[dir]) & mask;
		auto personAt = [&](int sx, int sy) {
			std::vector<int> here;
			_world.objectsAt(sx, sy, z, here);
			for (int i : here)
				if (!_world.objects[i].deleted && _world.objects[i].actor >= 0 && !(_world.actors.status[_world.objects[i].actor] & 0x10))
					return true;
			return false;
		};
		for (int step = 0; step < 6 && !personAt(ex, ey); ++step) {
			ex = (ex + DX[dir]) & mask;
			ey = (ey + DY[dir]) & mask;
		}
		flyMissiles(0x105, 0, z, o.x, o.y, {{ex, ey}}, 6); // the ball
		int door = 0; // 1 splat, -1 blown down
		std::vector<int> there;
		_world.objectsAt(ex, ey, z, there);
		for (int i : there) {
			World::Obj &d = _world.objects[i];
			if (d.deleted || d.type != 0xAD || d.frame >= 4)
				continue;
			if (_world.objects[cannon].quality == 0) {
				door = 1;
			} else {
				int before = d.frame;
				d.frame = (uint8_t)(before + 2);
				if (before > 1)
					door = -1;
			}
		}
		if (door != -1) {
			ex = (ex + DX[(dir + 4) & 7]) & mask;
			ey = (ey + DY[(dir + 4) & 7]) & mask;
		}
		mdSfx(0xB);
		blastPieces(0x107, ex, ey);
		for (int dx = -1; dx <= 1; ++dx)
			for (int dy = -1; dy <= 1; ++dy) {
				std::vector<int> around;
				_world.objectsAt((ex + dx) & mask, (ey + dy) & mask, z, around);
				for (int i : around) {
					if (_world.objects[i].deleted)
						continue;
					int dmg = seRoll(1, 15) + seRoll(1, 15);
					if (_world.objects[i].actor >= 0) {
						_combat.applyDamage(1, _world.objects[i].actor, dmg);
					} else {
						bool burst = false;
						for (int t : BURSTS)
							burst |= t == _world.objects[i].type;
						if (burst && _world.objects[i].quantity != 0) {
							if (_world.objects[i].quantity > dmg)
								_world.objects[i].quantity = (uint8_t)(_world.objects[i].quantity - dmg);
							else
								_world.deleteObject(i);
						}
					}
				}
			}
		if (door > 0) {
			message("Splat! There is no effect.\n");
			mdSfx(5);
		} else if (door < 0) {
			message("Kaboom! You blew the door down!\n");
			mdSfx(4);
			_world.actors.talkFlags[0x41] |= 4;
		}
		break;
	}
	case 60: { // sub_5E690: oil (0xEB) on a rusted door (quality 0xC0 or more): "The door is unstuck." (the 0x80 bit goes), the oil is used up; on a door that is not rusted "This door is not rusted."; on the ground of terrain 8 a story flag of actor 0x51 is set (APPROX(76): the scene that follows, sub_3F864 / sub_3F615, is left out)
		if (o.type == 0xEB && o.frame != 4) {
			message("It has no effect.\n");
			break;
		}
		if (first < 0) {
			int mask = z == 0 ? 0x3FF : 0xFF;
			if (_world.map.tile(z, _mdSqX[1] & mask, _mdSqY[1] & mask) == 8) {
				_world.actors.talkFlags[0x51] |= 0x40;
				startTalk(0x51);
				_talkEnd = [this]() { mdDreamFinish(0x51); };
			} else
				message("It has no effect.\n");
			break;
		}
		World::Obj &door = _world.objects[first];
		int t = door.type;
		if (!(t == 0xB3 || t == 0xE3 || t == 0x1A5 || t == 0x98 || t == 0xDB || t == 0xDE)) {
			message("It has no effect.\n");
			break;
		}
		int q = door.quality;
		if (q - 0x80 < 0x40) {
			message("This door is not rusted.\n");
			break;
		}
		door.quality = (uint8_t)(q + 0x80);
		message("The door is unstuck.\n");
		mdSfx(4);
		consumeOne(item);
		break;
	}
	case 44: { // sub_5EFC8: a door (or hatch) opens and shuts: locked (quality bit 0x80) it is not; somebody in it blocks it; else frame bit 2 turns over
		if (o.quality & 0x80) {
			message("It is locked.\n");
			break;
		}
		std::vector<int> there;
		_world.objectsAt(o.x, o.y, o.z, there);
		bool blocked = false;
		for (int i : there)
			blocked |= _world.objects[i].actor >= 0;
		if (blocked) {
			message("Blocked!\n");
			break;
		}
		o.frame ^= 2;
		break;
	}
	case 34: { // sub_5EF0C: a container: frame 2 is shut (a wooden crate 0x56 is locked, a 0x11C is nailed shut), frame 1 closed opens and lets its contents spill out
		       // (sub_14D04), frame 0 open closes. APPROX(76): which of the two texts goes with which type was read from a listing without its labels
		if (o.frame == 2) {
			if (o.type == 0x56)
				message("It is locked.\n");
			else if (o.type == 0x11C)
				message("It is nailed shut.\n");
		} else if (o.frame == 1) {
			o.frame = 0;
			searchHere(item);
		} else {
			o.frame = 1;
		}
		break;
	}
	case 28: { // sub_5D8CA: an unlit lamp, candle or torch by itself: lit with a tinder box (0x6C) or else a match (0x6B) of the member
		int lighter = findInInventory(0x6C);
		if (lighter < 0)
			lighter = findInInventory(0x6B);
		if (lighter < 0) {
			message("\nNothing to light the " + Describe::object(_world, o) + " with.\n");
			break;
		}
		mdLight(lighter, item);
		break;
	}
	case 29: // sub_5D62E: a source of fire on a lamp, candle or torch
		if (first >= 0)
			mdLight(item, first);
		break;
	case 17:
	case 22: { // sub_59E49: a tool on a crate or chest (first): a nailed one (frame 2) is pried open (frame 1); a shut one (frame 1) is nailed shut again by a 0x111; else no effect
		if (first < 0)
			break;
		World::Obj &c = _world.objects[first];
		if (c.frame == 2) {
			c.frame = 1;
			message("You pried the nails out of the crate.\n");
		} else if (c.frame == 1 && o.type == 0x111) {
			c.frame = 2;
			message("You nail the crate shut.\n");
		} else {
			message("It has no effect.\n");
		}
		break;
	}
	case 65: { // sub_59FD7: a heart stone in a metal woman (first), once; the stone is used up
		if (first < 0)
			break;
		World::Obj &m = _world.objects[first];
		if (m.quality & 1) {
			message("The robot already has a heartstone.\n");
		} else {
			m.quality = 1;
			_world.deleteObject(item);
			message("The heartstone is installed.\n");
		}
		break;
	}
	case 70: { // sub_5EE03: a sliding gate: locked (quality bit 0x80) it will not move; the frames 0 and 1 go to 3 (1 a square west), 2 and 3 to 1 (a square east), 4 and 5 to 7, 6 and 7 to 5.
		       // APPROX(76): sub_2CFE2 is taken to be a plain move
		if (o.quality & 0x80) {
			message("It is apparently locked.\n");
			break;
		}
		int mask = z == 0 ? 0x3FF : 0xFF;
		switch (o.frame) {
		case 0:
			o.frame = 3;
			break;
		case 1:
			o.frame = 3;
			_world.moveObject(item, (o.x - 1) & mask, o.y, o.z);
			break;
		case 2:
		case 3:
			o.frame = 1;
			_world.moveObject(item, (o.x + 1) & mask, o.y, o.z);
			break;
		case 4:
		case 5:
			o.frame = 7;
			break;
		default:
			o.frame = 5;
			break;
		}
		break;
	}
	case 33: { // sub_5C8D9: the sextant, on the surface: degrees of longitude (x - 512) * 360 / 1024 (W, 0 and 180 blank, E past it) and of latitude (y - 512) * 240 / 1024 (S, blank at 0, N)
		if (z != 0) {
			message("Not while underground.\n");
			break;
		}
		int k = _world.actorObject(actingActor());
		int px = _world.objects[k].x, py = _world.objects[k].y;
		int lon = (px - 512) * 360 / 1024, lat = (py - 512) * 240 / 1024;
		char ns = lat > 0 ? 'S' : lat == 0 ? ' ' : 'N', ew = 'W';
		if (lon == 180 || lon == -180 || lon == 0)
			ew = ' ';
		else if (lon < 0)
			ew = 'E';
		lon = 180 - std::abs(lon);
		lat = std::abs(lat);
		message("You are somewhere near " + std::string(1, 10) + "Lat:" + std::to_string(lat) + " " + std::string(1, ns) + std::string(1, 10) + "Long:" + std::to_string(lon) + " " + std::string(1, ew) + std::string(1, 10));
		mdSfx(4);
		break;
	}
	case 66: // sub_5CE18: the spittoon, by what the member can still spit (the status flag 0x40 of the person)
		message((_world.actors.status[actingActor()] & 0x40) ? "Your mouth is too dry.\n" : "You spit into the spittoon.\n");
		break;
	default:
		break; // APPROX(76)
	}
}

} // namespace Ultima6
} // namespace Ultima6
