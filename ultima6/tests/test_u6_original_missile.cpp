// A shot of Ultima VI (perform_attack, fire_missile, combat_hit_check and damage_roll) in the original code of the unpacked GAME.EXE on the 8086 interpreter and Combat::attackWith, from the same
// people and the same random numbers, with the target two squares away on open ground: the hit points and status of the target, the experience and karma, the ammunition used, the weapon used up
// (a thrown one that struck, a wand that vanished) and the three bolts of the triple crossbow and the next random number (the two must have rolled the same number of times). The flight itself (fly_missile) is not run.
// Needs build/u6_game_unpacked.exe (python tools/unexepack.py u6/game/GAME.EXE build/u6_game_unpacked.exe) and the game's data (skipped without them).

#include "engine/random.h"
#include "original_code.h"
#include "ultima6/combat.h"
#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::Combat;
using ::Ultima6::Ultima6::World;

int main() {
	OriginalExe o;
	if (!o.load("build/u6_game_unpacked.exe", "u6/u6_game.idc")) {
		std::printf("skip (no unpacked U6 GAME.EXE)%c", 10);
		return 0;
	}
	static World w;
	w.game = GameId::Ultima6;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)%c", 10);
		return 0;
	}
	w.objects.reserve(w.objects.size() + 4096);
	BorlandRandom rngE, rngO;
	::Ultima6::Ultima6::TextWindow scroll(22, 14, 17, 10);
	Combat c(w, rngE, scroll);
	o.stackSeg = o.DS_SEG; // (the shooter's x and y are passed by address: SS = DS as in the game)
	o.stackTop = 0xF800;
	const uint16_t LEVEL = 0x6000, WORK = 0x6100, MOVE = 0x6300;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x4669C, LEVEL);
	far(0x40D94, WORK);
	far(0x4259C, MOVE);
	int dist = 2, consumed120 = 0;
	std::vector<int> rolls;
	o.stub(0x2DBDE, 8, [&](Cpu8086 &c2) { c2.ax = (uint16_t)dist; }); // the distance to the target
	o.stub(0x19FA2, 6, [](Cpu8086 &c2) { c2.ax = 0x121; }); // trigger_trap_check: the ammunition the shooter has (object 0x121)
	std::vector<int> fan;
	o.stub(0x37CBD, 16, [&](Cpu8086 &c2) {
		c2.ax = 1; // fly_missile: the flight is not run
		fan.clear();
		for (int q = 0; q < 6; ++q)
			fan.push_back((int16_t)o.w(0x4C452 + 2 * q));
	});
	o.stub(0x18C09, 6, [](Cpu8086 &c2) { c2.ax = 5; });     // terrain_at: grass
	o.stub(0x19C1A, 6, [](Cpu8086 &c2) { c2.ax = 0xFFFF; }); // top_object_at: nothing
	o.stub(0x1B26F, 8, [](Cpu8086 &) {});                    // a thing put down on the square
	o.stub(0x1B8B8, 6, [](Cpu8086 &) {});
	o.stub(0x1B9ED, 4, [&](Cpu8086 &c2) { c2.ax = c2.read16(c2.ds, 0x4EE4 + 2 * 0x121); }); // sub_1B9ED: how many of the ammunition the shooter has
	o.stub(0x263D4, 4, [](Cpu8086 &) {});                  // actor_frame_for_direction
	o.stub(0x12CB6, 0, [](Cpu8086 &) {});
	o.stub(0x2BA3E, 2, [](Cpu8086 &c2) { c2.ax = 0; });   // nobody interferes
	o.stub(0x17C83, 0, [](Cpu8086 &) {});                  // scroll_printf
	o.stub(0x36E85, 4, [](Cpu8086 &) {});                  // a sound
	o.stub(0x2D04C, 2, [](Cpu8086 &c2) { c2.ax = c2.read16(c2.ss, (uint16_t)(c2.sp + 4)); }); // the thing's person: itself
	o.stub(0x1D15C, 2, [](Cpu8086 &c2) { c2.ax = 0; });   // get_object_name
	o.stub(0x1AC65, 2, [&](Cpu8086 &c2) { consumed120 += c2.read16(c2.ss, (uint16_t)(c2.sp + 4)) == 0x120; }); // consume_one
	o.stub(0x2CAFE, 0, [](Cpu8086 &) {});                  // alert_townspeople (react_to_attack itself runs)
	o.stub(0x19D00, 2, [](Cpu8086 &c2) { c2.ax = 0x120; }); // the first thing a person carries: the weapon
	o.stub(0x19D59, 0, [](Cpu8086 &c2) { c2.ax = 0xFFFF; });
	o.stub(0x197BA, 6, [](Cpu8086 &c2) { c2.ax = 0xFFFF; }); // the first thing on a square (sub_197BA) and the next (sub_199FF): none
	o.stub(0x199FF, 0, [](Cpu8086 &c2) { c2.ax = 0xFFFF; });
	o.stub(0x1297E, 2, [](Cpu8086 &) {}); // redraw_screen
	o.stub(0x1CB82, 0, [](Cpu8086 &) {}); // draw_map_view
	o.stub(0x18F86, 0, [](Cpu8086 &) {}); // compute_visibility
	o.stub(0x12C6C, 0, [](Cpu8086 &) {}); // idle_redraw
	o.stub(0x2B9AF, 2, [](Cpu8086 &c2) { c2.ax = 0; });   // the armour worn (is_cursed in the IDB): none
	o.stub(0x2C97F, 2, [](Cpu8086 &) {});                  // print_wound_text
	o.stub(0x3B8F9, 4, [&](Cpu8086 &c2) {
		int hi = (int16_t)c2.read16(c2.ss, (uint16_t)(c2.sp + 4)), lo = (int16_t)c2.read16(c2.ss, (uint16_t)(c2.sp + 6));
		c2.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
		rolls.push_back(lo * 1000 + hi), rolls.push_back(c2.ax);
	});
	int expGiven = 0, karmaTaken = 0;
	o.stub(0x2B4E4, 4, [&](Cpu8086 &c2) { expGiven += c2.read16(c2.ss, (uint16_t)(c2.sp + 4)); });  // the experience for the attacker
	o.stub(0x11FB8, 2, [&](Cpu8086 &c2) { karmaTaken += c2.read16(c2.ss, (uint16_t)(c2.sp + 4)); }); // karma taken
	int tgtActor = -1, tgtX = 0, tgtY = 0;
	o.stub(0x2B8E1, 6, [&](Cpu8086 &c2) { // attackable_actor_at: the target, if the square is its own
		int y = c2.read16(c2.ss, (uint16_t)(c2.sp + 4)), x = c2.read16(c2.ss, (uint16_t)(c2.sp + 6));
		c2.ax = (uint16_t)(x == tgtX && y == tgtY ? tgtActor : 0xFFFF);
	});
	std::vector<int> pick;
	for (int a = 2; a < 0xE0 && pick.size() < 2; ++a)
		if (w.actorObject(a) >= 0 && c.armourClass(a) == 0)
			pick.push_back(a);
	if (pick.size() < 2) {
		std::printf("skip (no people)%c", 10);
		return 0;
	}
	const int attacker = pick[0], defender = pick[1];
	int ka = w.actorObject(attacker), kd = w.actorObject(defender);
	int px = 0, py = 0;
	for (int y = 100; y < 900 && !px; y += 5)
		for (int x = 100; x < 900 && !px; x += 5) {
			bool ok = true;
			for (int yy = y - 1; yy <= y + 1 && ok; ++yy)
				for (int xx = x - 1; xx <= x + 5 && ok; ++xx) {
					std::vector<int> there;
					w.objectsAt(xx, yy, 0, there);
					int tl = w.map.tile(0, xx, yy) & (TileFlags::TILES - 1);
					ok = !(w.flags.flags1[tl] & 3) && !(w.flags.flags2[tl] & 0x20) && there.empty();
				}
			if (ok) {
				px = x;
				py = y;
			}
		}
	if (!px) {
		std::printf("skip (no open ground)%c", 10);
		return 0;
	}
	w.moveObject(ka, px, py, 0);
	w.moveObject(kd, px + dist, py, 0);
	tgtActor = defender;
	tgtX = px + dist;
	tgtY = py;
	int withExp = 0, failures = 0, runs = 0, hurt = 0;
	const int weapons[] = {0x21, 0x24, 0x25, 0x26, 0x29, 0x2A, 0x31, 0x32, 0x36, 0x4F, 0x50};
	for (int empty = 0; empty < 2; ++empty) // the second time the shot goes at the square with nobody on it
	for (int weapon : weapons) {
		tgtActor = empty ? -1 : defender;
		w.moveObject(kd, px + dist, py + (empty ? 2 : 0), 0);
		for (int seed = 1; seed <= 150; ++seed) {
			BorlandRandom pat((uint16_t)(seed * 5 + weapon));
			int dst = ((pat.next() & 3) == 0 ? 0x20 : (pat.next() & 3) == 0 ? 0x40 : 0), dhp = 1 + pat.next() % 12;
			int astr = 1 + pat.next() % 30, adex = 1 + pat.next() % 30, dstr = 1 + pat.next() % 30, ddex = 1 + pat.next() % 30;
			int dos = (pat.next() & 3) << 5; // object status: 0x40 cursed
			struct Who {
				int a, k, str, dex, st, os;
			} who[2] = {{attacker, ka, astr, adex, 0, 0}, {defender, kd, dstr, ddex, dst, dos}};
			expGiven = karmaTaken = 0;
			if (w.objects[kd].deleted) { // (a kill removed the body of the last run)
				w.objects[kd].deleted = false;
				w.addToMap(kd);
			}
			w.actors.exp[attacker] = 0;
			for (const Who &p : who) {
				w.actors.strength[p.a] = (uint8_t)p.str;
				w.actors.dexterity[p.a] = (uint8_t)p.dex;
				w.actors.status[p.a] = (uint8_t)p.st;
				w.actors.objFrame[p.a] = (uint16_t)(w.objects[p.k].type | (w.objects[p.k].frame << 10));
				w.actors.hp[p.a] = (uint8_t)(p.a == defender ? dhp : 200);
				w.actors.worktype[p.a] = 0x81;
				w.actors.movementFlags[p.a] = 0;
				w.objects[p.k].status = (uint8_t)p.os;
				o.cpu.write8(o.DS_SEG, (uint16_t)(0x8C4A + p.a), (uint8_t)p.str);
				o.cpu.write8(o.DS_SEG, (uint16_t)(0x3316 + p.a), (uint8_t)p.dex);
				o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + p.a), (uint8_t)p.st);
				o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + p.a), (uint8_t)p.os);
				o.cpu.write8(o.DS_SEG, (uint16_t)(0x66E4 + p.a), (uint8_t)(p.a == defender ? dhp : 200));
				o.cpu.write8(WORK, (uint16_t)p.a, 0x81);
				o.cpu.write8(LEVEL, (uint16_t)p.a, w.actors.level[p.a]);
				o.cpu.write8(MOVE, (uint16_t)p.a, 0);
				o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * p.a), (uint16_t)(w.objects[p.k].type | (w.objects[p.k].frame << 10)));
				uint32_t v = (uint32_t)(w.objects[p.k].x & 0x3FF) | ((uint32_t)(w.objects[p.k].y & 0x3FF) << 10);
				for (int q = 0; q < 3; ++q)
					o.cpu.write8(o.DS_SEG, (uint16_t)(0x6828 + 3 * p.a + q), (uint8_t)(v >> (8 * q)));
			}
			// the weapon: object 0x120 of the original; a readied thing of the attacker for the engine
			int wi = w.addToInventory(attacker, weapon, 0, 1);
			w.objects[wi].status = (uint8_t)((w.objects[wi].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * 0x120), (uint16_t)weapon);
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * 0x121), 10);
			o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + 0x120), (uint8_t)ObjRecord::READIED);
			int ammoType = (weapon == 0x29 || weapon == 0x36) ? 0x37 : (weapon == 0x2A || weapon == 0x32) ? 0x38 : 0, ai = -1;
			if (ammoType) {
				ai = w.addToInventory(attacker, ammoType, 0, 10);
				w.objects[ai].quantity = 10;
			}
			consumed120 = 0;
			rolls.clear();
			o.setW(0x48F03, (uint16_t)(empty ? 0xFFFF : defender)); // word_48F03: the target (perform_attack copies it to word_4C4EE)
			o.setW(0x404AA, 0);
			rngO.seed((uint16_t)seed);
			rngE.seed((uint16_t)seed);
			int tx = tgtX, ty = tgtY;
			o.tracing = true; // (the addresses run are kept for the message of a failure)
			o.executed.clear();
			if (!o.call(0x2D13D, {0x120, (uint16_t)ty, (uint16_t)tx, (uint16_t)attacker})) {
				std::printf("the original stopped: %s at %04X:%04X (weapon %X); last run:", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, weapon);
				size_t bad = 0;
				for (size_t q = 0; q < o.executed.size(); ++q)
					if (o.executed[q] < 0x10000) {
						bad = q;
						break;
					}
				for (size_t q = bad > 30 ? bad - 30 : 0; q < bad + 2 && q < o.executed.size(); ++q)
					std::printf(" %X", o.executed[q]);
				std::printf("%c", 10);
				return 1;
			}
			int oHp = o.cpu.read8(o.DS_SEG, (uint16_t)(0x66E4 + defender)), oSt = o.cpu.read8(o.DS_SEG, (uint16_t)(0x9FAB + defender));
			w.actors.globals[8] = 100; // (karma does not go below 0)
			int karmaBefore = w.actors.globals[8];
			if (empty)
				c.attackWith(attacker, -1, weapon, true, -1, tx, ty);
			else
				c.attackWith(attacker, defender, weapon, true);
			int eKarma = karmaBefore - w.actors.globals[8];
			// (the engine's body is an object of its own: only the status, the hit points, the experience and the karma are compared)
			int oAmmo = ammoType ? o.cpu.read8(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * 0x121)) : 0, eAmmo = ammoType && !w.objects[ai].deleted ? w.objects[ai].quantity : 0;
			bool oGone = consumed120 > 0, eGone = w.objects[wi].deleted;
			int oNext = (int)rngO.next(), eNext = (int)rngE.next();
			auto steps = [&](int target) {
				BorlandRandom t((uint16_t)seed);
				for (int n = 0; n < 40; ++n)
					if ((int)t.next() == target)
						return n;
				return -1;
			};
			int oSteps = steps(oNext), eSteps = steps(eNext);
			bool same = w.actors.hp[defender] == oHp && w.actors.status[defender] == oSt && w.actors.exp[attacker] == expGiven && eKarma == karmaTaken && oAmmo == eAmmo && oGone == eGone && oNext == eNext;
			if (!same && failures < 3) {
				std::printf("fan %d %d %d / %d %d %d (target %d,%d); original rolls (lo*1000+hi, value):", fan[0], fan[1], fan[2], fan[3], fan[4], fan[5], tgtX, tgtY);
				for (int r : rolls)
					std::printf(" %d", r);
				std::printf("%c", 10);
			}
			if (!same && failures < 10)
				std::printf("DIFF weapon %X seed %d (side %02X, hp %d): hp %d/%d status %02X/%02X exp %d/%d karma %d/%d ammo %d/%d used up %d/%d next random %d/%d (steps %d/%d) (engine/original)%c", weapon, seed, dst, dhp, w.actors.hp[defender], oHp, w.actors.status[defender], oSt, w.actors.exp[attacker], expGiven, eKarma, karmaTaken, eAmmo, oAmmo, eGone, oGone, eNext, oNext, eSteps, oSteps, 10);
			failures += !same;
			hurt += (oSt & 0x10) != 0;
			withExp += expGiven > 0;
			++runs;
			if (!w.objects[wi].deleted)
				w.deleteObject(wi);
			if (ai >= 0 && !w.objects[ai].deleted)
				w.deleteObject(ai);
		}
	}
	std::printf("%d runs, %d differences (the original killed the target in %d, gave experience in %d)%c", runs, failures, hurt, withExp, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
