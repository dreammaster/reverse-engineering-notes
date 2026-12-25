// Martian Dreams' Use (the recipes of seg059 / seg060): an object without a recipe "can't be used", a door of recipe 44 opens and shuts, a locked one says so (skipped without data).

#include "ultima6/equipment.h"
#include "ultima6/session.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static std::string logText(const Game &g) {
	std::string s;
	for (const std::string &l : g.log)
		s += l;
	return s;
}

static int put(World &w, int type, int frame, int x, int y, int z) {
	World::Obj o;
	o.status = 0;
	o.x = (uint16_t)x;
	o.y = (uint16_t)y;
	o.z = (uint8_t)z;
	o.type = (uint16_t)type;
	o.frame = (uint8_t)frame;
	o.quantity = 1;
	o.quality = 0;
	o.actor = -1;
	o.parent = -1;
	w.objects.push_back(o);
	w.addToMap((int)w.objects.size() - 1);
	return (int)w.objects.size() - 1;
}

static void useEast(World &w, Game &g, int px, int py) {
	w.moveObject(w.actorObject(1), px, py, 0);
	g.x = px;
	g.y = py;
	g.z = 0;
	g.handleKey('u');
	g.handleKey(KEY_RIGHT);
}

int main() {
	static World w;
	w.game = GameId::MartianDreams;
	if (!w.load("md/game/MARTIAN")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	w.objects.reserve(w.objects.size() + 32);
	Game g(w);
	int px = g.x, py = g.y;

	for (int i = 0; i < w.actors.partySize; ++i)
		w.moveObject(w.actorObject(w.actors.partyRoster[i]), px, py, 0);
	std::vector<int> there;
	w.objectsAt(px + 1, py, 0, there);
	for (int i : there)
		if (w.objects[i].actor < 0)
			w.deleteObject(i);
	// a door (type 0xDE takes recipe 44): frame bit 2 turns over
	int door = put(w, 0xDE, 0, px + 1, py, 0);
	useEast(w, g, px, py);
	CHECK(w.objects[door].frame == 2);
	useEast(w, g, px, py);
	CHECK(w.objects[door].frame == 0);
	// locked: quality bit 0x80
	w.objects[door].quality = 0x80;
	g.log.clear();
	useEast(w, g, px, py);
	CHECK(w.objects[door].frame == 0);
	CHECK(logText(g).find("locked") != std::string::npos);
	w.deleteObject(door);

	// an unlit oil lamp (0x73) with a match: no fuel; with a can of lamp oil (0x7C) it takes fuel and lights (type 0x74), the match is used up
	{
		w.deleteObject(door);
		std::vector<int> here;
		w.objectsAt(px + 1, py, 0, here);
		for (int i : here)
			if (w.objects[i].actor < 0)
				w.deleteObject(i);
		int lamp = put(w, 0x73, 0, px + 1, py, 0);
		w.addToInventory(w.actors.partyRoster[0], 0x6B, 0, 1);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("There is no fuel") != std::string::npos);
		CHECK(w.objects[lamp].type == 0x73);
		w.addToInventory(w.actors.partyRoster[0], 0x7C, 0, 1);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.objects[lamp].type == 0x74 && w.objects[lamp].quality == 0xFF);
		w.deleteObject(lamp);
	}

	// a sliding gate (0xB5, recipe 70): frame 0 goes to 3; locked it will not
	{
		std::vector<int> here;
		w.objectsAt(px + 1, py, 0, here);
		for (int i : here)
			if (w.objects[i].actor < 0)
				w.deleteObject(i);
		int gate = put(w, 0xB5, 0, px + 1, py, 0);
		useEast(w, g, px, py);
		CHECK(w.objects[gate].frame == 3);
		w.objects[gate].frame = 0;
		w.objects[gate].quality = 0x80;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.objects[gate].frame == 0 && logText(g).find("locked") != std::string::npos);
		w.deleteObject(gate);
	}

	// an instrument (0x11B, recipe 57) is played ("Wheeeeze"); a thing that has only a message (0x143, recipe 64) says it
	{
		for (int type : {0x11B, 0x143}) {
			std::vector<int> here;
			w.objectsAt(px + 1, py, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
			int thing = put(w, type, 0, px + 1, py, 0);
			g.log.clear();
			useEast(w, g, px, py);
			if (type == 0x11B)
				CHECK(logText(g).find("Wheeeeze") != std::string::npos);
			else
				CHECK(logText(g).find("You don't know how it works") != std::string::npos);
			w.deleteObject(thing);
		}
	}

	// digging (recipe 11): a shovel (0x42) used on a square of soil (the terrain classes of sub_3231F) makes a hole (0x101) there and a dirt pile (0x102) on a free square round the member; a square of the ground that
	// is not soil has no effect. Found by looking over the surface round the start for a place with soil to the south and room round it.
	{
		auto digClass = [&](int tile) { return ((tile >= 0x20 && tile <= 0x24) || tile == 0x0C || tile == 0x0D || (tile >= 0x28 && tile <= 0x3F)) ? 0x102 : (tile == 0x7C || tile == 0x7D || tile == 0x7F) ? 0x100 : 0; };
		auto clear = [&](int x, int y) {
			std::vector<int> here;
			w.objectsAt(x, y, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0 && !w.objects[i].deleted)
					return false;
			return true;
		};
		int fx = -1, fy = -1;
		for (int dy = -30; dy <= 30 && fx < 0; ++dy)
			for (int dx = -30; dx <= 30 && fx < 0; ++dx) {
				int cx = px + dx, cy = py + dy;
				int below = w.map.tile(0, cx, cy + 1);
				if (digClass(below) != 0x102 || !clear(cx, cy + 1) || !clear(cx + 1, cy) || !clear(cx, cy - 1) || !clear(cx - 1, cy))
					continue;
				if (w.flags.flags1[w.map.tile(0, cx, cy - 1)] & 2)
					continue;
				fx = cx;
				fy = cy;
			}
		if (fx < 0) {
			std::printf("no soil found to dig in (skipped)\n");
		} else {
			int shovel = put(w, 0x42, 0, fx + 1, fy, 0);
			w.moveObject(w.actorObject(1), fx, fy, 0);
			for (int i = 1; i < w.actors.partySize; ++i)
				w.moveObject(w.actorObject(w.actors.partyRoster[i]), fx, fy, 0);
			g.x = fx;
			g.y = fy;
			g.z = 0;
			size_t before = w.objects.size();
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_DOWN);
			g.handleKey(KEY_ENTER);
			bool hole = false, pile = false;
			for (size_t i = before; i < w.objects.size(); ++i) {
				hole |= w.objects[i].type == 0x101 && w.objects[i].x == fx && w.objects[i].y == fy + 1;
				pile |= w.objects[i].type == 0x102;
			}
			CHECK(hole && pile);
			w.deleteObject(shovel);
			for (size_t i = before; i < w.objects.size(); ++i)
				if (w.objects[i].type == 0x101 || w.objects[i].type == 0x102)
					w.deleteObject((int)i);
			for (int i = 0; i < w.actors.partySize; ++i)
				w.moveObject(w.actorObject(w.actors.partyRoster[i]), px, py, 0);
			g.x = px;
			g.y = py;
		}
	}

	// a shovel (0x42): a pile of rocks (0x1BA) to the south goes into the wheelbarrow (0x10C) to the north (recipe 13), then a second one is refused: "There is no more room."
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1), std::make_pair(px, py - 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int shovel = put(w, 0x42, 0, px + 1, py, 0);
		int rocks = put(w, 0x1BA, 0, px, py + 1, 0);
		int barrow = put(w, 0x10C, 0, px, py - 1, 0);
		w.objects[barrow].quantity = 0; // (empty)
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_UP);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("You put the") != std::string::npos && logText(g).find("into the wheelbarrow") != std::string::npos);
		CHECK(w.objects[rocks].deleted && w.objects[barrow].quantity == 1 && w.objects[barrow].quality == 2);
		int rocks2 = put(w, 0x1BA, 0, px, py + 1, 0);
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_UP);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("There is no more room") != std::string::npos && !w.objects[rocks2].deleted);
		w.deleteObject(rocks2);
		w.deleteObject(barrow);
		w.deleteObject(shovel);
	}

	// a book (0x94, recipe 1): its quality names the item of MDTEXT.LZC (quality 2: the power generation system); a quality that has no text can't be read
	{
		std::vector<int> here;
		w.objectsAt(px + 1, py, 0, here);
		for (int i : here)
			if (w.objects[i].actor < 0)
				w.deleteObject(i);
		int book = put(w, 0x94, 0, px + 1, py, 0);
		w.objects[book].quality = 2;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Operation of the Power Generation System") != std::string::npos);
		w.objects[book].quality = 120;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You can't read it") != std::string::npos);
		w.deleteObject(book);
	}

	// a shovel on a loaded wheelbarrow (rocks) to the north and then the ground to the south unloads it: a pile of rocks lands on the ground square and the barrow is empty
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1), std::make_pair(px, py - 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int shovel = put(w, 0x42, 0, px + 1, py, 0);
		int barrow = put(w, 0x10C, 0, px, py - 1, 0);
		w.objects[barrow].quantity = 1;
		w.objects[barrow].quality = 2;
		size_t before = w.objects.size();
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_UP);
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		bool pile = false;
		for (size_t i = before; i < w.objects.size(); ++i)
			pile |= w.objects[i].type == 0x1BA && !w.objects[i].deleted && w.objects[i].x == px && w.objects[i].y == py + 1;
		CHECK(pile && w.objects[barrow].quantity == 0);
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_UP);
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("There is nothing to unload") != std::string::npos);
		for (size_t i = before; i < w.objects.size(); ++i)
			if (w.objects[i].type == 0x1BA)
				w.deleteObject((int)i);
		w.deleteObject(barrow);
		w.deleteObject(shovel);
	}

	// a switch bar (0x19B, recipe 31) with its base (0x19D) up and to the left and a rail car (0x19A) on the base's square turns over together; a loose one (quality 1) only turns loosely; without a base it has no effect
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py - 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int bar = put(w, 0x19B, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("It has no effect") != std::string::npos && w.objects[bar].frame == 0);
		int base = put(w, 0x19D, 0, px, py - 1, 0);
		int car = put(w, 0x19A, 0, px, py - 1, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.objects[bar].frame == 1 && w.objects[base].frame == 1 && w.objects[car].frame == 1);
		w.objects[bar].quality = 1;
		useEast(w, g, px, py);
		CHECK(w.objects[bar].frame == 0 && w.objects[base].frame == 1 && logText(g).find("It turns loosely") != std::string::npos);
		w.deleteObject(bar);
		w.deleteObject(base);
		w.deleteObject(car);
	}

	// a lens (0xCE, recipe 38) is put into its socket (0xCA, frame 0) to the south: it lands on the socket's square and the flag of that lens is set; a second one "has no effect"; a broken one says so
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		w.actors.talkFlags[0x2E] &= 0x7F;
		w.actors.talkFlags[0x76] = 0;
		int lens = put(w, 0xCE, 0, px + 1, py, 0);
		int socket = put(w, 0xCA, 0, px, py + 1, 0);
		w.objects[lens].quality = 2;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("is broken") != std::string::npos);
		w.objects[lens].quality = 0;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(w.objects[lens].x == px && w.objects[lens].y == py + 1 && (w.actors.talkFlags[0x2E] & 0x80));
		w.moveObject(lens, px + 1, py, 0);
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("It has no effect") != std::string::npos);
		w.actors.talkFlags[0x2E] &= 0x7F;
		w.actors.talkFlags[0x76] = 0;
		w.deleteObject(lens);
		w.deleteObject(socket);
	}

	// paint (0x77) into an empty spray gun (0x81) gives 20 charges of green paint; the oxium bin (0xD4, recipe 50) puts oxium in the pack
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int paint = put(w, 0x77, 0, px + 1, py, 0);
		int gun = put(w, 0x81, 0, px, py + 1, 0);
		w.objects[gun].quantity = 0;
		w.objects[gun].quality = 0;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("20 charges of green paint") != std::string::npos && w.objects[gun].quantity == 20 && w.objects[gun].quality == 1 && w.objects[paint].deleted);
		w.deleteObject(gun);
		int bin = put(w, 0xD4, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You get two handfuls of oxium") != std::string::npos || logText(g).find("carrying too much") != std::string::npos);
		w.deleteObject(bin);
	}

	// a seed plant (0x9D, recipe 58): "No seed to harvest yet." at frame 0, from frame 1 one seed (0x9E) goes into the pack and the plant starts over; a spray gun (0x105, recipe 49) with paint makes something invisible visible, with weed killer kills a plant (0xA8)
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int plant = put(w, 0x9D, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("No seed to harvest yet") != std::string::npos);
		w.objects[plant].frame = 1;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.objects[plant].frame == 0 && w.objects[plant].quality >= 10 && w.objects[plant].quality <= 15);
		w.deleteObject(plant);
		int gun = put(w, 0x105, 0, px + 1, py, 0);
		w.objects[gun].quantity = 5;
		w.objects[gun].quality = 1;
		int ghost = put(w, 0x30, 0, px, py + 1, 0);
		w.objects[ghost].status |= 2;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		w.deleteObject(ghost);
		w.deleteObject(gun);
	}

	// recipes that wait for keys: a ray gun (0x2D, recipe 40) says its setting and takes R (rifle) / S / C; a seed (0x9E, recipe 59) asks for a location (a bare spot of rock: "Won't grow there!" or planted); the pipe organ (0xA5, recipe 36) plays the keys 1-0 until another key
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int gun = put(w, 0x2D, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("It is set to \"Combination\"") != std::string::npos && logText(g).find("New setting") != std::string::npos);
		g.handleKey('x'); // (not a setting: still waiting)
		g.handleKey('r');
		CHECK(w.objects[gun].quality == 1 && logText(g).find("Rifle") != std::string::npos);
		w.deleteObject(gun);
		int seed = put(w, 0x9E, 0, px + 1, py, 0);
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		CHECK(logText(g).find("Location:") != std::string::npos);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("Won't grow there") != std::string::npos || logText(g).find("Now it just needs watering") != std::string::npos);
		w.deleteObject(seed);
		int organ = put(w, 0xA5, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Press keys 1-0 to play") != std::string::npos);
		g.handleKey('5');
		g.handleKey('7');
		g.handleKey(KEY_ENTER); // (any other key ends it)
		w.deleteObject(organ);
	}

	// the cannon (0x14D, recipe 25) facing east shoots six squares: a door (0xAD) there is shaken by steel balls (frame 0 -> 2, then "Kaboom!"), "Splat!" without them; a cannon facing west hits the party's own square
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px + 8, py)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int cannon = put(w, 0x14D, 1, px + 1, py, 0);
		int door = put(w, 0xAD, 0, px + 8, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Fire!") != std::string::npos && logText(g).find("Splat!") != std::string::npos && w.objects[door].frame == 0);
		w.objects[cannon].quality = 1;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.objects[door].frame == 2 && logText(g).find("Kaboom") == std::string::npos);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.objects[door].frame == 4 && logText(g).find("You blew the door down") != std::string::npos);
		w.deleteObject(door);
		w.objects[cannon].frame = 3;
		int victim = w.actors.partyRoster[1];
		w.moveObject(w.actorObject(victim), px, py, 0);
		for (int i = 0; i < w.actors.partySize; ++i) // (the shot hits every member on the square: none may fall, or the party wakes at the capsule)
			w.actors.hp[w.actors.partyRoster[i]] = 250;
		w.actors.hp[victim] = 200;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(w.actors.hp[victim] < 200);
		w.deleteObject(cannon);
	}

	// lamp oil (0x7C, recipe 60) on a door (0xDE): one that is rusted shut (quality 0xC0) is unstuck (0x40), another is "not rusted"
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int oil = put(w, 0x7C, 0, px + 1, py, 0);
		int door = put(w, 0xDE, 0, px, py + 1, 0);
		w.objects[door].quality = 0x40;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("This door is not rusted") != std::string::npos && !w.objects[oil].deleted);
		w.objects[door].quality = 0xC0;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("The door is unstuck") != std::string::npos && w.objects[door].quality == 0x40 && w.objects[oil].deleted);
		w.deleteObject(door);
	}

	// Martian berries (recipe 26): 0x49, 0x4A and 0x4B raise the psychic numbers 0, 1 and 2 of the acting member (the first "a strange", later "an increase in the strange"), the berry is used up; the
	// fourth kind (0x4C) hurts and makes the member dizzy; the dreamstuff hoard (0x1C7, recipe 54) needs power 1
	{
		std::vector<int> here;
		w.objectsAt(px + 1, py, 0, here);
		for (int i : here)
			if (w.objects[i].actor < 0)
				w.deleteObject(i);
		int me = g.actingActor();
		w.actors.level[me] = 3;
		for (int kind = 0; kind < 3; ++kind) {
			int berry = put(w, 0x49 + kind, 0, px + 1, py, 0);
			CHECK(g.mdPsychic(me, kind) == 0);
			g.log.clear();
			useEast(w, g, px, py);
			CHECK(logText(g).find("You eat a Martian berry. You feel a strange ") != std::string::npos);
			CHECK(g.mdPsychic(me, kind) == 1 && w.objects[berry].deleted);
			for (int other = 0; other < 3; ++other)
				CHECK(other == kind || g.mdPsychic(me, other) == (other < kind ? 1 : 0));
		}
		int berry = put(w, 0x4A, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("an increase in the strange sensitivity") != std::string::npos && g.mdPsychic(me, 1) == 2 && w.objects[berry].deleted);
		// the hoard
		int hoard = put(w, 0x1C7, 0, px + 1, py, 0);
		w.objects[hoard].quality = 1;
		g.mdSetPsychic(me, 1, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You lack the mental power") != std::string::npos && w.objects[hoard].quality == 1);
		g.mdSetPsychic(me, 1, 1);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You pull some of the dreamstuff from the hoard") != std::string::npos && w.objects[hoard].quality == 0);
		int vial = -1, special = 0;
		std::vector<int> inv;
		w.inventory(me, inv, true);
		for (int i : inv)
			if (w.objects[i].type == 0x14B)
				vial = i;
		CHECK(vial >= 0);
		for (size_t i = 0; i < w.objects.size(); ++i)
			if (!w.objects[i].deleted && w.objects[i].parent == vial && w.objects[i].type == 0x139)
				special = 1;
		CHECK(special);
		w.deleteObject(hoard);
		// the sick berry
		int bad = put(w, 0x4C, 0, px + 1, py, 0);
		int hp = w.actors.hp[me];
		w.actors.hp[me] = 255;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("sudden flush, dizziness, and nausea") != std::string::npos && w.actors.hp[me] < 255 && w.actors.hp[me] >= 255 - 40 && w.objects[bad].deleted);
		CHECK(w.actors.globals[0x14] >= 1 && w.actors.globals[0x14] <= 2);
		w.actors.hp[me] = (uint8_t)hp;
		w.actors.globals[0x14] = 0;
		w.actors.globals[0x3E + 2 * me] = 0;
		w.actors.globals[0x3F + 2 * me] = 0;
	}

	// the reach of Use (sub_35972): one square, three more with the first psychic power and level 3; the elixir (0x79, recipe 55) on a barrel is no use but says so
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px + 3, py)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int me = g.actingActor();
		CHECK(g.mdDistance(10, 10, 13, 10) == 3 && g.mdDistance(10, 10, 12, 12) == 2 && g.mdDistance(0, 0, 8, 0) == 9 && g.mdDistance(1020, 5, 2, 5) == 6);
		int elixir = put(w, 0x79, 0, px + 1, py, 0);
		int barrel = put(w, 0x68, 0, px + 3, py, 0);
		w.actors.level[me] = 3;
		g.mdSetPsychic(me, 0, 0);
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		for (int i = 0; i < 3; ++i)
			g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("Out of range!") != std::string::npos && logText(g).find("It has no effect") == std::string::npos);
		g.mdSetPsychic(me, 0, 1);
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		for (int i = 0; i < 3; ++i)
			g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("Out of range!") == std::string::npos && logText(g).find("It has no effect") != std::string::npos && !w.objects[elixir].deleted);
		g.mdSetPsychic(me, 0, 0);
		w.deleteObject(barrel);
		w.deleteObject(elixir);
	}

	// a ritual pod knife (0xF2, recipe 20) on a covered seed (0xFB): not yet ripe, ripe (frame 3: an unconscious Martian lies by it, flag 8 of actor 0x61), then open
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int knife = put(w, 0xF2, 0, px + 1, py, 0);
		int pod = put(w, 0xFB, 1, px, py + 1, 0);
		auto cut = [&]() {
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_DOWN);
			g.handleKey(KEY_ENTER);
		};
		cut();
		CHECK(logText(g).find("It is not fully grown") != std::string::npos);
		w.objects[pod].frame = 3;
		size_t before = w.objects.size();
		cut();
		CHECK(logText(g).find("An unconscious Martian falls out of the pod") != std::string::npos && w.objects[pod].frame == 4 && (w.objects[pod].status & 0x20));
		CHECK(w.objects.size() == before + 1 && w.objects.back().type == 0x123 && w.objects.back().x == px && w.objects.back().y == py + 1);
		CHECK(w.actors.talkFlags[0x61] & 8);
		w.deleteObject(w.objects.size() - 1);
		cut();
		CHECK(logText(g).find("The pod is already open") != std::string::npos);
		w.deleteObject(pod);
		w.deleteObject(knife);
	}

	// pliers (0x35, recipe 8) on a cable spool (0xC7) to a power cable (0xD7): the story must be at the point (flags 0x73 bit 4), the Avatar needs rubber gloves (0x26) worn or is shocked
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1), std::make_pair(px - 1, py)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int pliers = put(w, 0x35, 0, px + 1, py, 0);
		int spool = put(w, 0xC7, 0, px, py + 1, 0);
		int cable = put(w, 0xD7, 0, px - 1, py, 0);
		auto fix = [&]() {
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_DOWN);
			g.handleKey(KEY_ENTER);
			g.handleKey(KEY_LEFT);
			g.handleKey(KEY_ENTER);
		};
		w.actors.talkFlags[0x73] = 0;
		fix();
		CHECK(logText(g).find("The cable does not need replacement") != std::string::npos && !w.objects[spool].deleted);
		w.actors.talkFlags[0x73] = 4;
		w.actors.talkFlags[0x71] = 0;
		int hp = w.actors.hp[1];
		w.actors.hp[1] = 200;
		fix(); // no gloves: a shock
		for (int n = 0; g.talking() && n < 40; ++n) { // (somebody who saw it talks)
			for (char c : std::string("bye"))
				g.handleKey(c);
			g.handleKey(KEY_ENTER);
		}
		CHECK(!g.talking());
		CHECK(w.actors.hp[1] < 200 && !w.objects[spool].deleted && !(w.actors.talkFlags[0x73] & 0x10));
		int gloves = w.addToInventory(1, 0x26, 0, 1);
		w.objects[gloves].status |= 0x18;
		w.actors.hp[1] = 200;
		fix();
		CHECK(w.actors.hp[1] == 200 && w.objects[spool].deleted && (w.actors.talkFlags[0x73] & 0x10));
		for (int i = 0; i < 12; ++i)
			g.handleKey(KEY_ENTER); // the intermission of MIDGAME4.LZC (the reset of the scene) waits for keys
		w.actors.hp[1] = (uint8_t)hp;
		w.actors.talkFlags[0x73] = 0;
		w.deleteObject(gloves);
		w.deleteObject(cable);
		w.deleteObject(pliers);
	}

	// a tool (0x66, recipe 18) on the hatch (0x1AB): the first time the people talk (flag 4 of actor 0x10), once flag 0x10 is set the hatch breaks (0x1AC), moves one square down and right, and a minute passes
	{
		std::vector<int> here;
		for (auto sq : {std::make_pair(px + 1, py), std::make_pair(px, py + 1), std::make_pair(px + 1, py + 1)}) {
			here.clear();
			w.objectsAt(sq.first, sq.second, 0, here);
			for (int i : here)
				if (w.objects[i].actor < 0)
					w.deleteObject(i);
		}
		int tool = put(w, 0x66, 0, px + 1, py, 0);
		int hatch = put(w, 0x1AB, 0, px, py + 1, 0);
		auto pry = [&]() {
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_DOWN);
			g.handleKey(KEY_ENTER);
			for (int n = 0; g.talking() && n < 40; ++n) {
				for (char c : std::string("bye"))
					g.handleKey(c);
				g.handleKey(KEY_ENTER);
			}
		};
		w.actors.talkFlags[0x10] = 0;
		pry();
		CHECK(w.objects[hatch].type == 0x1AB);
		w.actors.talkFlags[0x10] |= 0x10;
		pry();
		CHECK(w.objects[hatch].type == 0x1AC && w.objects[hatch].x == px + 1 && w.objects[hatch].y == py + 2 && (w.actors.talkFlags[0x10] & 0x20));
		w.actors.talkFlags[0x10] = 0;
		w.actors.talkFlags[0x12] = 0;
		w.deleteObject(hatch);
		w.deleteObject(tool);
	}

	// the tent (0x6A, recipe 0): the camp comes up, "Rest until sunrise?" and any key but N sleeps until then; a member whose experience has come to the number of the level dreams and picks what grows
	{
		std::vector<int> here;
		for (int sx = px - 1; sx <= px + 3; ++sx)
			for (int sy = py - 3; sy <= py + 1; ++sy) {
				here.clear();
				w.objectsAt(sx, sy, 0, here);
				for (int i : here)
					if (w.objects[i].actor < 0)
						w.deleteObject(i);
			}
		std::vector<std::pair<int, std::pair<int, int>>> moved; // (people who stand near would be in the way: the test sends them away, and again after the sleep, when they have walked back)
		auto sendAway = [&]() {
			for (int a = 4; a < 0x100; ++a) {
				int k = w.actorObject(a);
				if (k >= 0 && !w.objects[k].deleted && std::abs((int)w.objects[k].x - px) <= 45 && std::abs((int)w.objects[k].y - py) <= 45) {
					moved.push_back({k, {w.objects[k].x, w.objects[k].y}});
					w.moveObject(k, px + 60, py + 60, 0);
				}
			}
		};
		sendAway();
		int tent = put(w, 0x6A, 0, px + 1, py, 0);
		std::vector<std::pair<int, std::pair<int, int>>> party; // (where the party stood: the camp leaves it at the tent)
		for (int m = 0; m < w.actors.partySize; ++m) {
			int k = w.actorObject(w.actors.partyRoster[m]);
			party.push_back({k, {w.objects[k].x, w.objects[k].y}});
		}
		int me = g.actingActor();
		w.actors.level[me] = 1;
		w.actors.exp[me] = 150;
		int str = w.actors.strength[me], dex = w.actors.dexterity[me];
		g.gameClock.hour = 22;
		g.log.clear();
		int frames = 0;
		g.animationFrame = [&]() { ++frames; };
		useEast(w, g, px, py);
		CHECK(frames >= 32); // (they walk into the tent and dissolve away)
		std::string text = logText(g);
		if (text.find("Rest until sunrise?") == std::string::npos)
			std::printf("tent log: [%s]\n", text.c_str());
		CHECK(text.find("Rest until sunrise?") != std::string::npos);
		int pieces = 0;
		for (size_t i = 0; i < w.objects.size(); ++i)
			if (!w.objects[i].deleted && w.objects[i].type == 0x86)
				++pieces;
		CHECK(pieces == 5);
		g.log.clear();
		g.handleKey('y'); // the sleep: the Avatar has a dream
		text = logText(g);
		CHECK(text.find("has a dream") != std::string::npos && text.find("Which (B H S)") != std::string::npos);
		CHECK(w.actors.level[me] == 2);
		g.handleKey('x'); // (not a choice)
		CHECK(w.actors.strength[me] == str);
		g.handleKey('S');
		CHECK(w.actors.strength[me] == str + 1 && w.actors.dexterity[me] == dex);
		g.animationFrame = nullptr;
		CHECK(g.x == px + 1 && g.y == py && w.objects[w.actorObject(w.actors.partyRoster[0])].x == px + 1); // (they come out at the tent)
		pieces = 0;
		for (size_t i = 0; i < w.objects.size(); ++i)
			if (!w.objects[i].deleted && w.objects[i].type == 0x86)
				++pieces;
		CHECK(pieces == 0 && !w.objects[tent].deleted);
		CHECK(g.gameClock.hour == 7 || g.gameClock.hour == 8);
		// poisoned: asks; "n" ends without a camp. With the third psychic power nobody can sleep.
		sendAway();
		w.actors.status[me] |= 8;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("is poisoned!") != std::string::npos && logText(g).find("Do you really want to sleep anyway?") != std::string::npos);
		g.handleKey('n');
		pieces = 0;
		for (size_t i = 0; i < w.objects.size(); ++i)
			if (!w.objects[i].deleted && w.objects[i].type == 0x86)
				++pieces;
		CHECK(pieces == 0);
		w.actors.status[me] &= 0xF7;
		g.mdSetPsychic(me, 2, 3);
		sendAway();
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("complains of too much light.") != std::string::npos && logText(g).find("Nobody can sleep.") != std::string::npos);
		g.mdSetPsychic(me, 2, 0);
		w.deleteObject(tent);
		w.actors.strength[me] = (uint8_t)str;
		for (const auto &p : party)
			w.moveObject(p.first, p.second.first, p.second.second, 0);
		for (size_t i = moved.size(); i-- > 0;)
			w.moveObject(moved[i].first, moved[i].second.first, moved[i].second.second, 0);
	}

	// more recipes: air (74), headgear (52), belt rollers (46), fire (19), the mirror (69)
	{
		auto clearArea = [&]() {
			std::vector<int> here;
			for (int sx = px - 2; sx <= px + 5; ++sx)
				for (int sy = py - 1; sy <= py + 2; ++sy) {
					here.clear();
					w.objectsAt(sx, sy, 0, here);
					for (int i : here)
						if (w.objects[i].actor < 0)
							w.deleteObject(i);
				}
		};
		auto useOnSouth = [&]() { // the item east of the party, the partner south of it
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_DOWN);
			g.handleKey(KEY_ENTER);
		};
		clearArea();
		int me = g.actingActor();
		// air on a thing that does not breathe, on the body of nobody who can be saved, on the body of a member
		int air = put(w, 0x144, 0, px + 1, py, 0);
		w.objects[air].quantity = 3;
		int barrel = put(w, 0x68, 0, px, py + 1, 0);
		useOnSouth();
		CHECK(logText(g).find("doesn't need oxygenated air") != std::string::npos && w.objects[air].quantity == 3);
		w.deleteObject(barrel);
		int body = put(w, 0x155, 0, px, py + 1, 0);
		w.objects[body].quality = 0x30;
		useOnSouth();
		CHECK(logText(g).find("is beyond help") != std::string::npos && w.objects[body].deleted && w.objects[air].quantity == 2);
		body = put(w, 0x155, 0, px, py + 1, 0);
		w.objects[body].quality = 3;
		int mate = w.actors.partyRoster[2];
		CHECK(mate == 3);
		w.actors.status[mate] |= 0x10;
		w.actors.hp[mate] = 0;
		useOnSouth();
		CHECK(logText(g).find("is revived!") != std::string::npos && !(w.actors.status[mate] & 0x10) && w.actors.hp[mate] > 0 && w.objects[body].deleted && w.objects[air].quantity == 1);
		w.deleteObject(air);
		clearArea();
		// headgear on a chair
		int head = put(w, 0x128, 0, px + 1, py, 0);
		int chair = put(w, 0x120, 0, px, py + 1, 0);
		w.actors.talkFlags[0x74] = 1;
		w.actors.talkFlags[0x60] = 0;
		size_t before = w.objects.size();
		useOnSouth();
		CHECK(logText(g).find("The headgear is installed") != std::string::npos && w.objects[head].deleted && w.objects.size() == before + 1 && w.objects.back().type == 0x64 && w.objects.back().frame == 1);
		CHECK((w.actors.talkFlags[0x74] & 0x10) && (w.actors.talkFlags[0x60] & 4));
		w.deleteObject(w.objects.size() - 1);
		w.deleteObject(chair);
		clearArea();
		// rollers: a row of six on the south row, the first with frame 0: all turn into 0xBC and the fifth one gets a 0xBD
		int part = put(w, 0x90, 0, px + 1, py, 0);
		int rollers[6];
		for (int i = 0; i < 6; ++i)
			rollers[i] = put(w, 0xC0, i == 0 ? 0 : 1, px - 1 + i, py + 1, 0);
		before = w.objects.size();
		useOnSouth();
		bool all = true;
		for (int i = 0; i < 6; ++i)
			all &= w.objects[rollers[i]].type == 0xBC;
		CHECK(all && w.objects[part].deleted && w.objects.size() == before + 1 && w.objects.back().type == 0xBD && w.objects.back().x == px + 3 && (w.actors.talkFlags[0x72] & 4));
		for (int i = 0; i < 6; ++i)
			w.deleteObject(rollers[i]);
		w.deleteObject(w.objects.size() - 1);
		clearArea();
		// rollers that are all not whole
		part = put(w, 0x90, 0, px + 1, py, 0);
		int r1 = put(w, 0xC0, 1, px, py + 1, 0);
		useOnSouth();
		CHECK(logText(g).find("These rollers can never be fixed") != std::string::npos && w.objects[r1].type == 0xC0 && !w.objects[part].deleted);
		w.deleteObject(r1);
		w.deleteObject(part);
		clearArea();
		// fire on a book (0x94) and on a thing that does not burn
		int torch = put(w, 0x72, 0, px + 1, py, 0);
		int book = put(w, 0x94, 0, px, py + 1, 0);
		useOnSouth();
		CHECK(logText(g).find("You incinerated the") != std::string::npos && w.objects[book].deleted);
		int rock = put(w, 0x1BA, 0, px, py + 1, 0);
		useOnSouth();
		CHECK(logText(g).find("It has no effect") != std::string::npos && !w.objects[rock].deleted);
		w.deleteObject(rock);
		w.deleteObject(torch);
		// the potash puzzle: a bottle (0xEB, frame 0: potash) on a mound (0xFB) over a seed (0xFC); each compound once; acid destroys the seed
		int seed = put(w, 0xFC, 0, px, py + 1, 0);
		int mound = put(w, 0xFB, 0, px, py + 1, 0);
		auto pourBottle = [&](int frame) {
			int bottle = put(w, 0xEB, frame, px + 1, py, 0);
			useOnSouth();
			return bottle;
		};
		int bottle = pourBottle(0);
		CHECK(logText(g).find("You pour the potash mixture onto the mound") != std::string::npos && (w.objects[mound].quality & 4) && w.objects[bottle].deleted);
		bottle = pourBottle(0);
		CHECK(logText(g).find("It has no effect") != std::string::npos && w.objects[mound].quality == 4 && w.objects[bottle].deleted);
		bottle = pourBottle(1);
		bottle = pourBottle(3);
		CHECK(w.objects[mound].quality == 7 && !w.objects[seed].deleted);
		bottle = pourBottle(2);
		CHECK(logText(g).find("The seed is destroyed by acid") != std::string::npos && w.objects[seed].deleted && w.objects[mound].type == 0x102 && w.objects[mound].quality == 0);
		w.deleteObject(mound);
		clearArea();
		// a shovel (0x42, recipe 10) on a pod plant (0xFB): a pile goes beside the member; with a hole under the plant it is uprooted
		int shovel = put(w, 0x42, 0, px + 1, py, 0);
		int plant = put(w, 0xFB, 2, px, py + 1, 0);
		size_t objects = w.objects.size();
		useOnSouth();
		CHECK(logText(g).find("It has no effect") != std::string::npos && !w.objects[plant].deleted && w.objects.size() == objects + 1 && w.objects.back().type == 0x102);
		w.deleteObject(w.objects.size() - 1);
		int hole = put(w, 0x101, 0, px, py + 1, 0);
		plant = put(w, 0xFB, 2, px, py + 1, 0);
		useOnSouth();
		CHECK(logText(g).find("You uprooted the pod plant") != std::string::npos && w.objects[plant].deleted);
		w.deleteObject(hole);
		w.deleteObject(shovel);
		clearArea();
		// burying (recipe 15): a shovel with a dirt pile (0x102) on a barrel that stands over a hole (0x101): it goes into the hole and the pile covers it; a seed (0xFC) makes a seed mound
		auto bury = [&]() {
			g.log.clear();
			g.handleKey('u');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_DOWN);
			g.handleKey(KEY_ENTER);
			g.handleKey(KEY_LEFT);
			g.handleKey(KEY_ENTER);
		};
		int digger = put(w, 0x42, 0, px + 1, py, 0);
		int pile = put(w, 0x102, 0, px, py + 1, 0);
		int target = put(w, 0x68, 0, px - 1, py, 0);
		bury();
		CHECK(logText(g).find("You must bury the") != std::string::npos && w.objects[pile].y == py + 1);
		int hole2 = put(w, 0x101, 0, px - 1, py, 0);
		w.deleteObject(target);
		target = put(w, 0x68, 0, px - 1, py, 0);
		bury();
		bool inside = false;
		for (size_t i = 0; i < w.objects.size(); ++i)
			inside |= !w.objects[i].deleted && w.objects[i].type == 0x68 && w.objects[i].location() == ObjRecord::IN_CONTAINER && w.objects[i].parent == hole2;
		CHECK(logText(g).find("It is covered with dirt") != std::string::npos && inside && w.objects[target].deleted && w.objects[pile].x == px - 1 && w.objects[pile].y == py);
		// another pile there: no more
		int pile2 = put(w, 0x102, 0, px, py + 1, 0);
		bury();
		CHECK(logText(g).find("You can't pile any more dirt there") != std::string::npos);
		w.deleteObject(pile2);
		w.deleteObject(pile);
		w.deleteObject(hole2);
		w.deleteObject(digger);
		clearArea();
		// radium: without tongs or telekinesis it burns (poison); a chunk (0x1C0) into a machine (0x122); blocks (0x1C1) charge a battery (0xF0) 30 each up to 0xF0
		int chunk = put(w, 0x1C0, 0, px + 1, py, 0);
		int machine = put(w, 0x122, 0, px, py + 1, 0);
		w.actors.talkFlags[0x74] = 1;
		w.actors.talkFlags[0x60] = 0;
		w.actors.status[me] &= 0xF7;
		useOnSouth();
		CHECK(logText(g).find("OUCH. It is very hot") != std::string::npos && (w.actors.status[me] & 8));
		CHECK(logText(g).find("The radium has been installed") != std::string::npos && w.objects[chunk].deleted && w.objects[machine].frame == 1);
		CHECK((w.actors.talkFlags[0x74] & 4) && (w.actors.talkFlags[0x60] & 4));
		w.actors.status[me] &= 0xF7;
		w.deleteObject(machine);
		g.mdSetPsychic(me, 0, 1); // (telekinesis: no burn)
		int blocks = put(w, 0x1C1, 0, px + 1, py, 0);
		w.objects[blocks].quantity = 2;
		int battery = put(w, 0xF0, 0, px, py + 1, 0);
		w.objects[battery].quantity = 200;
		useOnSouth();
		CHECK(logText(g).find("OUCH") == std::string::npos && logText(g).find("only needed 1 radium blocks") != std::string::npos && w.objects[battery].quantity == 230 && w.objects[blocks].quantity == 1 && !w.objects[blocks].deleted);
		useOnSouth();
		CHECK(logText(g).find("is fully charged") != std::string::npos && w.objects[battery].quantity == 230);
		g.mdSetPsychic(me, 0, 0);
		w.deleteObject(battery);
		w.deleteObject(blocks);
		clearArea();
		// the pool table (0x18F): a cue stick is needed; then two balls and, with a dexterity above any roll, a good shot
		int table = put(w, 0x18F, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You need a cue stick in your hands") != std::string::npos);
		int cue = w.addToInventory(1, 0x191, 0, 1);
		w.objects[cue].status |= 0x18;
		int dexterity = w.actors.dexterity[1];
		w.actors.dexterity[1] = 100;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Good shot, old bean!") != std::string::npos);
		w.actors.dexterity[1] = (uint8_t)dexterity;
		w.deleteObject(cue);
		w.deleteObject(table);
		// rubber gloves (0x26) and tongs (0x88) on the ground (recipe 2) are taken and readied by their types; the gloves go to an arm, the tongs to a hand
		for (int type : {0x26, 0x88}) {
			int thing = put(w, type, 0, px + 1, py, 0);
			g.log.clear();
			useEast(w, g, px, py);
			std::vector<int> mine;
			w.inventory(1, mine, true);
			int found = -1;
			for (int i : mine)
				if (w.objects[i].type == type && found < 0)
					found = i; // (the newest is the first of the list)
			CHECK(w.objects[thing].deleted && found >= 0 && w.objects[found].location() == ObjRecord::READIED);
			if (type == 0x88)
				CHECK(logText(g).find("The tongs will now protect your hands") != std::string::npos);
			CHECK(::Ultima6::Ultima6::Equipment::slotClassOf(w, found) == (type == 0x26 ? 3 : 2));
			if (found >= 0)
				w.deleteObject(found);
		}
		// the spyglass (0x5E, recipe 32): not at night; by day it asks a direction
		int glass = put(w, 0x5E, 0, px + 1, py, 0);
		g.gameClock.hour = 22;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Not at night!") != std::string::npos);
		g.gameClock.hour = 12;
		g.log.clear();
		useEast(w, g, px, py);
		g.handleKey(KEY_RIGHT);
		CHECK(logText(g).find("Direction-") != std::string::npos && logText(g).find("East.") != std::string::npos);
		w.deleteObject(glass);
		// Martian Dreams' Get: the cursor chooses; an axe is taken; a panel (0x13A) with an even quality "won't budge", with an odd one it comes; a far thing is out of range, in reach of a telepath
		auto getAt = [&](int dx) {
			g.log.clear();
			g.handleKey('g');
			g.handleKey(g.mouseKey(16 * (5 + dx) + 8, 88, false)); // (a click on the square: the arrow keys of the running original choose the next square at once)
		};
		auto has = [&](int type) {
			std::vector<int> mine;
			w.inventory(1, mine, true);
			for (int i : mine)
				if (w.objects[i].type == type)
					return i;
			return -1;
		};
		int axe = put(w, 0x32, 0, px + 1, py, 0);
		getAt(1);
		CHECK(w.objects[axe].deleted && has(0x32) >= 0);
		w.deleteObject(has(0x32));
		int panelG = put(w, 0x13A, 0, px + 1, py, 0);
		w.objects[panelG].quality = 2;
		getAt(1);
		CHECK(logText(g).find("Won't budge") != std::string::npos && !w.objects[panelG].deleted);
		w.objects[panelG].quality = 3;
		getAt(1);
		CHECK(w.objects[panelG].deleted && has(0x13A) >= 0 && w.objects[has(0x13A)].quality == 3);
		w.deleteObject(has(0x13A));
		int far = put(w, 0x32, 0, px + 3, py, 0);
		g.mdSetPsychic(me, 0, 0);
		getAt(3);
		CHECK(logText(g).find("Out of range!") != std::string::npos && !w.objects[far].deleted);
		w.actors.level[me] = 3;
		g.mdSetPsychic(me, 0, 1);
		getAt(3);
		CHECK(w.objects[far].deleted && has(0x32) >= 0);
		w.deleteObject(has(0x32));
		g.mdSetPsychic(me, 0, 0);
		int corpse = put(w, 0x155, 0, px + 1, py, 0);
		World::Obj held;
		held.status = ObjRecord::IN_CONTAINER;
		held.parent = corpse;
		held.x = held.y = 0;
		held.z = 0;
		held.type = 0x31;
		held.frame = 0;
		held.quantity = 1;
		held.quality = 0;
		held.actor = -1;
		w.objects.push_back(held);
		int hatchetG = (int)w.objects.size() - 1;
		getAt(1);
		CHECK(logText(g).find("Searching the body, you find a hatchet.") != std::string::npos && !w.objects[hatchetG].deleted && w.objects[hatchetG].onMap() && has(0x155) >= 0);
		if (has(0x155) >= 0)
			w.deleteObject(has(0x155));
		w.deleteObject(hatchetG);
		clearArea();
		// Martian Dreams' Look: a ray gun says its setting and charges; a barrel (0x68) beside the party gives up what it holds
		auto lookEast = [&]() {
			g.log.clear();
			g.handleKey('l');
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_ENTER);
		};
		int gun = put(w, 0xF0, 0, px + 1, py, 0);
		w.objects[gun].quality = 2;
		w.objects[gun].quantity = 3;
		lookEast();
		CHECK(logText(g).find("It is set to 'Shotgun', and has 3 charges left.") != std::string::npos);
		w.objects[gun].quantity = 1;
		w.objects[gun].quality = 0;
		lookEast();
		CHECK(logText(g).find("It is set to 'Combination', and has 1 charge left.") != std::string::npos);
		w.deleteObject(gun);
		int barrelL = put(w, 0x68, 0, px + 1, py, 0);
		World::Obj stored;
		stored.status = ObjRecord::IN_CONTAINER;
		stored.parent = barrelL;
		stored.x = stored.y = 0;
		stored.z = 0;
		stored.type = 0x31;
		stored.frame = 0;
		stored.quantity = 1;
		stored.quality = 0;
		stored.actor = -1;
		w.objects.push_back(stored);
		int storedIdx = (int)w.objects.size() - 1;
		lookEast();
		CHECK(logText(g).find("Searching here, you find a hatchet.") != std::string::npos && w.objects[storedIdx].onMap());
		w.deleteObject(storedIdx);
		w.deleteObject(barrelL);
		// Martian Dreams' Move: "Where? " and a direction push a thing; a control panel (0x1CA) that is not loose is "fastened securely"; a panel (0x13A) is not pushed onto bare ground; radium burns
		{
			auto moveEast = [&](int dirKey) {
				g.log.clear();
				g.handleKey('m');
				g.handleKey(KEY_RIGHT);
				if (dirKey)
					g.handleKey(dirKey);
			};
			clearArea();
			int axeM = put(w, 0x32, 0, px + 1, py, 0);
			moveEast(KEY_RIGHT);
			CHECK(logText(g).find("Where? ") != std::string::npos && logText(g).find("East.") != std::string::npos && w.objects[axeM].x == px + 2 && w.objects[axeM].y == py);
			w.deleteObject(axeM);
			int controls = put(w, 0x1CA, 0, px + 1, py, 0);
			w.objects[controls].quality = 0;
			moveEast(0);
			CHECK(logText(g).find("It is fastened securely.") != std::string::npos && w.objects[controls].x == px + 1);
			w.deleteObject(controls);
			int loose = put(w, 0x13A, 0, px + 1, py, 0);
			w.objects[loose].quality = 1;
			moveEast(KEY_RIGHT);
			CHECK(logText(g).find("cannot be moved onto the ground") != std::string::npos && w.objects[loose].x == px + 1);
			w.deleteObject(loose);
			int rad = put(w, 0x1C0, 0, px + 1, py, 0);
			w.actors.status[me] &= 0xF7;
			g.mdSetPsychic(me, 0, 0);
			moveEast(0);
			CHECK(logText(g).find("OUCH. It is very hot") != std::string::npos);
			g.handleKey(KEY_ESC);
			w.actors.status[me] &= 0xF7;
			w.deleteObject(rad);
			clearArea();
		}
		// the story events of the conversations (the script command 0xD1): objects at fixed places, flags, exit codes, the Avatar made whole
		{
			for (auto sq : {std::make_pair(0x2C3, 0x1F3), std::make_pair(0x2C4, 0x1F3), std::make_pair(0x2C2, 0x1F3), std::make_pair(0x13F, 0x194)}) { // (the real ones are put aside)
				std::vector<int> there;
				w.objectsAt(sq.first, sq.second, 0, there);
				for (int i : there)
					if (w.objects[i].actor < 0)
						w.deleteObject(i);
			}
			g.log.clear();
			g.mdEvent(6); // (nothing there: "Aargh!" twice)
			CHECK(logText(g).find("Aargh!") != std::string::npos);
			int first = put(w, 0xB5, 0, 0x2C3, 0x1F3, 0), second = put(w, 0xB5, 0, 0x2C4, 0x1F3, 0);
			g.mdEvent(6);
			CHECK(w.objects[first].frame == 3 && w.objects[first].x == 0x2C2 && w.objects[first].y == 0x1F3 && w.objects[second].frame == 7);
			w.deleteObject(first);
			w.deleteObject(second);
			int p1 = w.addToInventory(1, 0x1CA, 0, 1);
			w.objects[p1].quality = 2;
			w.actors.talkFlags[0x39] = 0;
			g.mdEvent(1);
			CHECK(!(w.objects[p1].quality & 2) && w.objects[p1].quantity == 4 && !(w.actors.talkFlags[0x39] & 8));
			w.deleteObject(p1);
			g.mdEvent(9);
			CHECK(g.mdExit() == 9);
			int keep = w.actors.hp[1];
			w.actors.hp[1] = 1;
			g.mdEvent(0x6F);
			CHECK(w.actors.hp[1] > 1);
			w.actors.hp[1] = (uint8_t)keep;
			int crate = put(w, 0x98, 0, 0x13F, 0x194, 0);
			w.objects[crate].quality = 5;
			g.mdEvent(11);
			CHECK(w.objects[crate].quality == 0 && w.objects[crate].frame == 7);
			w.deleteObject(crate);
		}
		// Martian Dreams' Talk: a thing is read by psychometry, which needs the second psychic power and the thing's status bit 1
		{
			int saw = put(w, 0xF7, 0, px + 1, py, 0);
			auto talkEast = [&]() {
				g.log.clear();
				g.handleKey('t');
				g.handleKey(KEY_RIGHT);
				g.handleKey(KEY_ENTER);
			};
			g.mdSetPsychic(me, 1, 0);
			talkEast();
			CHECK(logText(g).find("nothing!") != std::string::npos);
			g.mdSetPsychic(me, 1, 1);
			talkEast();
			CHECK(logText(g).find("You receive no psychic impressions.") != std::string::npos);
			w.objects[saw].status |= 1;
			talkEast();
			CHECK(logText(g).find("This saw was used by a Martian doctor, or \"Arborist\", for surgery.") != std::string::npos);
			g.mdSetPsychic(me, 1, 0);
			w.deleteObject(saw);
		}
		// Martian Dreams' Drop: radium (0x1C0) burns whoever has no tongs or telekinesis, then lies where the cursor says; a panel (0x13A) is not dropped on bare ground
		{
			int radium = w.addToInventory(1, 0x1C0, 0, 1);
			int panel = w.addToInventory(1, 0x13A, 0, 1);
			std::vector<int> pack;
			w.inventory(1, pack, false);
			auto dropNth = [&](int type, int dx) {
				w.inventory(1, pack, false);
				int nth = 0, at = 0;
				for (size_t k = 0; k < pack.size(); ++k) {
					if (w.objects[pack[k]].location() == ObjRecord::READIED)
						continue; // (the doll keeps what is readied; the pack's places are the rest)
					if (w.objects[pack[k]].type == type)
						nth = at;
					++at;
				}
				g.log.clear();
				g.handleKey('d');
				for (int k = 0; k < nth; ++k)
					g.handleKey(KEY_RIGHT);
				g.handleKey(KEY_ENTER);
				for (int k = 0; k < dx; ++k)
					g.handleKey(KEY_RIGHT);
				g.handleKey(KEY_ENTER);
			};
			g.mdSetPsychic(me, 0, 0);
			w.actors.status[me] &= 0xF7;
			dropNth(0x13A, 1);
			CHECK(logText(g).find("cannot be dropped on the ground") != std::string::npos && !w.objects[panel].deleted);
			dropNth(0x1C0, 1);
			CHECK(logText(g).find("OUCH. It is very hot") != std::string::npos && (w.actors.status[me] & 8));
			bool lying = false;
			for (size_t i = 0; i < w.objects.size(); ++i)
				lying |= !w.objects[i].deleted && w.objects[i].type == 0x1C0 && w.objects[i].onMap() && w.objects[i].x == px + 1 && w.objects[i].y == py;
			CHECK(lying);
			w.actors.status[me] &= 0xF7;
			for (size_t i = 0; i < w.objects.size(); ++i)
				if (!w.objects[i].deleted && (w.objects[i].type == 0x1C0 || w.objects[i].type == 0x13A))
					w.deleteObject((int)i);
			(void)radium;
		}
		clearArea();
		// the bucket (0xA0, recipe 42): empty it holds nothing; with water it wets a barrel, and waters a seed on a mound (bit 8 of the mound's quality); ice is dumped out on a Y
		int bucket = put(w, 0xA0, 0, px + 1, py, 0);
		int barrel2 = put(w, 0x68, 0, px, py + 1, 0);
		w.actors.talkFlags[0x76] = 0;
		useOnSouth();
		CHECK(logText(g).find("There is nothing in the bucket") != std::string::npos && w.objects[bucket].frame == 0);
		w.objects[bucket].frame = 1;
		useOnSouth();
		CHECK(logText(g).find("is all wet") != std::string::npos && w.objects[bucket].frame == 0);
		w.deleteObject(barrel2);
		int seed2 = put(w, 0xFC, 0, px, py + 1, 0);
		int mound2 = put(w, 0xFB, 0, px, py + 1, 0);
		w.objects[bucket].frame = 1;
		useOnSouth();
		CHECK(logText(g).find("You pour the water onto the seed") != std::string::npos && (w.objects[mound2].quality & 8) && w.objects[bucket].frame == 0 && !w.objects[seed2].deleted);
		w.objects[bucket].frame = 2;
		useOnSouth();
		g.handleKey('y');
		CHECK(w.objects[bucket].frame == 0);
		w.deleteObject(mound2);
		w.deleteObject(seed2);
		w.deleteObject(bucket);
		// the barge's lever (0x1A2, recipe 23): stuck until the story allows; then the arrow chooses the frame (east: 1), another key is the centre (4)
		int barge = put(w, 0x1A2, 0, px + 1, py, 0);
		w.actors.talkFlags[0x76] = 0;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("the lever seems stuck") != std::string::npos);
		w.actors.talkFlags[0x76] = 0x60;
		g.log.clear();
		useEast(w, g, px, py);
		g.handleKey(KEY_RIGHT);
		CHECK(logText(g).find("Push lever to ") != std::string::npos && logText(g).find("East.") != std::string::npos && (w.objects[barge].frame & 3) == 1); // (a minute may pass and the barge, finding its way blocked, stop: + 4)
		useEast(w, g, px, py);
		g.handleKey('x');
		CHECK(w.objects[barge].frame == 4);
		w.actors.talkFlags[0x76] = 0;
		w.deleteObject(barge);
		// the manuscript (0x58, recipe 68) on 0x54 sets the flag 0x40 of actor 0x57 and starts his talk
		int paper = put(w, 0x58, 0, px + 1, py, 0);
		int sign = put(w, 0x54, 0, px, py + 1, 0);
		w.actors.talkFlags[0x57] = 0;
		g.log.clear();
		g.handleKey('u');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_DOWN);
		g.handleKey(KEY_ENTER);
		CHECK(w.actors.talkFlags[0x57] & 0x40);
		for (int n = 0; g.talking() && n < 40; ++n) {
			for (char c : std::string("bye"))
				g.handleKey(c);
			g.handleKey(KEY_ENTER);
		}
		w.deleteObject(sign);
		w.deleteObject(paper);
		w.actors.talkFlags[0x57] = 0;
		// a map (0x96, recipe 43) shows its picture until a key
		int map = put(w, 0x96, 0, px + 1, py, 0);
		w.objects[map].quality = 1;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Press any key...") != std::string::npos);
		g.handleKey(' ');
		g.log.clear();
		g.handleKey('u');
		CHECK(logText(g).find("Use") != std::string::npos);
		g.handleKey(KEY_ESC); // the arrows are gone ...
		g.handleKey(KEY_ESC); // ... and the next key gives the command up
		CHECK(logText(g).find("what?") != std::string::npos);
		w.deleteObject(map);
		// the valve (0xDC, recipe 72) and a panel (0x1CA, recipe 45) on a cabinet (0x1C9)
		int valve = put(w, 0xDC, 0, px + 1, py, 0);
		w.actors.talkFlags[0x76] = 0;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("There is no water pressure in the valve system") != std::string::npos);
		w.actors.talkFlags[0x76] = 0x20;
		useEast(w, g, px, py);
		CHECK(w.actors.talkFlags[0x76] == 0x60);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("The canals are already working") != std::string::npos);
		w.deleteObject(valve);
		int cabinet = put(w, 0x1C9, 0, px + 1, py, 0);
		int panel = put(w, 0x1CA, 0, px + 1, py, 0);
		w.objects[cabinet].quality = 2;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Status lights change but you see no other effect") != std::string::npos);
		w.objects[cabinet].quality = 5;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Funny, no sprayer near sprayer controls!") != std::string::npos);
		w.objects[cabinet].quality = 6;
		w.actors.talkFlags[0x2E] &= 0x7F;
		w.actors.talkFlags[0x76] = 0;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Some of the lenses are not responding.") != std::string::npos);
		w.objects[panel].quality = 2;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("The panel is broken") != std::string::npos);
		w.actors.talkFlags[0x76] = 0;
		w.deleteObject(panel);
		w.deleteObject(cabinet);
		// the ruby slippers (0xC, recipe 67) on the ground are picked up
		int slippers = put(w, 0xC, 0, px + 1, py, 0);
		useEast(w, g, px, py);
		bool carriedNow = false;
		std::vector<int> pack;
		w.inventory(1, pack, true);
		for (int i : pack)
			carriedNow |= w.objects[i].type == 0xC;
		CHECK(w.objects[slippers].deleted && carriedNow);
		for (int i : pack)
			if (w.objects[i].type == 0xC)
				w.deleteObject(i);
		// a lever (0x137, recipe 24) with the number 0x7E: quality 1 locks and unlocks the door that has it (0xB3), quality 2 opens and shuts it once the story allows
		int lever = put(w, 0x137, 0, px + 1, py, 0);
		w.objects[lever].quality = 1;
		w.objects[lever].quantity = 0x7E;
		int door7 = put(w, 0xB3, 0, px + 3, py + 1, 0);
		w.objects[door7].quality = 0x7E;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK((w.objects[door7].quality & 0x80) && w.objects[lever].frame == 0);
		useEast(w, g, px, py);
		CHECK(!(w.objects[door7].quality & 0x80) && w.objects[lever].frame == 1);
		w.objects[lever].quality = 2;
		w.actors.talkFlags[0x73] = 0;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("the lever seems stuck") != std::string::npos && w.objects[door7].frame == 0);
		w.actors.talkFlags[0x73] = 0x10;
		useEast(w, g, px, py);
		CHECK(w.objects[door7].frame == 5 && w.objects[lever].frame == 1); // opened (frame 9), and with nobody by it the turn's redraw starts it shutting again
		useEast(w, g, px, py);
		CHECK(w.objects[door7].frame == 1 && w.objects[lever].frame == 0);
		w.objects[door7].quality = 0x7D;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("Strangely, nothing happens") != std::string::npos);
		w.actors.talkFlags[0x73] = 0;
		w.deleteObject(door7);
		w.deleteObject(lever);
		clearArea();
		// the drill (0x1B9, recipe 39) facing east (frame 4): nothing there; an iron vein (0x1BB ore on the free square south of the drill, the vein's quality counts down)
		int drill = put(w, 0x1B9, 4, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("There is nothing to drill into") != std::string::npos);
		int vein = put(w, 0x1BD, 0, px + 2, py, 0);
		w.objects[vein].quality = 2;
		size_t made = w.objects.size();
		useEast(w, g, px, py);
		CHECK(w.objects.size() == made + 1 && w.objects.back().type == 0x1BB && w.objects.back().x == px + 1 && w.objects.back().y == py + 1 && w.objects[vein].quality == 1);
		useEast(w, g, px, py);
		CHECK(w.objects[vein].deleted);
		w.deleteObject(drill);
		clearArea();
		// dreamstuff (0x14B, recipe 53): empty it is nothing; with a hatchet inside the hatchet lies where it was and it is gone
		int stuff = put(w, 0x14B, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You imagine nothing!") != std::string::npos && !w.objects[stuff].deleted);
		World::Obj inner;
		inner.status = ObjRecord::IN_CONTAINER;
		inner.parent = stuff;
		inner.x = inner.y = 0;
		inner.z = 0;
		inner.type = 0x31;
		inner.frame = 0;
		inner.quantity = 1;
		inner.quality = 0;
		inner.actor = -1;
		w.objects.push_back(inner);
		int hatchet = (int)w.objects.size() - 1;
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You imagine a hatchet") != std::string::npos && w.objects[stuff].deleted && !w.objects[hatchet].deleted && w.objects[hatchet].x == px + 1 && w.objects[hatchet].y == py);
		w.deleteObject(hatchet);
		// the mirror away from its place
		int mirror = put(w, 0x93, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You see yourself") != std::string::npos);
		w.deleteObject(mirror);
		(void)me;
	}

	// the sextant (0x60, recipe 33) on the surface: (y - 512) * 240 / 1024 = 27 south, (x - 512) * 360 / 1024 gives east
	{
		std::vector<int> here;
		w.objectsAt(px + 1, py, 0, here);
		for (int i : here)
			if (w.objects[i].actor < 0)
				w.deleteObject(i);
		int sextant = put(w, 0x60, 0, px + 1, py, 0);
		g.log.clear();
		useEast(w, g, px, py);
		CHECK(logText(g).find("You are somewhere near") != std::string::npos);
		CHECK(logText(g).find("S") != std::string::npos);
		w.deleteObject(sextant);
	}

	// Look at a lit torch with 12 minutes left, and at a pocket watch
	{
		std::vector<int> here;
		w.objectsAt(px + 1, py, 0, here);
		for (int i : here)
			if (w.objects[i].actor < 0)
				w.deleteObject(i);
		int torch = put(w, 0x6E, 0, px + 1, py, 0);
		w.objects[torch].quality = 12;
		g.log.clear();
		g.handleKey('l');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("It has 12 more minutes of ") != std::string::npos);
		CHECK(logText(g).find("wick.") != std::string::npos);
		w.deleteObject(torch);
		int watch = put(w, 0x5B, 0, px + 1, py, 0);
		g.log.clear();
		g.handleKey('l');
		g.handleKey(KEY_RIGHT);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("The time is ") != std::string::npos);
		w.deleteObject(watch);
	}

	// cmd_drop (compared with the running original): nobody's own square, a second Escape is "nowhere.", and into the water of a canal the thing is lost (thing_lost_at)
	{
		auto pack = [&]() {
			std::vector<int> held;
			w.inventory(1, held, false);
			for (int i : held)
				w.deleteObject(i);
			return w.addToInventory(1, 0x5B, 0, 1);
		};
		pack();
		g.log.clear();
		g.handleKey('d');
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_ENTER);
		CHECK(logText(g).find("That is not possible.") != std::string::npos);
		g.log.clear();
		g.handleKey('d');
		g.handleKey(KEY_ENTER);
		g.handleKey(KEY_ESC);
		g.handleKey(KEY_ESC);
		CHECK(logText(g).find("nowhere.") != std::string::npos);
		int wx = -1, wy = -1;
		for (int cy = 2; cy < 0x3FE && wx < 0; ++cy)
			for (int cx = 2; cx < 0x3FE; ++cx) {
				if (!w.mdLostAt(0, cx, cy) || !g.canWalk(cx - 1, cy, 0))
					continue;
				std::vector<int> there;
				w.objectsAt(cx - 1, cy, 0, there);
				if (there.empty()) {
					wx = cx;
					wy = cy;
					break;
				}
			}
		CHECK(wx >= 0);
		if (wx >= 0) {
			w.moveObject(w.actorObject(1), wx - 1, wy, 0);
			g.x = wx - 1;
			g.y = wy;
			int item = pack();
			g.log.clear();
			g.handleKey('d');
			g.handleKey(KEY_ENTER);
			g.handleKey(KEY_RIGHT);
			g.handleKey(KEY_ENTER);
			CHECK(w.objects[item].deleted);
			w.moveObject(w.actorObject(1), px, py, 0);
			g.x = px;
			g.y = py;
		}
	}

	// a thing with no recipe (type 0x1FE has none)
	int thing = put(w, 0x1FE, 0, px + 1, py, 0);
	(void)thing;
	g.log.clear();
	useEast(w, g, px, py);
	CHECK(logText(g).find("can't be used") != std::string::npos || logText(g).find("nothing") != std::string::npos);

	std::printf(failures ? "FAILED\n" : "ok\n");
	return failures ? 1 : 0;
}
