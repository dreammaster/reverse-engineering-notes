// Martian Dreams' dream machines (md_dream.cpp): a chair, a pod, a control and the cabinet's panel start the dream of whoever sits in the pod; the Avatar's body walks level 2 alone, the squares
// of type 0x1CD lead on and wake the dreamer (skipped without data).

#include "ultima6/session.h"
#include "files/shape.h"
#include "ultima6/stats_view.h"

#include <cstdio>
#include <filesystem>
#include <cstring>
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

// the intermission of MIDGAME5.LZC that opens the Avatar's dream waits for a key after each line
static void skipMidgame(Game &g) {
	for (int i = 0; i < 12; ++i)
		g.handleKey(KEY_ENTER);
}

int main() {
	static World w;
	w.game = GameId::MartianDreams;
	if (!w.load("md/game/MARTIAN")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	w.objects.reserve(w.objects.size() + 64);
	Game g(w);
	int px = g.x, py = g.y;
	ObjList &al = w.actors;
	for (int i = 0; i < al.partySize; ++i)
		w.moveObject(w.actorObject(al.partyRoster[i]), px, py, 0);

	// the machine: the chair 0x122 (frame 1), the pod 0x121, the control 0x120, the thing 0x64 and the cabinet 0x1C9 (quality 4) within five squares
	int chair = put(w, 0x122, 1, px + 1, py + 4, 0);
	(void)chair;
	int podX = px + 1, podY = py + 6;
	put(w, 0x121, 0, podX, podY, 0);
	int control = put(w, 0x120, 0, px, py + 4, 0);
	put(w, 0x64, 0, px + 2, py + 4, 0);
	int cabinet = put(w, 0x1C9, 0, px + 3, py + 4, 0);
	w.objects[cabinet].quality = 4;

	// nobody sits in it
	g.log.clear();
	g.mdDreamMachine(cabinet);
	skipMidgame(g);
	CHECK(logText(g).find("There is nobody sitting in the machine.") != std::string::npos);
	CHECK(!g.mdDreaming());

	// a machine that has ceased to work
	al.talkFlags[0x46] |= 8;
	g.log.clear();
	g.mdDreamMachine(cabinet);
	skipMidgame(g);
	CHECK(logText(g).find("ceased functioning") != std::string::npos);
	al.talkFlags[0x46] &= 0xF7;

	// a companion sits there: it dreams until dawn (eight in the morning of the next day when it is past eight now)
	g.gameClock.hour = 10;
	g.gameClock.minute = 30;
	int day = g.gameClock.day;
	w.moveObject(w.actorObject(2), podX, podY, 0);
	g.log.clear();
	g.mdDreamMachine(cabinet);
	skipMidgame(g);
	CHECK(logText(g).find("dreams until dawn while the party waits.") != std::string::npos);
	CHECK(!g.mdDreaming());
	CHECK(g.gameClock.hour >= 8 && g.gameClock.day == (day % 28) + 1);
	CHECK(!(al.status[2] & 4));
	CHECK(g.mdTakeMorning());
	CHECK(!g.mdTakeMorning());
	w.moveObject(w.actorObject(2), px, py, 0);

	// the Avatar sits there: the dream begins at 100, 59 of level 2, the body (actor 0) is the one that walks, alone
	g.gameClock.hour = 3;
	g.gameClock.minute = 0;
	int partySize = al.partySize;
	w.moveObject(w.actorObject(1), podX, podY, 0);
	g.x = podX;
	g.y = podY;
	g.log.clear();
	g.mdDreamMachine(cabinet);
	skipMidgame(g);
	CHECK(g.mdDreaming());
	CHECK(g.x == 100 && g.y == 59 && g.z == 2);
	CHECK(al.partySize == partySize && al.partyRoster[partySize] == 0);
	int body = w.actorObject(0);
	CHECK(body >= 0 && w.objects[body].x == 100 && w.objects[body].y == 59 && w.objects[body].z == 2);
	CHECK(w.objects[body].type == 0x157 || w.objects[body].type == 0x158);
	CHECK(al.hp[0] == ::Ultima6::Ultima6::ActorStats::maxHealth(w, 1));
	CHECK(w.objects[w.actorObject(1)].x == podX && w.objects[w.actorObject(1)].z == 0); // the Avatar stays on the chair

	// the dream is kept beside the save and comes back with it
	{
		std::filesystem::create_directories("build/mdstate_test");
		g.saveDir = "build/mdstate_test";
		g.mdSaveState();
		Game g2(w);
		g2.saveDir = "build/mdstate_test";
		CHECK(!g2.mdDreaming());
		g2.mdLoadState();
		CHECK(g2.mdDreaming());
	}

	// sub_2CAAD: the temporary things go when a dream square sends the body on; the others and the squares themselves stay
	const int temp = put(w, 0x58, 0, 90, 59, 2), stays = put(w, 0x58, 0, 91, 59, 2);
	w.objects[temp].status = 0x20;

	// a square of type 0x1CD without flags leads to y = quantity, x = quality
	int portal = put(w, 0x1CD, 0, 101, 59, 2);
	w.objects[portal].quantity = 20;
	w.objects[portal].quality = 30;
	w.moveObject(body, 101, 59, 2);
	g.x = 101;
	g.y = 59;
	g.mdStepOn();
	CHECK(g.x == 30 && g.y == 20 && g.z == 2);
	CHECK(w.objects[body].x == 30 && w.objects[body].y == 20);
	CHECK(w.objects[temp].deleted && !w.objects[stays].deleted && !w.objects[portal].deleted);

	// a square of type 0x1CE gives the dreamer another body (with a quality) or his own (without)
	{
		int look = put(w, 0x1CE, 0, 30, 20, 2);
		w.objects[look].quality = 1;
		g.mdStepOn();
		CHECK(w.objects[body].type == 0x13E || w.objects[body].type == 0x13F);
		w.objects[look].quality = 0;
		g.mdStepOn();
		CHECK(w.objects[body].type == (al.baseObjFrame[1] & 0x3FF));
		w.deleteObject(look);
	}

	// sub_507F3: each step onto the terrain 0x6F doubles the speed of its animation, up to four speeds, "...faster!" from the second on
	{
		const int sx = g.x, sy = g.y, sz = g.z;
		int at = -1;
		for (int i = 0; i < (int)w.anim.count; ++i)
			if (w.anim.tileToAnimate[i] == 0x6F)
				at = i;
		CHECK(at >= 0);
		g.x = 48;
		g.y = 16;
		g.z = 2;
		CHECK(w.map.tile(2, 48, 16) == 0x6F);
		g.log.clear();
		g.mdStepOn();
		CHECK(w.anim.shiftValues[at] == 3 && w.anim.andMasks[at] == 0x18);
		CHECK(logText(g).find("...faster!") == std::string::npos);
		g.mdStepOn();
		CHECK(w.anim.shiftValues[at] == 2 && w.anim.andMasks[at] == 0x0C);
		CHECK(logText(g).find("...faster!") != std::string::npos);
		for (int i = 0; i < 5; ++i)
			g.mdStepOn();
		CHECK(w.anim.shiftValues[at] == 0 && w.anim.andMasks[at] == 3);
		g.x = sx;
		g.y = sy;
		g.z = sz;
	}

	// the scene of actor 0x50 ends: its 0x1CD and the picture above go, the person stands where its schedule starts
	Schedule::Entry e = w.schedule.entry(w.schedule.index[0x50]);
	put(w, 0x1CD, 0, e.x, e.y, 2);
	put(w, 0x124, 3, e.x, e.y - 1, 2);
	g.mdDreamEnd(0x50);
	{ // (the game's own objects of the scene may have been there first: one of each is gone)
		std::vector<int> a, b;
		w.objectsAt(e.x, e.y, 2, a);
		w.objectsAt(e.x, e.y - 1, 2, b);
		int n1 = 0, n2 = 0;
		for (int i : a)
			n1 += w.objects[i].type == 0x1CD;
		for (int i : b)
			n2 += w.objects[i].type == 0x124;
		CHECK(n1 <= 1 && n2 <= 1);
	}
	int person = w.actorObject(0x50);
	CHECK(person >= 0 && w.objects[person].x == e.x && w.objects[person].y == e.y && w.objects[person].z == 2);

	// a square with flags 5 (sub_52159): the things of the scene are made anew (the 0x93 at 0xC1, 0x9C), actor 0x50 stands at 0xA5, 0xA4 with frame 9, the first psychic number is 2
	{
		int sq = put(w, 0x1CD, 0, 34, 20, 2);
		w.objects[sq].status = 5;
		w.objects[sq].quantity = 21;
		w.objects[sq].quality = 21;
		w.moveObject(body, 34, 20, 2);
		g.x = 34;
		g.y = 20;
		g.mdStepOn();
		CHECK(g.mdPsychic(0, 0) == 2);
		int p = w.actorObject(0x50);
		CHECK(w.objects[p].x == 0xA5 && w.objects[p].y == 0xA4 && w.objects[p].frame == 9);
		std::vector<int> here;
		w.objectsAt(0xC1, 0x9C, 2, here);
		bool made = false;
		for (int i : here)
			made |= w.objects[i].type == 0x93;
		CHECK(made);
	}

	// a square with flags 0x44 (sub_51944): the maze is made anew (a 0xA1 at 0x24, 0x36, hedges 0xD9), actor 0x54 stands at 0x37, 0x3D
	{
		int sq = put(w, 0x1CD, 0, 35, 20, 2);
		w.objects[sq].status = 0x44;
		w.objects[sq].quantity = 22;
		w.objects[sq].quality = 22;
		w.moveObject(body, 35, 20, 2);
		g.x = 35;
		g.y = 20;
		g.mdStepOn();
		std::vector<int> here;
		w.objectsAt(0x24, 0x36, 2, here);
		bool made = false;
		for (int i : here)
			made |= w.objects[i].type == 0xA1;
		CHECK(made);
		int hedges = 0;
		for (const World::Obj &o : w.objects)
			hedges += !o.deleted && o.type == 0xD9 && o.z == 2 && o.x >= 0x37 && o.x <= 0x3B && o.y >= 0x39 && o.y <= 0x41;
		CHECK(hedges >= 20);
		int p = w.actorObject(0x54);
		CHECK(w.objects[p].x == 0x37 && w.objects[p].y == 0x3D && w.objects[p].frame == 9);
	}

	// a square with flags 0x60 (sub_52843): the stones 0x84 and the four 0x70 corners are made anew, actor 0x55 stands at 0x4E, 0x4D
	{
		int sq = put(w, 0x1CD, 0, 36, 20, 2);
		w.objects[sq].status = 0x60;
		w.objects[sq].quantity = 23;
		w.objects[sq].quality = 23;
		w.moveObject(body, 36, 20, 2);
		g.x = 36;
		g.y = 20;
		g.mdStepOn();
		int stones = 0, corners = 0;
		for (const World::Obj &o : w.objects) {
			stones += !o.deleted && o.type == 0x84 && o.z == 2 && o.x >= 0x49 && o.x <= 0x57 && o.y >= 0x4A && o.y <= 0x51;
			corners += !o.deleted && o.type == 0x70 && o.z == 2 && o.quality == 0xFF;
		}
		CHECK(stones == 1 + 12 + 8 + 4 && corners >= 4);
		int p = w.actorObject(0x55);
		CHECK(w.objects[p].x == 0x4E && w.objects[p].y == 0x4D && w.objects[p].frame == 1);
	}

	// the flags 4 (sub_52491): the little room is made at x = quality, y = quantity (nine things 0x1A1 / 0x1A2), actor 0x57 stands at the square 2 north, a stored thing (0x78, quality 1) holds a 0x7A
	{
		int store = put(w, 0x78, 0, 100, 60, 2);
		w.objects[store].quality = 1;
		int sq = put(w, 0x1CD, 0, 37, 20, 2);
		w.objects[sq].status = 4;
		w.objects[sq].quantity = 60;
		w.objects[sq].quality = 100;
		w.moveObject(body, 37, 20, 2);
		g.x = 37;
		g.y = 20;
		g.mdStepOn();
		int room = 0, made7a = 0;
		for (const World::Obj &o : w.objects) {
			room += !o.deleted && (o.type == 0x1A1 || o.type == 0x1A2) && o.z == 2 && o.x >= 100 && o.x <= 102 && o.y >= 58 && o.y <= 60;
			made7a += !o.deleted && o.type == 0x7A && o.x == 100 && o.y == 60;
		}
		CHECK(room == 9 && made7a == 1);
		int p = w.actorObject(0x57);
		CHECK(w.objects[p].x == 100 && w.objects[p].y == 58 && w.objects[p].frame == 9);
		CHECK(w.objects[store].invisible());
	}

	// the flags 0x85 (sub_52B0C): the first time the people 0x51 and 0xA-0xF stand in the room (frame 9) and a 0x14B holding a 0xEB is made at 0x34, 0x50
	{
		int sq = put(w, 0x1CD, 0, 38, 20, 2);
		w.objects[sq].status = 0x85;
		w.objects[sq].quantity = 0x66;
		w.objects[sq].quality = 0x39;
		w.moveObject(body, 38, 20, 2);
		g.x = 38;
		g.y = 20;
		g.mdStepOn();
		int p = w.actorObject(0x0C);
		CHECK(w.objects[p].x == 0x3C && w.objects[p].y == 0x5E && w.objects[p].frame == 9);
		int box = -1;
		for (size_t i = 0; i < w.objects.size(); ++i)
			if (!w.objects[i].deleted && w.objects[i].type == 0x14B && w.objects[i].x == 0x34 && w.objects[i].y == 0x50 && w.objects[i].z == 2)
				box = (int)i;
		CHECK(box >= 0);
		bool oil = false;
		for (const World::Obj &o : w.objects)
			oil |= !o.deleted && o.type == 0xEB && o.parent == box && o.frame == 4;
		CHECK(oil);
	}

	// the flags 0xA1 (sub_51C96): a 0x77 at 0x7E, 0x21 and a 0x49 at 0x75, 0x21 are made, the box (0x14B) at 0x73, 0x21 holds a 0x81, actor 0x52 stands at 0x5F, 0x10 with frame 9
	{
		int sq = put(w, 0x1CD, 0, 39, 20, 2);
		w.objects[sq].status = 0xA1;
		w.objects[sq].quantity = 21;
		w.objects[sq].quality = 21;
		w.moveObject(body, 39, 20, 2);
		g.x = 39;
		g.y = 20;
		g.mdStepOn();
		int p = w.actorObject(0x52);
		CHECK(w.objects[p].x == 0x5F && w.objects[p].y == 0x10 && w.objects[p].frame == 9);
		int n77 = 0, n49 = 0;
		for (const World::Obj &o : w.objects) {
			n77 += !o.deleted && o.type == 0x77 && o.x == 0x7E && o.y == 0x21;
			n49 += !o.deleted && o.type == 0x49 && o.x == 0x75 && o.y == 0x21;
		}
		CHECK(n77 == 1 && n49 == 1);
		int box = -1;
		for (size_t i = 0; i < w.objects.size(); ++i)
			if (!w.objects[i].deleted && w.objects[i].type == 0x14B && w.objects[i].x == 0x73 && w.objects[i].y == 0x21 && w.objects[i].z == 2)
				box = (int)i;
		CHECK(box >= 0 && g.mdContents(box).size() == 1 && w.objects[g.mdContents(box)[0]].type == 0x81);
	}

	// a square with flags 0x20 (sub_514B0): the body is given a vial (0x14B) with a 0x38, the foes (0x16C) appear round it, a thing of the list in the region goes, and combat begins
	{
		int junk = put(w, 0x38, 0, 10, 20, 2);
		int sq = put(w, 0x1CD, 0, 33, 20, 2);
		w.objects[sq].status = 0x20;
		w.objects[sq].quantity = 40;
		w.objects[sq].quality = 20;
		w.moveObject(body, 33, 20, 2);
		g.x = 33;
		g.y = 20;
		auto foes = [&]() {
			int n = 0;
			for (const World::Obj &o : w.objects)
				n += !o.deleted && o.type == 0x16C;
			return n;
		};
		int before = foes();
		g.mdStepOn();
		CHECK(g.x == 20 && g.y == 40);
		CHECK(w.objects[junk].deleted);
		CHECK(foes() >= before + 1);
		std::vector<int> inv;
		w.inventory(0, inv, true);
		bool vial = false;
		for (int i : inv)
			vial |= w.objects[i].type == 0x14B;
		CHECK(vial);
	}

	// the battle's foes die (sub_19300 counts them, the last one is the faint, sub_50836): the things of the room x 0x21-0x27, y 0x19-0x1F go to the new room, the body wakes at 0x10, 0x33
	{
		int bed = put(w, 0x151, 0, 0x22, 0x1A, 2);
		int sword = put(w, 0x38, 0, 0x23, 0x1A, 2);
		int pile = put(w, 0x14E, 0, 0x24, 0x1B, 2);
		int n = al.partySize > 1 ? al.partySize - 1 : 4;
		g.log.clear();
		for (int i = 0; i < n; ++i)
			g.mdKilled(2);
		CHECK(logText(g).find("Overcome by fatigue, you pass out.") != std::string::npos);
		CHECK(logText(g).find("All your friends have been killed!") != std::string::npos);
		CHECK(w.objects[bed].deleted);
		bool bag = false;
		for (const World::Obj &o : w.objects)
			bag |= !o.deleted && o.type == 0x155 && o.x == 0x22 - 0x13 && o.y == 0x1A + 0x18 && o.z == 2;
		CHECK(bag);
		CHECK(w.objects[sword].type == 0x10 && w.objects[sword].x == 0x23 - 0x13 && w.objects[sword].y == 0x1A + 0x18);
		CHECK(w.objects[pile].x == 0x24 - 0x13 && w.objects[pile].y == 0x1B + 0x18);
		CHECK(w.objects[body].x == 0x10 && w.objects[body].y == 0x33 && w.objects[body].z == 2 && w.objects[body].frame == 0xB);
		CHECK(g.x == 0x10 && g.y == 0x33 && g.mdDreaming());
		CHECK(g.mdTakeMorning());
	}

	// a square with flags 0x40 (sub_5189D): the Avatar falls off the cliff, the body lies there; the dream number is 0x40
	int cliff = put(w, 0x1CD, 0, 32, 20, 2);
	w.objects[cliff].status = 0x40;
	w.objects[cliff].quantity = 22;
	w.objects[cliff].quality = 33;
	w.moveObject(body, 32, 20, 2);
	g.x = 32;
	g.y = 20;
	g.log.clear();
	g.mdStepOn();
	CHECK(logText(g).find("You fall off the cliff!") != std::string::npos);
	CHECK(w.objects[body].type == 0x126 || w.objects[body].type == 0x127);
	CHECK(g.x == 33 && g.y == 22);

	// a wake square (flags 0x24): the clock reads eight in the morning, the body goes back to level 6, the view to the Avatar on the chair
	int wake = put(w, 0x1CD, 0, 31, 20, 2);
	w.objects[wake].status = 0x24;
	w.moveObject(body, 31, 20, 2);
	g.x = 31;
	g.y = 20;
	g.log.clear();
	g.mdStepOn();
	CHECK(!g.mdDreaming());
	CHECK(g.gameClock.hour == 8 && g.gameClock.minute == 0);
	CHECK(g.x == podX && g.y == podY && g.z == 0);
	CHECK(w.objects[body].z == 6);
	CHECK(w.objects[body].type == w.objects[w.actorObject(1)].type && w.objects[body].frame == 9); // the number 0x40: the looks come back
	CHECK(logText(g).find("You wake up.") != std::string::npos);
	CHECK(g.mdTakeMorning());
	CHECK(al.worktype[0] == 0 && al.worktype[1] == 2);

	// the dream body dies (sub_30093): with a place kept by a square 0xC4 it is made whole there, without one the dreamer wakes
	{
		g.mdDreamMachine(cabinet);
	skipMidgame(g);
		CHECK(g.mdDreaming());
		int sq = put(w, 0x1CD, 0, 103, 59, 2);
		w.objects[sq].status = 0xC4;
		w.objects[sq].quantity = 25;
		w.objects[sq].quality = 26;
		w.moveObject(body, 103, 59, 2);
		g.x = 103;
		g.y = 59;
		g.mdStepOn();
		CHECK(g.x == 26 && g.y == 25);
		w.moveObject(body, 40, 40, 2);
		g.x = 40;
		g.y = 40;
		al.hp[0] = 0;
		al.status[0] |= 0x10;
		g.log.clear();
		g.mdKilled(0);
		CHECK(logText(g).find("You feel your dream consciousness returning.") != std::string::npos);
		CHECK(g.mdDreaming() && g.x == 26 && g.y == 25 && !(al.status[0] & 0x10) && al.hp[0] > 0);
		// the dream 0xC0: a square 0xC0 keeps the place and sets the number; the body's death then starts the talk of 0x66 and sets his flag 0x80
		{
			int sq2 = put(w, 0x1CD, 0, 104, 59, 2);
			w.objects[sq2].status = 0xC0;
			w.objects[sq2].quantity = 25;
			w.objects[sq2].quality = 26;
			w.moveObject(body, 104, 59, 2);
			g.x = 104;
			g.y = 59;
			g.mdStepOn();
			al.talkFlags[0x66] &= 0x7F;
			g.mdKilled(0);
			CHECK(al.talkFlags[0x66] & 0x80);
			for (int guard = 0; guard < 60 && g.talking(); ++guard) { // (the talk is ended with the word that ends one)
				for (char c : std::string("bye"))
					g.handleKey(c);
				g.handleKey(13);
				g.handleKey(' ');
			}
			CHECK(!g.talking());
		}
		g.mdDreamFinish(0x51); // wakes
		CHECK(!g.mdDreaming());
		g.mdDreamMachine(cabinet);
	skipMidgame(g);
		CHECK(g.mdDreaming());
		g.log.clear();
		g.mdKilled(0);
		CHECK(logText(g).find("You shake yourself awake from the nightmare.") != std::string::npos);
		CHECK(!g.mdDreaming());
	}

	// the person 0x66 dies in a dream (sub_1DCFF): the dreamer wakes and the machines cease to work
	{
		g.mdDreamMachine(cabinet);
	skipMidgame(g);
		CHECK(g.mdDreaming());
		g.mdKilled(0x66);
		skipMidgame(g); // the intermission of MIDGAMEA.LZC
		CHECK(!g.mdDreaming() && (al.talkFlags[0x46] & 8));
		int sleeper = w.actorObject(0x10);
		CHECK(sleeper >= 0 && w.objects[sleeper].x == 0xA4 && w.objects[sleeper].y == 0xC4 && w.objects[sleeper].z == 4 && w.objects[sleeper].frame == 9);
		al.talkFlags[0x46] &= 0xF7;
	}

	// the drawbridge (sub_4F5A0): without the surface power it will not move; with it the span of three squares is made, the levers' frames are 1, the next pull takes it in
	{
		g.x = px;
		g.y = py;
		g.z = 0;
		w.moveObject(w.actorObject(1), px, py, 0);
		int bx = -1, by = -1;
		for (int tryY = py + 10; tryY < py + 40 && bx < 0; ++tryY)
			for (int tryX = px + 6; tryX < px + 30 && bx < 0; ++tryX) {
				bool free = true;
				for (int dx = -3; dx <= 0; ++dx) {
					std::vector<int> here;
					w.objectsAt(tryX + dx, tryY, 0, here);
					free &= here.empty();
				}
				if (free) {
					bx = tryX;
					by = tryY;
				}
			}
		CHECK(bx >= 0);
		int l1 = put(w, 0xC4, 0, px + 1, py + 1, 0), l2 = put(w, 0xC4, 0, px + 2, py + 1, 0);
		int anchor = put(w, 0xC3, 0, bx, by, 0);
		for (int l : {l1, l2}) {
			w.objects[l].quality = 0xA;
			w.objects[l].quantity = 0x55;
		}
		w.objects[anchor].quality = 0x55;
		w.objects[anchor].quantity = 3;
		al.talkFlags[0x73] &= 0xEF;
		g.log.clear();
		g.mdLeverBridge(l1);
		CHECK(logText(g).find("any power for the machinery") != std::string::npos);
		al.talkFlags[0x73] |= 0x10;
		g.log.clear();
		g.mdLeverBridge(l1);
		CHECK(logText(g).find("slides out") != std::string::npos);
		int pieces = 0;
		for (const World::Obj &o : w.objects)
			pieces += !o.deleted && o.type == 0xC3 && o.frame == 2 && o.quality == 0x55 && o.y == by && o.x >= bx - 3 && o.x <= bx - 1;
		CHECK(pieces == 3 && w.objects[l1].frame == 1 && w.objects[l2].frame == 1);
		g.log.clear();
		g.mdLeverBridge(l1);
		CHECK(logText(g).find("retracts") != std::string::npos);
		CHECK(w.objects[l1].frame == 0);
	}

	// the panel lever (sub_5328B): number 4 needs the lenses; number 3 aligns them; then the canals work
	{
		int lev = put(w, 0xC4, 0, px + 3, py + 1, 0);
		w.objects[lev].quality = 0x14;
		w.objects[lev].quantity = 4;
		al.talkFlags[0x76] &= 0x9F;
		g.log.clear();
		g.mdLeverPanel(lev);
		CHECK(logText(g).find("no water pressure") != std::string::npos);
		w.objects[lev].quantity = 3;
		g.mdLeverPanel(lev);
		CHECK(al.talkFlags[0x76] & 0x20);
		w.objects[lev].quantity = 4;
		g.mdLeverPanel(lev);
		CHECK(al.talkFlags[0x76] & 0x40);
	}

	// the power lever number 1 (sub_5328B, sub_53550): the machines change (a 0x9A goes a frame on, a 0xC9 gets the bit 4, a 0xD6 becomes 0xD7); the cut (5) puts them back
	{
		int lev = put(w, 0xC4, 0, px + 3, py + 2, 0);
		w.objects[lev].quality = 0x14;
		w.objects[lev].quantity = 1;
		int m1 = put(w, 0x9A, 0, 5, 5, 1), m2 = put(w, 0xC9, 0, 6, 5, 1), m3 = put(w, 0xD6, 0, 7, 5, 1);
		al.talkFlags[0x73] &= 0xEB;
		al.talkFlags[0x71] &= 0xF7;
		g.mdLeverPanel(lev);
		CHECK((al.talkFlags[0x73] & 4) && w.objects[m1].frame == 1 && (w.objects[m2].frame & 4) && w.objects[m3].type == 0xD7);
		al.talkFlags[0x71] |= 8;
		w.objects[lev].quantity = 5;
		g.log.clear();
		g.mdLeverPanel(lev);
		CHECK(logText(g).find("Power prematurely cut off.") != std::string::npos);
		CHECK(!(al.talkFlags[0x73] & 4) && w.objects[m1].frame == 0 && !(w.objects[m2].frame & 4) && w.objects[m3].type == 0xD6);
		// the surface power by night lights the lamps (0xE4)
		int lamp = put(w, 0xE4, 0, 8, 5, 0);
		g.gameClock.hour = 22;
		al.talkFlags[0x73] |= 4;
		al.talkFlags[0x71] &= 0xF7;
		al.talkFlags[0x73] &= 0xEF;
		w.objects[lev].quantity = 2;
		g.mdLeverPanel(lev);
		CHECK((al.talkFlags[0x73] & 0x10) && w.objects[lamp].frame == 7);
	}

	// the lenses (sub_5415A) take the 0xD2 of frame 0 away, the canals (sub_542B1) make a 0x1CC at 0x243, 0x27A, Chsheket's treatment (sub_543C4) kills 0x41 and puts 0x42 at 0x394, 0x284
	{
		int lens = put(w, 0xD2, 0, 0x13C, 0x117, 0);
		g.mdLensScene();
		CHECK(w.objects[lens].deleted);
		auto count = [&]() {
			int n = 0;
			for (const World::Obj &o : w.objects)
				n += !o.deleted && o.type == 0x1CC && o.x == 0x243 && o.y == 0x27A;
			return n;
		};
		int before = count();
		g.mdCanalScene();
		CHECK(count() == before + 1);
		g.log.clear();
		g.mdChsheketScene();
		for (int i = 0; i < 20 && !(w.actors.status[0x41] & 0x10); ++i)
			g.handleKey(KEY_ENTER); // the intermission of MIDGAME9.LZC waits for a key after each line
		CHECK(w.actors.status[0x41] & 0x10);
		CHECK(logText(g).find("inert form of Raxachk") != std::string::npos);
		Bytes pic;
		Shape shape;
		CHECK(w.mdMidgameItem(8, 4, pic) && pic.size() > 4 && shape.load(&pic[4], pic.size() - 4) && shape.width > 100);
		int k = w.actorObject(0x42);
		CHECK(w.objects[k].x == 0x394 && w.objects[k].y == 0x284);
	}

	// the story events 2, 4, 5, 0x35 and 0xFF (sub_56B3A)
	{
		g.mdEvent(5);
		int k18 = w.actorObject(0x18);
		CHECK(w.objects[k18].z == 6 && (w.objects[k18].status & 0x80) && al.worktype[0x18] == 0);
		g.mdEvent(4);
		CHECK(!(w.objects[k18].status & 0x80));
		g.mdEvent(2);
		CHECK(al.hp[0x3C] == 0 && (al.status[0x3C] & 0x10));
		int before = 0, after = 0;
		for (const World::Obj &o : w.objects)
			before += !o.deleted && o.type == 0x91;
		g.mdEvent(0x35);
		for (const World::Obj &o : w.objects)
			after += !o.deleted && o.type == 0x91;
		CHECK(after >= before + 1 && after <= before + 6);
		int gz = g.z;
		w.moveObject(w.actorObject(0x67), 5, 5, gz);
		int dd = put(w, 0xDB, 0, 0x2B, 0x0F, gz);
		g.mdEvent(0x69);
		CHECK(w.objects[dd].frame == 7 && w.objects[w.actorObject(0x69)].type == 0x171 && g.mdExit() == 0x69);
		int bag = put(w, 0x155, 0, 10, 0x20, gz);
		w.objects[bag].quality = 0x5B;
		al.status[0x5B] |= 0x10;
		al.hp[0x5B] = 0;
		g.mdEvent(0x39);
		CHECK(w.objects[bag].deleted && !(al.status[0x5B] & 0x10) && al.hp[0x5B] > 0);
		// the stone puzzle (0x38): 25 stones with the number 10 on level 4 set the flag 8 and clear 0x10
		int savedZ = g.z;
		g.z = 4;
		for (int i = 0; i < 25; ++i) {
			int st = put(w, 0x84, 0, 0x49 + i % 5, 0x31 + i / 5, 4);
			w.objects[st].quantity = 10;
		}
		g.mdEvent(0x38);
		CHECK((al.talkFlags[0x55] & 8) && !(al.talkFlags[0x55] & 0x10) && g.mdExit() == 0x38);
		w.objects[w.objects.size() - 1].quantity = 9;
		g.mdEvent(0x38);
		CHECK(!(al.talkFlags[0x55] & 8));
		// the planting battle (0x37): the foes (0x16E) stand about
		int foes = 0, foes0 = 0;
		for (const World::Obj &o : w.objects)
			foes0 += !o.deleted && o.type == 0x16E;
		g.mdEvent(0x37);
		for (const World::Obj &o : w.objects)
			foes += !o.deleted && o.type == 0x16E;
		CHECK(foes >= foes0 + 6);
		g.z = savedZ;
		// the exit codes of a conversation (sub_55F77): 0x65 makes the picture 14 at 0x34, 0x20 and the square above it; 0x67 shoots the members one by one
		int pics0 = 0, pics1 = 0;
		for (const World::Obj &o : w.objects)
			pics0 += !o.deleted && o.type == 0x124 && o.quality == 0x0E && o.x == 0x34 && o.y == 0x20;
		g.mdExitCode(0x65);
		for (const World::Obj &o : w.objects)
			pics1 += !o.deleted && o.type == 0x124 && o.quality == 0x0E && o.x == 0x34 && o.y == 0x20;
		CHECK(pics1 == pics0 + 1);
		al.talkFlags[0x68] = 0;
		g.log.clear();
		g.mdExitCode(0x67);
		CHECK(logText(g).find("heavily wounded.") != std::string::npos && (al.talkFlags[0x68] & 4));
		g.mdExitCode(0x67);
		CHECK(logText(g).find("critical!") != std::string::npos && (al.talkFlags[0x68] & 8));
		// exit code 0xA (sub_54D89): the dream people 0x50-0x57 are hidden and parked at level 6, 0x2A-0x31 are shown
		g.mdExitCode(0xA);
		for (int i = 0; i < 12 && !(w.objects[w.actorObject(0x52)].status & 0x80); ++i)
			g.handleKey(KEY_ENTER); // the intermission of MIDGAMEB.LZC (what the keys that follow do is not the test's business: the party is dying here)
		CHECK((w.objects[w.actorObject(0x52)].status & 0x80) && w.objects[w.actorObject(0x52)].z == 6);
		CHECK(!(w.objects[w.actorObject(0x2B)].status & 0x80));
		CHECK(!g.endingStarted());
		g.mdEvent(0xFF);
		CHECK(!g.handleKey(' ') && g.endingStarted());
	}

	// the lever of the turned world (sub_53496 number 1, word_4115E = 4): the map is drawn half a turn round and a click above the middle leads the party the other way (sub_33E5C)
	{
		for (int guard = 0; guard < 60 && g.talking(); ++guard) { // (the conversation of the awakening above is ended with the word that ends one, then "Press any key...")
			for (char c : std::string("bye"))
				g.handleKey(c);
			g.handleKey(13);
			g.handleKey(' ');
		}
		g.x = px;
		g.y = py;
		g.z = 0;
		int lever = put(w, 0xC4, 0, px + 3, py + 3, 0);
		w.objects[lever].quality = 0x15;
		w.objects[lever].quantity = 1;
		Framebuffer plain, turned;
		g.render(plain);
		g.mdLeverWorld(lever);
		g.render(turned);
		CHECK(std::memcmp(plain.pixels(), turned.pixels(), Framebuffer::WIDTH * Framebuffer::HEIGHT) != 0);
		CHECK(g.mouseKey(8 + 5 * 16 + 4, 8 + 2 * 16 + 4, false) == KEY_DOWN);
		// a square 0x1D1 of quality 6 turns the world three quarters
		int dz = put(w, 0x1D1, 0, g.x, g.y, 0);
		w.objects[dz].quality = 6;
		g.log.clear();
		g.mdStepOn();
		CHECK(logText(g).find("You feel dizzy...") != std::string::npos);
		CHECK(g.mouseKey(8 + 5 * 16 + 4, 8 + 2 * 16 + 4, false) == KEY_RIGHT || g.mouseKey(8 + 5 * 16 + 4, 8 + 2 * 16 + 4, false) == KEY_LEFT);
		w.deleteObject(dz);
		g.mdLeverWorld(lever); // (the lever turns it to normal again when it is turned)
		g.mdLeverWorld(lever);
		g.mdLeverWorld(lever); // back to normal
		CHECK(g.mouseKey(8 + 5 * 16 + 4, 8 + 2 * 16 + 4, false) == KEY_UP);
	}

	// the end of a scene and the waking in one (the mirror, the manuscript ...): only while dreaming
	g.mdDreamFinish(0x51);
	CHECK(!g.mdDreaming());
	(void)control;

	// Look at a picture of a dream (0x124, quality 3): MDREAM.LZC's picture fills the right panel until a key, then the prompt comes back
	{
		w.moveObject(w.actorObject(1), px, py, 0);
		g.x = px;
		g.y = py;
		g.z = 0;
		int pic = put(w, 0x124, 3, px + 1, py, 0);
		w.objects[pic].quality = 3;
		Framebuffer before, shown;
		g.render(before);
		g.handleKey('l');
		g.handleKey(KEY_RIGHT);
		g.render(shown);
		CHECK(std::memcmp(before.pixels(), shown.pixels(), Framebuffer::WIDTH * Framebuffer::HEIGHT) != 0);
		g.handleKey(' ');
		Framebuffer after;
		g.render(after);
		CHECK(std::memcmp(after.pixels(), shown.pixels(), Framebuffer::WIDTH * Framebuffer::HEIGHT) != 0);
	}

	std::printf(failures ? "FAILED\n" : "ok\n");
	return failures ? 1 : 0;
}
