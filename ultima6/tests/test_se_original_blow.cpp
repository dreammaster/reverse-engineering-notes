// A blow of Savage Empire (attack_with_weapon, sub_2B47D, with strike, hurt_target and hit_flash) in the original's code on the 8086 interpreter and Combat::seAttack, from the same people and
// the same random numbers: the hit points, the status and the worktype of the one struck must be the same. Melee weapons next to the target, no armour (skipped without the game).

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
	OriginalSe o;
	if (!o.load()) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	static World w;
	w.game = GameId::SavageEmpire;
	if (!w.load("se/game/SAVAGE")) {
		std::printf("skip (no game data)%c", 10);
		return 0;
	}
	w.objects.reserve(w.objects.size() + 64);
	BorlandRandom rngE, rngO;
	::Ultima6::Ultima6::TextWindow scroll(22, 14, 17, 10);
	Combat c(w, rngE, scroll);
	const uint16_t WORK = 0x6000, BASE = 0x6100, MOVE = 0x6300, COMBAT = 0x6400;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x44166, WORK);
	far(0x4AF9E, BASE);
	far(0x44062, MOVE);
	far(0x44E44, COMBAT);
	o.stub(0x2BE13, 6, [](Cpu8086 &c2) { c2.ax = 1; });    // distance_to_actor: next to it
	o.stub(0x37658, 2, [](Cpu8086 &) {});                   // play_sound_effect
	o.stub(0x28764, 2, [](Cpu8086 &) {});                   // become_corpse
	o.stub(0x2A6AD, 2, [](Cpu8086 &c2) { c2.ax = 0; });    // kill_actor (not reached: the hit points are many)
	o.stub(0x286F7, 4, [](Cpu8086 &) {});                   // add_experience
	o.stub(0x2B14D, 6, [](Cpu8086 &) {});                   // the person's reaction (sub_2B14D)
	o.stub(0x2B042, 2, [](Cpu8086 &) {});                   // target_answers
	o.stub(0x28F74, 2, [](Cpu8086 &c2) { c2.ax = 0; });    // the armour worn: none
	o.stub(0x1E046, 2, [](Cpu8086 &c2) { c2.ax = 0; });    // object_name
	o.stub(0x18AB9, 0, [](Cpu8086 &) {});                   // print_string
	o.stub(0x31838, 2, [](Cpu8086 &) {});
	o.stub(0x3B58F, 4, [&](Cpu8086 &c2) {
		int hi = (int16_t)c2.read16(c2.ss, (uint16_t)(c2.sp + 4)), lo = (int16_t)c2.read16(c2.ss, (uint16_t)(c2.sp + 6));
		c2.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	o.stub(0x37A40, 16, [](Cpu8086 &c2) { c2.ax = 1; });  // fly_missile
	std::vector<int> pick;
	for (int a = 2; a < 0xE0 && pick.size() < 2; ++a)
		if (w.actorObject(a) >= 0 && a != 0x19 && a != 0x0B && a != 0x1F && a != 0x2F && a != 0x37 && a != 0x21 && a != 0x23 && c.armourClass(a) == 0)
			pick.push_back(a);
	if (pick.size() < 2) {
		std::printf("skip (no people)%c", 10);
		return 0;
	}
	const int attacker = pick[0], defender = pick[1];
	int ka = w.actorObject(attacker), kd = w.actorObject(defender);
	w.moveObject(kd, w.objects[ka].x + 1, w.objects[ka].y, w.objects[ka].z);
	int failures = 0, runs = 0, hurt = 0;
	const int WEAPONS[] = {0x18, 0x1D, 0x22, 0x76, 0x21, 0x77, 0x5E, 0x2C, 0x15, 0x23, 0x24};
	for (int weapon : WEAPONS) {
		for (int seed = 1; seed <= 120; ++seed) {
			BorlandRandom pat((uint16_t)(seed * 5 + weapon));
			int ast = pat.next() & 1 ? 0x20 : 0, dst = (pat.next() & 7) == 0 ? 4 : 0;
			int astr = 1 + pat.next() % 30, adex = 1 + pat.next() % 30, dstr = 1 + pat.next() % 30, ddex = 1 + pat.next() % 30;
			int dwt = 9 + (pat.next() & 3), dos = (pat.next() & 3) << 6;
			struct Who {
				int a, k, str, dex, st, os, wt;
			} who[2] = {{attacker, ka, astr, adex, ast, 0, 0x81}, {defender, kd, dstr, ddex, dst, dos, dwt}};
			for (const Who &p : who) {
				w.actors.strength[p.a] = (uint8_t)p.str;
				w.actors.dexterity[p.a] = (uint8_t)p.dex;
				w.actors.status[p.a] = (uint8_t)p.st;
				w.actors.worktype[p.a] = (uint8_t)p.wt;
				w.actors.hp[p.a] = 200;
				w.actors.movementFlags[p.a] = 0;
				w.objects[p.k].status = (uint8_t)p.os;
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x53E8 + p.a), (uint8_t)p.str);
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x4606 + p.a), (uint8_t)p.dex);
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x6CF0 + p.a), (uint8_t)p.st);
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x329C + p.a), (uint8_t)p.os);
				o.cpu.write8(WORK, (uint16_t)p.a, (uint8_t)p.wt);
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x6DF4 + p.a), 200);
				o.cpu.write8(MOVE, (uint16_t)p.a, 0);
				o.cpu.write16(BASE, (uint16_t)(2 * p.a), w.actors.baseObjFrame[p.a]);
				o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * p.a), (uint16_t)(w.objects[p.k].type | (w.objects[p.k].frame << 10)));
				o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x78E4 + 3 * p.a), 100);
				o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x78E5 + 3 * p.a), (uint16_t)(100 << 2));
				o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x78E6 + 3 * p.a), 1);
			}
			// the weapon: object 0x120 of the original; a readied thing of the attacker for the engine
			int wi = w.addToInventory(attacker, weapon, 0, 1);
			w.objects[wi].status = (uint8_t)((w.objects[wi].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
			o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * 0x120), (uint16_t)weapon);
			o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x54F1 + 2 * 0x120), 0);
			o.setW(0x4B0A2, (uint16_t)defender); // target_object
			o.setW(0x40842, 0xFFFF);
			o.setW(0x42258, 0);
			rngO.seed((uint16_t)seed);
			rngE.seed((uint16_t)seed);
			if (!o.call(0x2B47D, {0x120, 100, 100, (uint16_t)attacker})) {
				std::printf("the original stopped: %s at %04X:%04X%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, 10);
				return 1;
			}
			int oHp = o.cpu.read8(OriginalSe::DS_SEG, (uint16_t)(0x6DF4 + defender)), oSt = o.cpu.read8(OriginalSe::DS_SEG, (uint16_t)(0x6CF0 + defender)), oWt = o.cpu.read8(WORK, (uint16_t)defender);
			c.seAttack(attacker, weapon, w.objects[kd].x, w.objects[kd].y, true, defender);
			bool same = w.actors.hp[defender] == oHp && w.actors.status[defender] == oSt && w.actors.worktype[defender] == oWt;
			if (!same && failures < 10)
				std::printf("DIFF weapon %X seed %d: hp %d/%d status %02X/%02X worktype %02X/%02X (engine/original)%c", weapon, seed, w.actors.hp[defender], oHp, w.actors.status[defender], oSt,
							w.actors.worktype[defender], oWt, 10);
			failures += !same;
			hurt += oHp < 200;
			++runs;
			w.deleteObject(wi);
		}
	}
	std::printf("%d runs, %d differences (the original hurt the target in %d)%c", runs, failures, hurt, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
