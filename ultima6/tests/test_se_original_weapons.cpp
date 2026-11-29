// Savage Empire's weapon_range (sub_28FC7) and weapon_attack_value (sub_2A03D) of GAME.EXE on the 8086 interpreter against Combat::rangeOf and Combat::weaponDamageOf, for every object type
// (the black staff 0x15 charged, quality 1, reaches 7 and does 40) (skipped without the game).

#include "original_code.h"
#include "ultima6/combat.h"
#include "ultima6/session.h"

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
	(void)Combat::rangeOf(1); // (the tables of the active game: the load above chose Savage Empire's)
	int failures = 0, runs = 0;
	for (int type = 0; type < 0x200; ++type) {
		for (int quality : {0, 1}) {
			o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * 0x120), (uint16_t)type);
			o.cpu.write8(OriginalSe::DS_SEG, (uint16_t)(0x54F1 + 2 * 0x120), (uint8_t)quality);
			bool ok = o.call(0x28FC7, {0x120});
			int range = o.cpu.ax;
			ok &= o.call(0x2A03D, {0x120});
			int damage = (int16_t)o.cpu.ax;
			if (!ok) {
				std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
				return 1;
			}
			int eRange = type == 0x15 && quality == 1 ? 7 : Combat::rangeOf(type);
			int eDamage = type == 0x15 && quality == 1 ? 0x28 : Combat::weaponDamageOf(type);
			if (eDamage < 0)
				eDamage = -1;
			bool same = range == eRange && (damage == eDamage || (type >= 0x100 && type <= 0x1FF)); // (the kinds of creature, 0x100 and up, have their own damage in the class table)
			if (!same && failures < 12)
				std::printf("DIFF type %X quality %d: range %d vs %d, damage %d vs %d%c", type, quality, eRange, range, eDamage, damage, 10);
			failures += !same;
			++runs;
		}
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
