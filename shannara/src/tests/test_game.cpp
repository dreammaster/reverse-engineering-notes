// The command chain (Game::command): the order in which the stages are offered the command, the stop at the first non-zero result,
// the restore of the command registers, and the guard against repeating a command from inside a handler.
#include <cstdio>
#include <string>

#include "shannara/game.h"
#include "shannara/exeimage.h"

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

static std::string g_trace;
static int g_stopAt = 0;

static int tracing(Shannara::Game &, int mode) {
	char buf[16];
	snprintf(buf, sizeof buf, "%d ", mode);
	g_trace += buf;
	return mode == g_stopAt ? 7 : 0;
}

static int verbDefault(Shannara::Game &g) {
	g.say("default");
	return 1;
}

static int reenter(Shannara::Game &g, int mode) {
	(void)mode;
	g_trace += "R";
	return g.command(g.verb(), g.dobj(), g.iobj());
}

int main() {
	Shannara::GameState gs;
	Shannara::World tw(gs);
	Shannara::ObjectDat names;
	Shannara::Text text(names, tw);
	Legend::MessageFile messages;
	Shannara::ExeImage exe;
	Shannara::Game game(gs, text, messages, exe);
	Shannara::World &w = game.world();
	const int room = game.currentRoom();
	CHECK(room > 0 && w.type(room) == Shannara::kRoom, "the start room %d", room);

	// give every object the same handler (index 1) that traces; the command is dobj 35 (a prop in the start room) with iobj 48
	int dobj = 35, iobj = 48;
	for (int i = 0; i < w.objectCount(); i++) {
		Shannara::ObjectRecord &o = gs.objects[i];
		size_t off = o.type == 1 ? 0x10 : o.type == 2 ? 0x25 : o.type == 3 ? 0x2C : o.type == 4 ? 0x14 : 0x2D;
		o.raw[off] = 1; o.raw[off + 1] = o.raw[off + 2] = o.raw[off + 3] = 0;
	}
	game.setObjectHandler(1, tracing);
	game.setVerbDefault(5, verbDefault);

	g_stopAt = 0;
	g_trace.clear();
	int r = game.command(5, dobj, iobj);
	CHECK(r == 1 && game.output().size() == 1, "falls through to the verb default (r=%d)", r);
	// 1 (room), [1 leader if different], [1 actor's location if not the room], 2, then 3 4 5 6
	CHECK(g_trace.find("2 ") != std::string::npos && g_trace.substr(g_trace.size() - 8) == "3 4 5 6 ", "stage order: %s", g_trace.c_str());
	CHECK(game.verb() == 0 && game.dobj() == 0 && game.iobj() == 0, "the command registers are restored");

	g_stopAt = 4;
	g_trace.clear();
	game.clearOutput();
	r = game.command(5, dobj, iobj);
	CHECK(r == 7 && g_trace.size() >= 2 && g_trace.substr(g_trace.size() - 4) == "3 4 " && game.output().empty(), "stage 4 stops the command: %s", g_trace.c_str());

	g_stopAt = 0;
	g_trace.clear();
	r = game.command(5, 0, 0);
	CHECK(g_trace.find('3') == std::string::npos && g_trace.find('5') == std::string::npos, "no objects: stages 3-6 skipped: %s", g_trace.c_str());

	// re-entering with the same command is refused after four repeats
	game.setObjectHandler(1, reenter);
	g_trace.clear();
	game.clearOutput();
	r = game.command(5, dobj, iobj);
	CHECK(r == 2 && !game.output().empty() && game.output().back() == "Perhaps now is not the best time", "repeat guard (r=%d, trace %s)", r, g_trace.c_str());

	printf("test_game: %d checks, %d failures\n", g_checks, g_failures);
	return g_failures ? 1 : 0;
}
