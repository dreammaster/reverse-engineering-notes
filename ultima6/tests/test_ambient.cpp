// The background sounds of Ultima VI's idle loop (sub_3725B, sub_37345): a clock ticks, strikes the hour, and only the nearest noisy thing is heard at a redraw.
#include "engine/sfx.h"
#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>
#include <vector>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

int main() {
	World *wp = new World;
	World &w = *wp;
	if (!w.load("u6/game")) {
		std::printf("skip u6 (no game data)\n");
		return 0;
	}
	Game g(w);
	std::vector<std::pair<int, int>> heard;
	g.sound = [&](int effect, int param) { heard.push_back({effect, param}); };
	// the things that make noise round the start are taken away
	for (World::Obj &o : w.objects)
		for (int t : {0x9F, 0xEA, 0xEC, 0xA4, 0xC9, 0x11F, 0x130, 0x13D, 0x13F, 0x188})
			if (o.type == t)
				o.deleted = true;
	auto listen = [&](int redraws) {
		heard.clear();
		for (int i = 0; i < redraws; ++i)
			g.animate();
	};
	auto count = [&](int effect) {
		return (int)std::count_if(heard.begin(), heard.end(), [&](const std::pair<int, int> &h) { return h.first == effect; });
	};
	listen(32);
	CHECK(heard.empty(), "a quiet place");
	auto put = [&](int type, int dx) {
		World::Obj o;
		o.status = 0;
		o.x = (uint16_t)(g.x + dx);
		o.y = (uint16_t)g.y;
		o.z = (uint8_t)g.z;
		o.type = (uint16_t)type;
		o.frame = 0;
		o.quantity = o.quality = 0;
		o.actor = -1;
		o.parent = -1;
		w.objects.push_back(o);
		return (int)w.objects.size() - 1;
	};
	const int clock = put(0x9F, 4);
	listen(32);
	CHECK(count(Sfx::AMBIENT_TICK) == 2 && count(Sfx::AMBIENT_TOCK) == 2, "a tick and a tock in sixteen redraws");
	CHECK(!heard.empty() && heard[0].second == 4, "heard at its distance");

	// the hour strikes: as many strokes as the hour
	g.gameClock.hour = 2;
	g.gameClock.minute = 59;
	g.advanceTimeForTest(1);
	listen(64);
	CHECK(count(Sfx::AMBIENT_CHIME) == 3, "three strokes at three o'clock");

	// a fountain nearer than the clock is heard at every redraw and drowns it
	const int fountain = put(0xEA, 1);
	listen(16);
	CHECK(count(Sfx::AMBIENT_FOUNTAIN) == 16 && count(Sfx::AMBIENT_TICK) == 0, "one sound a redraw, the nearest first");
	w.objects[fountain].deleted = true;
	w.objects[clock].deleted = true;
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
