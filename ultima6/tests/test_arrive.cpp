// Arriving on a level (sub_185BE): the whole party is put on the square and the followers then take their places round the leader (followers_take_places five times), each
// with its moves again (skipped when the game data is absent).

#include "ultima6/session.h"

#include <cstdio>
#include <set>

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

int main() {
	World w;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)\n");
		return 0;
	}
	Game g(w);
	w.actors.partySize = w.actors.partySize < 4 ? 4 : w.actors.partySize;
	int members = w.actors.partySize;
	g.changeLevelForTest(300, 310, 0);
	std::set<std::pair<int, int>> squares;
	int near = 0, followers = 0;
	int lk = w.actorObject(w.actors.partyRoster[0]);
	for (int i = 0; i < members; ++i) {
		int actor = w.actors.partyRoster[i];
		int k = w.actorObject(actor);
		if (k < 0)
			continue;
		squares.insert({w.objects[k].x, w.objects[k].y});
		CHECK(w.actors.moves[actor] == w.actors.dexterity[actor]);
		if (i > 0 && w.actors.worktype[actor] == 1) {
			++followers;
			near += std::abs((int)w.objects[k].x - w.objects[lk].x) <= 4 && std::abs((int)w.objects[k].y - w.objects[lk].y) <= 4;
		}
	}
	std::printf("%d members on %d squares, %d followers near\n", members, (int)squares.size(), near);
	CHECK(followers == 0 || (squares.size() > 1 && near == followers));
	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
