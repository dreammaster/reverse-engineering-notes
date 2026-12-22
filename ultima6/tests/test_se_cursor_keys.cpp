// The keys of the cursor of Look in Savage Empire and Martian Dreams, as the running originals answer them (sub_17811): the command's own key and Enter choose, a digit chooses that party member,
// Escape and the space bar take the cross away so that every other key gives up with "what?", any other key gives up too, and Enter at the prompt is "what?" (skipped without the game data).

#include "ultima6/session.h"

#include <cstdio>
#include <string>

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

static std::string text(const Game &g) {
	std::string s;
	for (const std::string &l : g.log)
		s += l;
	return s;
}

static std::string run(Game &g, std::initializer_list<int> keys) {
	g.log.clear();
	for (int k : keys)
		g.handleKey(k);
	return text(g);
}

static bool has(const std::string &s, const char *t) {
	return s.find(t) != std::string::npos;
}

int main() {
	for (GameId id : {GameId::SavageEmpire, GameId::MartianDreams}) {
		static World w;
		w = World();
		w.game = id;
		if (!w.load(id == GameId::SavageEmpire ? "se/game/SAVAGE" : "md/game/MARTIAN")) {
			std::printf("skip (no game data)\n");
			return 0;
		}
		auto play = [&](std::initializer_list<int> keys) {
			Game g(w);
			return run(g, keys);
		};
		CHECK(has(play({'l', 'l'}), "You see"));
		CHECK(has(play({'l', 'x'}), "what?"));
		CHECK(has(play({'l', KEY_ENTER}), "You see"));
		if (w.actors.partySize >= 2)
			CHECK(has(play({'l', '2'}), "You see"));
		else
			CHECK(has(play({'l', '2'}), "what?"));
		CHECK(has(play({'l', KEY_ESC, KEY_ENTER}), "what?"));
		CHECK(has(play({'l', KEY_SPACE, 'l'}), "what?"));
		CHECK(!has(play({'l', KEY_ESC}), "what?"));
		CHECK(has(play({KEY_ENTER}), "what?"));
		CHECK(has(play({'+'}), "what?"));
		CHECK(has(play({'9'}), "what?"));
	}
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
