// Savage Empire's adjusted_strength (sub_285A0), defence_value (sub_285E0) and max_hit_points (sub_2872A) of GAME.EXE on the 8086 interpreter against the engine's
// Combat::adjustedStrength, adjustedDexterity and ActorStats::maxHealth, for every strength, dexterity and level in steps and every combination of the status bits that count (skipped without the game).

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
	BorlandRandom rng(1);
	::Ultima6::Ultima6::TextWindow scroll(22, 14, 17, 10);
	Combat c(w, rng, scroll);
	const int actor = 1;
	int k = w.actorObject(actor);
	// the level array is far: dword_4494C
	o.setW(0x4494C, 0);
	o.setW(0x4494E, 0x5000);
	int failures = 0, runs = 0;
	auto ds = [&](uint16_t off, int v) { o.cpu.write8(OriginalSe::DS_SEG, off, (uint8_t)v); };
	for (int str : {0, 1, 2, 3, 4, 10, 25, 29, 30, 31, 100, 255}) {
		for (int dex : {0, 1, 3, 4, 15, 28, 30, 200}) {
			for (int level : {0, 1, 5, 30, 63}) {
				for (int objstatus : {0x00, 0x40, 0x80, 0xC0}) {
					for (int status : {0x00, 0x04}) {
						ds((uint16_t)(0x53E8 + actor), str);
						ds((uint16_t)(0x4606 + actor), dex);
						ds((uint16_t)(0x329C + actor), objstatus);
						ds((uint16_t)(0x6CF0 + actor), status);
						o.cpu.write8(0x5000, (uint16_t)actor, (uint8_t)level);
						w.actors.strength[actor] = (uint8_t)str;
						w.actors.dexterity[actor] = (uint8_t)dex;
						w.actors.level[actor] = (uint8_t)level;
						w.actors.status[actor] = (uint8_t)status;
						w.objects[k].status = (uint8_t)objstatus;
						int og[3];
						bool ok = true;
						const uint32_t FUNCS[3] = {0x285A0, 0x285E0, 0x2872A};
						for (int f = 0; f < 3; ++f) {
							ok &= o.call(FUNCS[f], {(uint16_t)actor});
							og[f] = o.cpu.ax;
						}
						if (!ok) {
							std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
							return 1;
						}
						int en[3] = {c.adjustedStrength(actor), c.adjustedDexterity(actor), ActorStats::maxHealth(w, actor)};
						bool same = en[0] == og[0] && en[1] == og[1] && en[2] == og[2];
						if (!same && failures < 10)
							std::printf("DIFF str %d dex %d level %d objstatus %02X status %02X: engine %d %d %d, original %d %d %d%c", str, dex, level, objstatus, status, en[0], en[1], en[2], og[0], og[1], og[2], 10);
						failures += !same;
						++runs;
					}
				}
			}
		}
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
