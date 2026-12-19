// Savegame format and the object model: the initial state saves to 32,668 bytes and loads back; the shipped HELP.DAT (legacy size) loads and saves back byte for byte;
// the containment tree of the initial state is consistent. SHANNARA_DATA=<game folder> for HELP.DAT (skipped for that part without it).
#include <cstdio>
#include <cstdlib>

#include "common/files.h"
#include "shannara/world.h"

static int g_failures = 0, g_checks = 0;
#define CHECK(cond, ...)                                  \
	do {                                                  \
		g_checks++;                                       \
		if (!(cond)) {                                    \
			g_failures++;                                 \
			printf("FAIL %s:%d: ", __FILE__, __LINE__);   \
			printf(__VA_ARGS__);                          \
			printf("\n");                                 \
		}                                                 \
	} while (0)

int main() {
	Shannara::GameState gs;
	Shannara::World w(gs);
	CHECK(w.objectCount() == 744, "744 objects");

	Common::Bytes full = gs.save();
	CHECK(full.size() == Shannara::GameState::kFullSize, "save size %u", (unsigned)full.size());
	Shannara::GameState gs2;
	CHECK(gs2.load(full) && gs2.save() == full, "round trip of the initial state");
	CHECK(gs.save(true).size() == Shannara::GameState::kLegacySize, "legacy size");

	// tree: every object that has a location is on its parent's child list (found by walking the list) exactly once
	int checked = 0;
	for (int o = 1; o <= w.objectCount(); o++) {
		int parent = w.location(o);
		if (!parent)
			continue;
		int n = 0;
		for (int c = w.listHead(parent, w.slot(o)), guard = 0; c && guard < 5000; c = w.nextSibling(c), guard++)
			n += c == o;
		CHECK(n == 1, "object %d is %d times on the child list of %d", o, n, parent);
		checked++;
	}
	printf("%d located objects, all linked\n", checked);

	// move: unlink + push on the new parent's list, and back
	int obj = 0, from = 0;
	for (int o = 1; o <= w.objectCount() && !obj; o++)
		if (w.type(o) == Shannara::kItem && w.location(o)) {
			obj = o;
			from = w.location(o);
		}
	int fromSlot = w.slot(obj);
	int to = from == 1 ? 2 : 1;
	w.move(obj, to, 0);
	CHECK(w.location(obj) == to && w.listHead(to, 0) == obj, "move head");
	w.move(obj, from, fromSlot);
	CHECK(w.location(obj) == from, "move back");

	// flags
	gs.setFlag(22, true);
	CHECK(gs.flag(22) && !gs.flag(21) && !gs.flag(0) && !gs.flag(801), "flags");
	gs.setFlag(22, false);
	CHECK(!gs.flag(22), "flag cleared");

	const char *dir = getenv("SHANNARA_DATA");
	Common::GameFiles files;
	Common::Bytes help;
	if (dir && files.setFolder(dir) && files.load("HELP.DAT", help)) {
		Shannara::GameState hs;
		CHECK(help.size() == Shannara::GameState::kLegacySize && hs.load(help), "HELP.DAT loads");
		CHECK(hs.save(true) == help, "HELP.DAT saves back byte for byte");
		CHECK(hs.currentRoom() == 88 && hs.score() == 0, "HELP.DAT starts in room 88: %d", hs.currentRoom());
	} else {
		printf("HELP.DAT skipped\n");
	}
	printf("test_state: %d checks, %d failures\n", g_checks, g_failures);
	return g_failures ? 1 : 0;
}
