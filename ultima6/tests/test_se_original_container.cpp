// Savage Empire's container_takes_item (sub_2E693) of GAME.EXE on the 8086 interpreter against the engine's Game::dropRecipient (its Savage Empire branch), for every container type of the
// game's table, a list of item types, empty and full containers, shut and open (skipped without the game).

#include "original_code.h"
#include "ultima6/session.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::Game;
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
	Game g(w);
	int children = 0, firstType = 0;
	o.stub(0x1B5A6, 2, [&](Cpu8086 &c) { c.ax = (uint16_t)children; });          // container_count
	o.stub(0x1AD09, 2, [&](Cpu8086 &c) { c.ax = children ? 0x122 : 0xFFFF; });   // container_first: the object 0x122 or none
	(void)firstType;
	const int CONTAINERS[] = {0x3B, 0x3C, 0x102, 0xB5, 0xBC, 0xB7, 0xB6, 0xB8, 0x61, 0xF9, 0x62, 0x10};
	const int ITEMS[] = {0x36, 0x37, 0x38, 0x5D, 0x6C, 0x6D, 0x7B, 0x81, 0x82, 0xCC, 0x0A, 0x40, 0x3B, 0x61, 0x102, 0xBC, 0x1A};
	int failures = 0, runs = 0;
	auto make = [&](int type, int frame, int parent) {
		World::Obj ob;
		ob.status = 0;
		ob.x = 500;
		ob.y = 500;
		ob.z = 0;
		ob.type = (uint16_t)type;
		ob.frame = (uint8_t)frame;
		ob.quantity = 1;
		ob.quality = 0;
		ob.actor = -1;
		ob.parent = parent;
		if (parent >= 0) {
			ob.status = ObjRecord::IN_CONTAINER;
			ob.x = ob.y = 0;
		}
		w.objects.push_back(ob);
		int i = (int)w.objects.size() - 1;
		if (parent < 0)
			w.addToMap(i);
		return i;
	};
	for (int ct : CONTAINERS) {
		for (int frame : {0, 1}) {
			for (int it : ITEMS) {
				for (int mode : {0, 1, 2, 3}) { // empty; one thing of the item's type in it; one of another type; sixteen things
					int cont = make(ct, frame, -1), item = make(it, 0, -1);
					int n = mode == 0 ? 0 : mode == 3 ? 16 : 1;
					int kidType = mode == 1 ? it : 0x1A;
					for (int j = 0; j < n; ++j)
						make(j == 0 ? kidType : 0x1A, 0, cont);
					children = n;
					// the original: the object indexes 0x121 (the container), 0x120 (the item), 0x122 (its first thing)
					o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * 0x121), (uint16_t)(ct | (frame << 10)));
					o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * 0x120), (uint16_t)it);
					o.cpu.write16(OriginalSe::DS_SEG, (uint16_t)(0x9CFA + 2 * 0x122), (uint16_t)kidType);
					bool ok = o.call(0x2E693, {0x120, 0x121});
					if (!ok) {
						std::printf("the original stopped: %s%c", o.cpu.error() ? o.cpu.error() : "?", 10);
						return 1;
					}
					bool original = o.cpu.ax != 0, engine = g.takesItem(cont, item);
					if (original != engine && failures < 10)
						std::printf("DIFF container %X frame %d item %X mode %d: engine %d, original %d%c", ct, frame, it, mode, engine, original, 10);
					failures += original != engine;
					++runs;
				}
			}
		}
	}
	std::printf("%d runs, %d differences%c", runs, failures, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
