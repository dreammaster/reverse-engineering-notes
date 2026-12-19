// Differential test of the C++11 object model and print_obj against the C++17 reader in ../port/src (itself verified against the original's machine code by
// world_fuzz.py / text_fuzz.py). Not part of ctest: needs the original executable.   diff_port <SHANNARA.EXE> <OBJECT.DAT> <seed> <operations>
#include <cstdio>
#include <cstdlib>

#include "common/files.h"
#include "shannara/text.h"
#include "../port/src/text.h"   // namespace shannara (C++17)

static unsigned g_rng;
static unsigned rnd(unsigned n) { g_rng = g_rng * 1664525u + 1013904223u; return (g_rng >> 8) % n; }

int main(int argc, char **argv) {
	if (argc < 5) {
		printf("usage: diff_port SHANNARA.EXE OBJECT.DAT seed ops\n");
		return 2;
	}
	g_rng = (unsigned)atoi(argv[3]);
	int ops = atoi(argv[4]);
	shannara::LeExe exe(shannara::readFile(argv[1]));
	shannara::SaveState ref = shannara::SaveState::initial(exe);
	shannara::World rw(exe, ref);
	shannara::ObjectDat rnames(shannara::readFile(argv[2]));
	shannara::Text rt(exe, rnames, rw);

	Shannara::GameState gs;
	Shannara::World w(gs);
	Common::Bytes od;
	od.assign(0, 0);
	{
		std::vector<uint8_t> b = shannara::readFile(argv[2]);
		od.assign(b.begin(), b.end());
	}
	Shannara::ObjectDat names;
	names.load(od);
	Shannara::Text t(names, w);

	int bad = 0;
	for (int i = 0; i < ops && bad < 10; i++) {
		int obj = 1 + rnd(744), a = 1 + rnd(744), k = rnd(10);
		switch (k) {
		case 0: case 1: {
			int slot = rnd(3);
			w.move(obj, a, slot);
			rw.move(obj, a, slot);
			break;
		}
		case 2: {
			int at = 1 + rnd(30);
			w.setAttr(obj, at);
			rw.setAttr(obj, at);
			break;
		}
		case 3: {
			int at = 1 + rnd(30);
			w.clearAttr(obj, at);
			rw.clearAttr(obj, at);
			break;
		}
		case 4: {
			int n = 1 + rnd(800);
			bool v = rnd(2);
			gs.setFlag(n, v);
			rw.setFlag(n, v);
			break;
		}
		default: {
			static const char *const verbs[] = {"take", "go", "are", "want to go", "carry", "push", "watch", "try", "have", "fly"};
			uint32 flags = rnd(256);
			const char *verb = verbs[rnd(10)];
			std::string o1, o2, p1, p2;
			bool r1 = t.printObj(flags, obj, verb, o1, &p1);
			bool r2 = rt.printObj(flags, obj, verb, o2, &p2);
			if (r1 != r2 || o1 != o2 || p1 != p2) {
				printf("print_obj mismatch op %d obj %d flags %x\n", i, obj, flags);
				bad++;
			}
		}
		}
		// state compare every 50 operations
		if (i % 50 == 0) {
			Common::Bytes s1 = gs.save();
			shannara::Bytes s2 = ref.save();
			if (s1.size() != s2.size() || memcmp(&s1[0], &s2[0], s1.size())) {
				printf("state mismatch at op %d\n", i);
				bad++;
			}
		}
	}
	printf("diff_port: %d operations, %d mismatches\n", ops, bad);
	return bad ? 1 : 0;
}
