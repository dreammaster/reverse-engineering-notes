// Martian Dreams' hazards of time (md_hazards.cpp, sub_22B27): the cold of the nights, the thin air and the tanks of oxygen, the lamps that burn down, the radium that poisons, the daylight
// (skipped without data).

#include "ultima6/map_renderer.h"
#include "ultima6/session.h"
#include "ultima6/view.h"

#include <cstring>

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

int main() {
	static World w;
	w.game = GameId::MartianDreams;
	if (!w.load("md/game/MARTIAN")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	w.objects.reserve(w.objects.size() + 32);
	Game g(w);
	ObjList &al = w.actors;
	int me = al.partyRoster[0];
	for (int i = 0; i < al.partySize; ++i)
		w.moveObject(w.actorObject(al.partyRoster[i]), g.x, g.y, 0);
	g.z = 0;

	// the daylight: 7 at noon, 0 at night (below ground too)
	g.gameClock.hour = 12;
	g.gameClock.minute = 0;
	CHECK(g.mdLight() == 7);
	g.gameClock.hour = 2;
	CHECK(g.mdLight() == 0);
	g.gameClock.hour = 7;
	g.gameClock.minute = 0;
	CHECK(g.mdLight() == 4); // (7:00 is 420 minutes: (420 - 400) / 10 + 2)

	// the ship's lamps by the landing place at dusk (ambient 2), square for square what the original has: a light is the brightest of its sources and reaches further than Ultima VI's
	{
		static World fresh;
		fresh.game = GameId::MartianDreams;
		CHECK(fresh.load("md/game/MARTIAN"));
		::Ultima6::Ultima6::ViewGrid v;
		::Ultima6::Ultima6::ViewBuilder(fresh).build(422, 633, 0, 2, v);
		static const char *const ROWS[5] = {"44444310000", "44444321100", "44444332210", "34444443210", "23344444321"};
		for (int r = 0; r < 5; ++r) {
			std::string got;
			for (int c = 0; c < 11; ++c)
				got += (char)('0' + v.light[r][c]);
			CHECK(got == ROWS[r]);
		}
	}

	// the cold: at night a member of the party freezes, by day not
	al.status[me] &= 0xFE;
	g.gameClock.hour = 12;
	g.gameClock.minute = 0;
	g.advanceTime(5);
	CHECK(!(al.status[me] & 1));
	g.gameClock.hour = 23;
	g.gameClock.minute = 0;
	g.log.clear();
	g.advanceTime(3);
	CHECK((al.status[me] & 1) || me == 0);
	if (me != 0)
		CHECK(logText(g).find("is freezing!") != std::string::npos);
	for (int i = 0; i < al.partySize; ++i) { // (hit points back for the rest)
		al.hp[al.partyRoster[i]] = 200;
		al.status[al.partyRoster[i]] &= 0xFE;
	}

	// the game starts and goes on after a restore with advance_time(0): the cold is told of, no minute passes and it hurts nobody
	g.gameClock.hour = 23;
	g.gameClock.minute = 0;
	g.log.clear();
	g.setPaging(true);
	g.mdStart();
	g.pageLines();
	g.scroll.print("\n\n\n\n\n\n\n\n\n\n"); // (the "more" pause is still on after the prompt was taken back)
	CHECK(g.textWaiting());
	g.setPaging(false);
	CHECK(logText(g).find("is freezing!") != std::string::npos);
	CHECK(g.gameClock.minute == 0);
	for (int i = 0; i < al.partySize; ++i) {
		CHECK(al.hp[al.partyRoster[i]] == 200);
		al.status[al.partyRoster[i]] &= 0xFE;
	}

	// the party's combat modes are at objlist +0x13F1 in the spin-offs (the running original, saved game of a new party: Spector and Nellie Bly fight from the rear, 4)
	{
		static World fight;
		fight.game = GameId::MartianDreams;
		CHECK(fight.load("md/game/MARTIAN"));
		Game f(fight);
		for (int i = 1; i < fight.actors.partySize; ++i)
			fight.actors.unknown13f1[fight.actors.partyRoster[i]] = 4;
		f.handleKey('B');
		for (int i = 1; i < fight.actors.partySize; ++i)
			CHECK(fight.actors.worktype[fight.actors.partyRoster[i]] == 4);
	}

	// the thin air: without a tank a member gasps, with one he breathes again; the hour takes a charge
	g.gameClock.hour = 12;
	g.gameClock.minute = 0;
	al.talkFlags[0x10] |= 0x20;
	int mate = -1;
	for (int i = 0; i < al.partySize; ++i)
		if (al.partyRoster[i] != 1 && al.partyRoster[i] != 6 && al.partyRoster[i] != 0)
			mate = al.partyRoster[i];
	if (mate >= 0) {
		int k = w.actorObject(mate);
		w.objects[k].status &= 0xBF;
		g.log.clear();
		g.advanceTime(1);
		CHECK((w.objects[k].status & 0x40) && logText(g).find("gasps for air!") != std::string::npos);
		int tank = w.addToInventory(mate, 0x83, 0, 3);
		CHECK(tank >= 0);
		g.log.clear();
		g.advanceTime(1);
		CHECK(!(w.objects[k].status & 0x40) && logText(g).find("breathes easier!") != std::string::npos);
		g.gameClock.minute = 59;
		g.advanceTime(1); // the hour changes: a charge is breathed
		CHECK(w.objects[tank].quantity == 2);
	}
	al.talkFlags[0x10] &= 0xDF;

	// a lit oil lamp (0x74) in hand burns down and goes out of fuel (0x73), a lit candle-kind (0x6E) goes out and is gone
	{
		int lamp = w.addToInventory(me, 0x74, 3, 1);
		CHECK(lamp >= 0);
		w.objects[lamp].status = (uint8_t)((w.objects[lamp].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
		g.log.clear();
		g.advanceTime(120);
		CHECK(w.objects[lamp].type == 0x73 && w.objects[lamp].quality == 0);
		CHECK(logText(g).find("is out of fuel.") != std::string::npos);
	}

	// radium (0x1C0) in the pack poisons, inside a lead container (0x8B) it does not
	{
		for (int i = 0; i < al.partySize; ++i)
			al.status[al.partyRoster[i]] &= 0xF7;
		int box = w.addToInventory(me, 0x8B, 0, 1);
		int radium = w.addToInventory(me, 0x1C0, 0, 1);
		CHECK(box >= 0 && radium >= 0);
		g.log.clear();
		g.advanceTime(1);
		CHECK(logText(g).find("is poisoned!") != std::string::npos && (al.status[me] & 8));
		al.status[me] &= 0xF7;
		w.deleteObject(radium);
	}

	// a seed mound (0xFB, quality 0xF) over a hole (0x101) holding a seed (0xFC) stamped with a day and a month four days old grows a frame; a flame (0x9D) of quality 1 takes the next lower frame
	{
		auto put = [&](int type, int frame) {
			World::Obj o;
			o.status = 0;
			o.x = (uint16_t)(g.x + 1);
			o.y = (uint16_t)g.y;
			o.z = 0;
			o.type = (uint16_t)type;
			o.frame = (uint8_t)frame;
			o.quantity = 1;
			o.quality = 0;
			o.actor = -1;
			o.parent = -1;
			w.objects.push_back(o);
			w.addToMap((int)w.objects.size() - 1);
			return (int)w.objects.size() - 1;
		};
		int mound = put(0xFB, 0), hole = put(0x101, 0);
		w.objects[mound].quality = 0x0F;
		World::Obj seed = w.objects[hole];
		seed.status = ObjRecord::IN_CONTAINER;
		seed.type = 0xFC;
		seed.parent = hole;
		seed.quality = 1;  // the day
		seed.quantity = 5; // the month
		w.objects.push_back(seed);
		g.gameClock.month = 5;
		g.gameClock.day = 10;
		g.gameClock.hour = 12;
		g.gameClock.minute = 0;
		g.advanceTime(1);
		CHECK(w.objects[mound].frame == 1);
		int flame = put(0x9D, 2);
		w.objects[flame].quality = 1;
		g.advanceTime(1);
		CHECK(w.objects[flame].frame == 1 && w.objects[flame].quality >= 10 && w.objects[flame].quality <= 15);
	}

	// a steam jet (0x1D0: length 4, no period, direction east) with the power on burns whoever is in its path (10-50); with the power off nobody is hurt
	{
		World::Obj o;
		o.status = 0;
		o.x = (uint16_t)(g.x + 3);
		o.y = (uint16_t)g.y;
		o.z = 0;
		o.type = 0x1D0;
		o.frame = 0;
		o.quantity = 2 << 5;
		o.quality = 4 << 4;
		o.actor = -1;
		o.parent = -1;
		w.objects.push_back(o);
		w.addToMap((int)w.objects.size() - 1);
		int victim = al.partyRoster[0];
		int vk = w.actorObject(victim);
		w.moveObject(vk, g.x + 5, g.y, 0);
		al.hp[victim] = 200;
		g.gameClock.hour = 12;
		al.talkFlags[0x73] &= 0xFB;
		g.advanceTime(1);
		CHECK(al.hp[victim] == 200);
		al.talkFlags[0x73] |= 4;
		g.advanceTime(1);
		CHECK(al.hp[victim] < 200 && al.hp[victim] >= 150);
	}

	// a thing whose tile has the hazard flag (flag 8 of the first set) hurts the person who stands on it each minute (0xA8: 1-20): the types are found in the data
	{
		int type = -1;
		for (int t : {0xA8, 0xD1, 0x17D, 0xD7})
			if (w.flags.flags1[(w.baseTile.firstTile[t]) & (TileFlags::TILES - 1)] & 8)
				type = t;
		if (type >= 0 && !(w.flags.flags3[(w.baseTile.firstTile[type]) & (TileFlags::TILES - 1)] & 4)) {
			World::Obj o;
			o.status = 0;
			o.x = (uint16_t)(g.x + 7);
			o.y = (uint16_t)g.y;
			o.z = 0;
			o.type = (uint16_t)type;
			o.frame = 0;
			o.quantity = 1;
			o.quality = 0;
			o.actor = -1;
			o.parent = -1;
			w.objects.push_back(o);
			w.addToMap((int)w.objects.size() - 1);
			int victim = al.partyRoster[0];
			w.moveObject(w.actorObject(victim), g.x + 7, g.y, 0);
			al.hp[victim] = 250;
			g.gameClock.hour = 12;
			g.advanceTime(1);
			CHECK(al.hp[victim] < 250 || victim == 6);
		}
	}

	// the ray guns (sub_18A64): a shot along the line hurts the first person in it for the gun's damage (20 for the 0x2D) unless he dodges; the freeze ray (0xF1) freezes water (0xA0, frame 1)
	{
		int shooter = al.partyRoster[0], victim = al.partyRoster[al.partySize > 1 ? 1 : 0];
		int sk = w.actorObject(shooter);
		w.moveObject(sk, g.x, g.y, 0);
		if (victim != shooter) {
			int vk = w.actorObject(victim);
			w.moveObject(vk, g.x + 3, g.y, 0);
			int before = al.hp[victim] = 250;
			for (int shot = 0; shot < 40 && al.hp[victim] == before; ++shot)
				g.mdRayShot(shooter, 0x2D, g.x + 3, g.y);
			CHECK(al.hp[victim] <= before && al.hp[victim] >= before - 20); // rolled from 1 to 20, less the armour
		}
		World::Obj o;
		o.status = 0;
		o.x = (uint16_t)(g.x + 2);
		o.y = (uint16_t)g.y;
		o.z = 0;
		o.type = 0xA0;
		o.frame = 1;
		o.quantity = 1;
		o.quality = 0;
		o.actor = -1;
		o.parent = -1;
		w.objects.push_back(o);
		w.addToMap((int)w.objects.size() - 1);
		int water = (int)w.objects.size() - 1;
		g.mdRayShot(shooter, 0xF1, g.x + 3, g.y);
		CHECK(w.objects[water].frame == 2);
	}

	// the worktypes of Martian Dreams' own: 0x15 (the child) hits a member next to it for 6, 0x1A turns a person into a plain thing, 0x13 drifts and hurts what shares its square
	{
		int victim = al.partyRoster[0], vk = w.actorObject(victim);
		w.moveObject(vk, g.x, g.y, 0);
		int kid = w.actorObject(0x44);
		w.moveObject(kid, g.x + 1, g.y, 0);
		al.hp[victim] = 200;
		al.worktype[0x44] = 0x15;
		CHECK(g.mdWorktype(0x44));
		CHECK(al.hp[victim] == 194);
		al.worktype[0x44] = 0x1A;
		int type = w.objects[kid].type, count0 = 0, count1 = 0;
		for (const World::Obj &o : w.objects)
			count0 += !o.deleted && o.actor < 0 && o.type == type && o.x == g.x + 1 && o.y == g.y;
		CHECK(g.mdWorktype(0x44));
		for (const World::Obj &o : w.objects)
			count1 += !o.deleted && o.actor < 0 && o.type == type && o.x == g.x + 1 && o.y == g.y;
		CHECK(w.objects[kid].deleted && count1 == count0 + 1);
		// 0x16 (the maze creature): it walks to the 0xA2 lying in the view and eats it
		{
			int mk = w.actorObject(0x46);
			w.moveObject(mk, g.x + 9, g.y + 9, 0);
			World::Obj bait;
			bait.status = 0;
			bait.x = (uint16_t)(g.x + 6);
			bait.y = (uint16_t)(g.y + 9);
			bait.z = 0;
			bait.type = 0xA2;
			bait.frame = 0;
			bait.quantity = 1;
			bait.quality = 0;
			bait.actor = -1;
			bait.parent = -1;
			w.objects.push_back(bait);
			w.addToMap((int)w.objects.size() - 1);
			int lure = (int)w.objects.size() - 1;
			al.worktype[0x46] = 0x16;
			al.hp[0x46] = 50;
			int d0 = 9;
			for (int i = 0; i < 12 && !w.objects[lure].deleted; ++i)
				g.mdWorktype(0x46);
			(void)d0;
			CHECK(w.objects[lure].deleted);
		}
		// 0x12 (the thing under the sand): it waits until a member is next to it, then comes up and a swarm of 0x16A with it
		{
			int sk = w.actorObject(0x47);
			w.objects[sk].type = 0x175;
			w.objects[sk].status |= 2;
			w.moveObject(sk, g.x + 12, g.y + 12, 0);
			al.worktype[0x47] = 0x12;
			CHECK(g.mdWorktype(0x47) && (w.objects[sk].status & 2));
			auto swarm = [&]() {
				int n = 0;
				for (const World::Obj &o : w.objects)
					n += !o.deleted && o.actor >= 0 && o.type == 0x16A;
				return n;
			};
			int before = swarm();
			w.moveObject(sk, g.x + 1, g.y, 0);
			CHECK(!g.mdWorktype(0x47));
			CHECK(!(w.objects[sk].status & 2));
			CHECK(swarm() >= before + 5);
		}
		CHECK(al.worktype[0x47] == 0x0E);
		// 0x14 (the thief of oxium): next to a member with oxium it takes the stack (and keeps a random part), else it strikes
		{
			int victim = al.partyRoster[0], vk = w.actorObject(victim), tk = w.actorObject(0x48);
			w.moveObject(vk, g.x, g.y, 0);
			w.moveObject(tk, g.x + 1, g.y, 0);
			w.addToInventory(victim, 0x83, 0, 40);
			al.worktype[0x48] = 0x14;
			CHECK(g.mdWorktype(0x48));
			CHECK(g.mdFindCarried(victim, 0x83) < 0);
		}
		// 0x17: a 0x198 with no 0x1A8 beneath it becomes a 0x1A8 and takes a 0x198 piece along
		{
			int tk = w.actorObject(0x49);
			w.objects[tk].type = 0x198;
			w.moveObject(tk, g.x + 8, g.y + 8, 0);
			al.worktype[0x49] = 0x17;
			CHECK(g.mdWorktype(0x49));
			CHECK(w.objects[tk].type == 0x1A8);
			bool piece = false;
			for (const World::Obj &o : w.objects)
				piece |= !o.deleted && o.actor < 0 && o.type == 0x198 && o.x == w.objects[tk].x && o.y == w.objects[tk].y;
			CHECK(piece);
		}
		// 0x19 (the worm): in reach of a member it strikes; far away it burrows (0xFE) now and then
		{
			int tk = w.actorObject(0x4A);
			w.objects[tk].type = 0x16A;
			w.moveObject(tk, g.x + 15, g.y + 15, 0);
			al.worktype[0x4A] = 0x19;
			al.hp[0x4A] = 3;
			CHECK(g.mdWorktype(0x4A));
			CHECK(w.objects[tk].deleted); // a wounded one goes
		}
		// 0x0D (the creeping vine): a root 0x172 grows a tip 0x174 next to it towards the member; the tip leaves a trail 0x173 behind it as it creeps and draws it in when it is hemmed in
		{
			int victim = al.partyRoster[0], vk = w.actorObject(victim), rk = w.actorObject(0x4B);
			w.moveObject(vk, g.x + 2, g.y + 9, 0);
			w.objects[rk].type = 0x172;
			w.moveObject(rk, g.x + 9, g.y + 9, 0);
			al.worktype[0x4B] = 0x0D;
			CHECK(g.mdWorktype(0x4B));
			int tip = w.objects[rk].quality;
			CHECK(tip != 0 && w.objects[w.actorObject(tip)].type == 0x174 && w.objects[w.actorObject(tip)].quality == 0x4B);
			int tk = w.actorObject(tip), trail = 0;
			for (int i = 0; i < 6; ++i)
				g.mdWorktype(tip);
			for (const World::Obj &o : w.objects)
				trail += !o.deleted && o.type == 0x173 && o.quality == tip;
			CHECK(trail >= 1);
			CHECK(!w.objects[tk].deleted);
			// without its root the tip is gone
			w.deleteObject(rk);
			CHECK(g.mdWorktype(tip) && w.objects[tk].deleted);
		}
		// 0x18 (the cave worm): it creeps towards a seed mound and eats it when next to it
		{
			int wk = w.actorObject(0x4C);
			w.moveObject(wk, g.x + 9, g.y + 9, 0);
			for (size_t i = 0; i < w.objects.size(); ++i)
				if (!w.objects[i].deleted && w.objects[i].type == 0xFB)
					w.deleteObject((int)i);
			World::Obj pod;
			pod.status = 0;
			pod.x = (uint16_t)(g.x + 7);
			pod.y = (uint16_t)(g.y + 8);
			pod.z = 0;
			pod.type = 0xFB;
			pod.frame = 0;
			pod.quantity = 1;
			pod.quality = 0;
			pod.actor = -1;
			pod.parent = -1;
			w.objects.push_back(pod);
			w.addToMap((int)w.objects.size() - 1);
			int pk = (int)w.objects.size() - 1;
			al.worktype[0x4C] = 0x18;
			int d0 = 3;
			for (int i = 0; i < 12 && !w.objects[pk].deleted; ++i)
					g.mdWorktype(0x4C);
			(void)d0;
			CHECK(w.objects[pk].deleted);
		}
		int drifter = w.actorObject(0x45);
		w.moveObject(drifter, g.x, g.y, 0);
		al.worktype[0x45] = 0x13;
		CHECK(g.mdWorktype(0x45));
	}

	// the barges: a lever (0x1A2, frame 1 = east) with two pieces (0x1A1) on a strip of canal water moves them one square a minute and stops at the shore
	{
		int bx = -1, by = -1;
		for (int yy = 0; yy < 1024 && bx < 0; ++yy)
			for (int xx = 0; xx < 1000 && bx < 0; ++xx) {
				bool ok = true;
				for (int i = 0; i < 6 && ok; ++i) {
					int t = w.map.tile(0, xx + i, yy) & 0xFF;
					std::vector<int> here;
					w.objectsAt(xx + i, yy, 0, here);
					ok = ((t >= 0x10 && t <= 0x17) || (t >= 0xC0 && t <= 0xC3)) && here.empty();
				}
				if (ok) {
					bx = xx;
					by = yy;
				}
			}
		CHECK(bx >= 0); // a strip of six free canal squares is in the map
		if (bx >= 0) {
			auto make = [&](int type, int x, int q, int quantity, int frame) {
				World::Obj o;
				o.status = 0;
				o.x = (uint16_t)x;
				o.y = (uint16_t)by;
				o.z = 0;
				o.type = (uint16_t)type;
				o.frame = (uint8_t)frame;
				o.quantity = (uint8_t)quantity;
				o.quality = (uint8_t)q;
				o.actor = -1;
				o.parent = -1;
				w.objects.push_back(o);
				w.addToMap((int)w.objects.size() - 1);
				return (int)w.objects.size() - 1;
			};
			int lever = make(0x1A2, bx, 77, 3, 1), p1 = make(0x1A1, bx + 1, 77, 0, 0), p2 = make(0x1A1, bx + 2, 77, 0, 0);
			g.x = bx + 1;
			g.y = by;
			for (int i = 0; i < al.partySize; ++i)
				w.moveObject(w.actorObject(al.partyRoster[i]), 0, 0, 6);
			al.talkFlags[0x76] |= 0x60;
			g.mdMinute();
			CHECK(w.objects[lever].x == bx + 1 && w.objects[p1].x == bx + 2 && w.objects[p2].x == bx + 3);
			g.mdMinute();
			g.mdMinute();
			CHECK(w.objects[p2].x == bx + 5 && w.objects[lever].frame == 1);
			g.mdMinute(); // the next square is not water, or the strip is over
			g.mdMinute();
			CHECK(w.objects[lever].frame >= 4 || w.objects[p2].x >= bx + 6);
		}
	}

	// the people the story keeps alive take no blow
	{
		int victim = 0x59, vk = w.actorObject(victim);
		if (vk >= 0 && !w.objects[vk].deleted) {
			al.hp[victim] = 20;
			g.log.clear();
			g.mdStrike(1, victim, 15);
			CHECK(al.hp[victim] == 0xFF);
			CHECK(logText(g).find("It has no effect.") != std::string::npos);
		}
	}

	// the Avatar dead outside a dream: the party is raised and healed and wakes in the space capsule a week on
	{
		al.talkFlags[0x46] &= 0xF7;
		al.status[1] |= 0x10;
		al.hp[1] = 0;
		g.gameClock.day = 3;
		g.log.clear();
		g.mdAwaken();
		CHECK(!(al.status[1] & 0x10) && al.hp[1] > 0);
		CHECK(g.x == 0x19D && g.y == 0x278 && g.z == 0);
		CHECK(g.gameClock.day == 10 && g.gameClock.hour == 7);
		CHECK(logText(g).find("awaken back at the space capsule") != std::string::npos);
	}

	// the conveyor belt carries the coal one square west (bit 1 of the quality) or east
	{
		auto make = [&](int type, int x, int y, int q, int frame) {
			World::Obj o;
			o.status = 0;
			o.x = (uint16_t)x;
			o.y = (uint16_t)y;
			o.z = 0;
			o.type = (uint16_t)type;
			o.frame = (uint8_t)frame;
			o.quantity = 1;
			o.quality = (uint8_t)q;
			o.actor = -1;
			o.parent = -1;
			w.objects.push_back(o);
			w.addToMap((int)w.objects.size() - 1);
			return (int)w.objects.size() - 1;
		};
		int bx = g.x + 4, by = g.y + 2;
		make(0xBC, bx, by, 1, 1);
		int coal = make(0x1BF, bx, by, 0, 0);
		make(0xBC, bx + 5, by, 0, 1);
		int coal2 = make(0x1BF, bx + 5, by, 0, 0);
		al.talkFlags[0x73] &= 0xFB;
		g.mdBelt(false);
		CHECK(w.objects[coal].x == bx); // the belt is not running
		al.talkFlags[0x73] |= 4;
		g.mdBelt(false);
		CHECK(w.objects[coal].x == bx - 1 && w.objects[coal2].x == bx + 6);
	}

	// things that are struck: a pod splits open, a window with no hit points left breaks
	{
		auto make = [&](int type, int x, int y, int qty) {
			World::Obj o;
			o.status = 0;
			o.x = (uint16_t)x;
			o.y = (uint16_t)y;
			o.z = 0;
			o.type = (uint16_t)type;
			o.frame = 0;
			o.quantity = (uint8_t)qty;
			o.quality = 0;
			o.actor = -1;
			o.parent = -1;
			w.objects.push_back(o);
			w.addToMap((int)w.objects.size() - 1);
			return (int)w.objects.size() - 1;
		};
		int px = g.x + 2, py = g.y + 3;
		int pod = make(0x133, px, py, 200), glass = make(0xD9, px + 1, py, 1);
		CHECK(g.mdBreakableAt(px, py) == pod);
		g.log.clear();
		g.mdHitThing(1, pod, 0x1C);
		CHECK(logText(g).find("The pod splits open!") != std::string::npos && w.objects[pod].deleted);
		g.mdHitThing(1, glass, 0x1C);
		CHECK(w.objects[glass].type == 0xDA);
	}

	// the pieces of a long body (0x17F) take the frame of their neighbours
	{
		int a1 = w.actorFree(0xC1) ? w.addActor(0xC1, 0x17F, g.x + 6, g.y + 6, 0) : -1, a2 = w.actorFree(0xC2) ? w.addActor(0xC2, 0x17F, g.x + 7, g.y + 6, 0) : -1;
		CHECK(a1 >= 0 && a2 >= 0);
		if (a1 >= 0 && a2 >= 0) {
			al.status[0xC1] &= ~0x10;
			al.status[0xC2] &= ~0x10;
			g.mdSegments();
			CHECK(w.objects[a1].frame == 2 && w.objects[a2].frame == 8);
		}

	}
	// worktype 8 (sub_1B936): a hostile creature goes for the nearest member in view and strikes when next to it
	{
		int victim = al.partyRoster[0], vk = w.actorObject(victim);
		w.moveObject(vk, g.x + 2, g.y + 9, 0);
		for (int i = 1; i < al.partySize; ++i)
			w.moveObject(w.actorObject(al.partyRoster[i]), g.x + 2, g.y + 9, 0);
		int fk = w.actorObject(0x4D);
		w.objects[fk].type = 0x16C;
		al.status[0x4D] = 0x20;
		al.worktype[0x4D] = 8;
		al.hp[0x4D] = 50;
		al.hp[victim] = 200;
		w.moveObject(fk, g.x + 6, g.y + 9, 0);
		CHECK(g.mdTarget(0x4D) == al.partyRoster[0] || g.mdTarget(0x4D) >= 0);
		int d0 = std::abs((int)w.objects[fk].x - (g.x + 2));
		CHECK(g.mdWorktype(0x4D));
		CHECK(std::abs((int)w.objects[fk].x - (g.x + 2)) <= d0);
		w.moveObject(fk, g.x + 3, g.y + 9, 0);
		for (int i = 0; i < 40 && al.hp[victim] == 200; ++i)
			g.mdWorktype(0x4D);
		CHECK(al.hp[victim] < 200);
		al.worktype[0x4D] = 0;
		al.status[0x4D] = 0;
	}

	// worktype 0xB (sub_1C322): with a member within three squares it turns on the party sooner or later (worktype 8, side 0x20); worktype 7 (sub_1C062) far from the party does nothing
	{
		int victim = al.partyRoster[0];
		for (int i = 0; i < al.partySize; ++i)
			w.moveObject(w.actorObject(al.partyRoster[i]), g.x + 2, g.y + 9, 0);
		int fk = w.actorObject(0x4D);
		al.status[0x4D] = 0;
		al.worktype[0x4D] = 0x0B;
		al.hp[0x4D] = 50;
		w.moveObject(fk, g.x + 3, g.y + 9, 0);
		for (int i = 0; i < 80 && al.worktype[0x4D] == 0x0B; ++i) {
			w.moveObject(fk, g.x + 3, g.y + 9, 0); // (it drifts: keep it within three squares of the members)
			g.mdWorktype(0x4D);
		}
		CHECK(al.worktype[0x4D] == 8 && (al.status[0x4D] & 0x20));
		(void)victim;
		al.worktype[0x4D] = 7;
		w.moveObject(fk, g.x + 30, g.y + 9, 0);
		al.moves[0x4D] = 12;
		CHECK(g.mdWorktype(0x4D));
		al.worktype[0x4D] = 0;
		al.status[0x4D] = 0;
	}

	// worktype 4 (sub_1BB87): without a ranged weapon "has no ranged weapons!"; worktype 6 (sub_1BDB5), the berserk fighter, strikes the strongest next to it
	{
		int victim = al.partyRoster[0];
		for (int i = 0; i < al.partySize; ++i)
			w.moveObject(w.actorObject(al.partyRoster[i]), g.x + 2, g.y + 9, 0);
		int fk = w.actorObject(0x4D);
		w.objects[fk].type = 0x16C;
		al.status[0x4D] = 0x20;
		al.hp[0x4D] = 50;
		al.worktype[0x4D] = 4;
		w.moveObject(fk, g.x + 6, g.y + 9, 0);
		g.log.clear();
		CHECK(g.mdWorktype(0x4D));
		CHECK(logText(g).find("has no ranged weapons!") != std::string::npos);
		al.worktype[0x4D] = 6;
		al.hp[victim] = 200;
		w.moveObject(fk, g.x + 3, g.y + 9, 0);
		for (int i = 0; i < 60 && al.hp[victim] == 200; ++i) {
			w.moveObject(fk, g.x + 3, g.y + 9, 0);
			g.mdWorktype(0x4D);
		}
		CHECK(al.hp[victim] < 200 || al.partySize > 1);
		al.worktype[0x4D] = 0;
		al.status[0x4D] = 0;
	}

	// worktype 0x95 (sub_2B00E): a person waits until the Avatar is within two squares, then asks to speak
	{
		for (int i = 0; i < al.partySize; ++i)
			w.moveObject(w.actorObject(al.partyRoster[i]), g.x + 2, g.y + 9, 0);
		int av = w.actorObject(1);
		int fk = w.actorObject(0x4D);
		al.worktype[0x4D] = 0x95;
		w.moveObject(fk, w.objects[av].x + 6, w.objects[av].y, 0);
		CHECK(g.mdWorktype(0x4D));
		w.moveObject(fk, w.objects[av].x + 1, w.objects[av].y, 0);
		CHECK(g.mdWorktype(0x4D));
		al.worktype[0x4D] = 0;
	}

	// draw_map_view (sub_2EEA8): an automatic door moves one step a turn, the mirror shows who stands south of it; sub_2E283: the things on the power as the map's things are loaded
	{
		for (int i = 0; i < al.partySize; ++i)
			w.moveObject(w.actorObject(al.partyRoster[i]), g.x + 2, g.y + 9, 0);
		auto make = [&](int type, int frame, int tx, int ty) {
			World::Obj o;
			o.status = 0;
			o.x = (uint16_t)tx;
			o.y = (uint16_t)ty;
			o.z = 0;
			o.type = (uint16_t)type;
			o.frame = (uint8_t)frame;
			o.quantity = o.quality = 0;
			o.actor = -1;
			o.parent = -1;
			w.objects.push_back(o);
			w.addToMap((int)w.objects.size() - 1);
			return (int)w.objects.size() - 1;
		};
		const int av = w.actorObject(al.partyRoster[0]);
		const int door = make(0xB3, 1, g.x, g.y - 3), mirror = make(0x12D, 0, g.x - 3, g.y - 3), lamp = make(0xE4, 7, g.x + 3, g.y - 3);
		const uint8_t power = al.talkFlags[0x73];
		al.talkFlags[0x73] = 0;
		g.mdViewThings();
		CHECK(w.objects[door].frame == 1); // no power
		g.mdBlocksLoaded();
		CHECK(w.objects[lamp].frame == 3);
		al.talkFlags[0x73] = 0x10;
		g.gameClock.hour = 22;
		g.mdBlocksLoaded();
		CHECK(w.objects[lamp].frame == 7);
		w.moveObject(av, g.x, g.y - 2, 0);
		g.mdViewThings();
		CHECK(w.objects[door].frame == 5);
		g.mdViewThings();
		CHECK(w.objects[door].frame == 5); // half open while somebody stands by it
		w.moveObject(av, g.x, g.y - 3, 0);
		g.mdViewThings();
		CHECK(w.objects[door].frame == 9);
		w.moveObject(av, g.x - 3, g.y - 2, 0);
		g.mdViewThings();
		CHECK(w.objects[door].frame == 5);
		CHECK(w.objects[mirror].frame == 1);
		w.moveObject(av, g.x + 2, g.y + 9, 0);
		g.mdViewThings();
		CHECK(w.objects[door].frame == 1);
		CHECK(w.objects[mirror].frame == 0);
		al.talkFlags[0x73] = power;
	}

	// draw_map_view and sub_30435: the machine nearest in view makes its noise while its grid has power
	{
		std::vector<std::pair<int, int>> heard;
		g.sound = [&](int effect, int param) { heard.push_back({effect, param}); };
		const uint8_t power = al.talkFlags[0x73];
		al.talkFlags[0x73] = 0x14;
		for (World::Obj &o : w.objects)
			for (int t : {0x17D, 0xD1, 0xD7, 0xE9, 0xBC, 0x1B0, 0x1B3, 0xC9, 0xD6})
				if (o.type == t)
					o.deleted = true;
		g.mdAmbient();
		heard.clear();
		World::Obj m;
		m.status = 0;
		m.x = (uint16_t)(g.x + 2);
		m.y = (uint16_t)(g.y + 1);
		m.z = 0;
		m.type = 0xC9;
		m.frame = 0;
		m.quantity = m.quality = 0;
		m.actor = -1;
		m.parent = -1;
		w.objects.push_back(m);
		g.mdAmbient();
		CHECK(heard.size() == 1 && heard[0] == std::make_pair(20, 1));
		g.mdAmbient();
		CHECK(heard.size() == 1); // still going
		al.talkFlags[0x73] = 0x10; // the surface's machines too are silent without the underground's power (the list is cut off before them)
		g.mdAmbient();
		CHECK(heard.size() == 2 && heard[1] == std::make_pair(-1, 1));
		w.objects.back().deleted = true;
		al.talkFlags[0x73] = power;
		g.sound = nullptr;
	}

	// a teleporting pad takes the party to the place of its quality
	{
		g.x = 0x2B2 - 5;
		g.y = 0x1CC;
		g.z = 0;
		World::Obj pad;
		pad.status = 0;
		pad.x = (uint16_t)g.x;
		pad.y = (uint16_t)g.y;
		pad.z = 0;
		pad.type = 0xAF;
		pad.frame = 0;
		pad.quantity = 1;
		pad.quality = 2;
		pad.actor = -1;
		pad.parent = -1;
		w.objects.push_back(pad);
		w.addToMap((int)w.objects.size() - 1);
		g.log.clear();
		g.mdStepOn();
		CHECK(g.x == 0x80 && g.y == 0x8D && g.z == 0);
	}

	// the squares of the dreams (0x1CD) are not seen: nothing from that type on is drawn (put_tile_in_cell)
	{
		using ::Ultima6::Ultima6::MapRenderer;
		static World mw;
		mw.game = GameId::MartianDreams;
		CHECK(mw.load("md/game/MARTIAN"));
		static Framebuffer with, without;
		MapRenderer before(mw);
		before.draw(with, 61, 102, 2);
		int hidden = 0;
		for (World::Obj &o : mw.objects)
			if (!o.deleted && o.onMap() && o.z == 2 && o.type == 0x1CD && std::abs((int)o.x - 61) < 6 && std::abs((int)o.y - 102) < 6) {
				o.deleted = true;
				++hidden;
			}
		CHECK(hidden > 0);
		MapRenderer after(mw);
		after.draw(without, 61, 102, 2);
		CHECK(std::memcmp(with.pixels(), without.pixels(), 320 * 200) == 0);
	}

	std::printf(failures ? "FAILED\n" : "ok\n");
	return failures ? 1 : 0;
}
