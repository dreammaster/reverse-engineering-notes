// Ultima VI's stat and weapon routines of the unpacked GAME.EXE on the 8086 interpreter against the engine: adjusted_strength (sub_2B3D7), adjusted_dexterity (sub_2B401), adjusted_intelligence
// (sub_2B448), max_hit_points (sub_2B519), max_magic_points (sub_2B549), weapon_range (sub_2BA04), weapon_damage (sub_2C0D4) and the armour table (sub_2B973) for every combination of the numbers and bits that count.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "original_code.h"
#include "ultima6/combat.h"
#include "ultima6/session.h"
#include "ultima6/stats_view.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::ActorStats;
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
	BorlandRandom rng(1);
	::Ultima6::Ultima6::TextWindow scroll(22, 14, 17, 10);
	Combat c(w, rng, scroll);
	const uint16_t LEVEL = 0x6000;
	o.setW(0x4669C, 0);
	o.setW(0x4669E, LEVEL);
	const int actor = 3;
	int k = w.actorObject(actor);
	if (k < 0) {
		std::printf("skip (no actor)%c", 10);
		return 0;
	}
	auto ds8 = [&](uint16_t off, int v) { o.cpu.write8(o.DS_SEG, off, (uint8_t)v); };
	int failures = 0, runs = 0;
	// the numbers and bits
	const int TYPES[] = {0x19A, 0x17A, 0x179, 0x182, 0x16F, 0x1AA};
	for (int type : TYPES) {
		for (int str : {0, 1, 3, 4, 10, 29, 30, 31, 255}) {
			for (int dex : {0, 1, 3, 4, 28, 30, 200}) {
				for (int intel : {0, 1, 3, 10, 29, 30, 200}) {
					for (int level : {0, 1, 5, 63}) {
						for (int os : {0, 0x40, 0x80, 0xC0}) {
							for (int st : {0, 4}) {
								w.actors.strength[actor] = (uint8_t)str;
								w.actors.dexterity[actor] = (uint8_t)dex;
								w.actors.intelligence[actor] = (uint8_t)intel;
								w.actors.level[actor] = (uint8_t)level;
								w.actors.status[actor] = (uint8_t)st;
								w.objects[k].status = (uint8_t)os;
								w.objects[k].type = (uint16_t)type;
								w.actors.objFrame[actor] = (uint16_t)type;
								ds8((uint16_t)(0x8C4A + actor), str);
								ds8((uint16_t)(0x3316 + actor), dex);
								ds8((uint16_t)(0x3433 + actor), intel);
								ds8((uint16_t)(0x9FAB + actor), st);
								ds8((uint16_t)(0xA0AB + actor), os);
								o.cpu.write8(LEVEL, (uint16_t)actor, (uint8_t)level);
								o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * actor), (uint16_t)type);
								o.setB(0x404BA, 0);
								int og[5];
								const uint32_t FUNCS[5] = {0x2B3D7, 0x2B401, 0x2B448, 0x2B519, 0x2B549};
								for (int f = 0; f < 5; ++f) {
									if (!o.call(FUNCS[f], {(uint16_t)actor})) {
										std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
										return 1;
									}
									og[f] = o.cpu.ax;
								}
								int en[5] = {c.adjustedStrength(actor), c.adjustedDexterity(actor), c.adjustedIntelligence(actor), ActorStats::maxHealth(w, actor), ActorStats::maxMagic(w, actor)};
								bool same = true;
								for (int f = 0; f < 5; ++f)
									same &= en[f] == og[f];
								if (!same && failures < 12)
									std::printf("DIFF type %X str %d dex %d int %d level %d objstatus %02X status %02X: engine %d %d %d %d %d, original %d %d %d %d %d%c", type, str, dex, intel, level, os, st, en[0],
												en[1], en[2], en[3], en[4], og[0], og[1], og[2], og[3], og[4], 10);
								failures += !same;
								++runs;
							}
						}
					}
				}
			}
		}
	}
	// the weapon tables: every object type as the thing 0x120 of the original
	for (int type = 0; type < 0x200; ++type) {
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * 0x120), (uint16_t)type);
		bool ok = o.call(0x2BA04, {0x120});
		int range = o.cpu.ax;
		ok &= o.call(0x2C0D4, {0x120});
		int damage = (int16_t)o.cpu.ax;
		if (!ok) {
			std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
			return 1;
		}
		int eRange = Combat::rangeOf(type), eDamage = Combat::weaponDamageOf(type);
		bool same = range == eRange && (damage == eDamage || (eDamage < 0 && damage <= 0));
		if (!same && failures < 12)
			std::printf("DIFF weapon %X: range %d/%d damage %d/%d (engine/original)%c", type, eRange, range, eDamage, damage, 10);
		failures += !same;
		++runs;
	}
	// the armour table (sub_2B973: the armour value of one thing)
	for (int type = 0; type < 0x200; ++type) {
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * 0x120), (uint16_t)type);
		if (!o.call(0x2B973, {0x120})) {
			std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
			return 1;
		}
		bool same = (int)o.cpu.ax == Combat::armourOf(type);
		if (!same && failures < 12)
			std::printf("DIFF armour %X: %d/%d (engine/original)%c", type, Combat::armourOf(type), (int)o.cpu.ax, 10);
		failures += !same;
		++runs;
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
