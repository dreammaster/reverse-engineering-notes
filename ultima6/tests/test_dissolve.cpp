// redraw_screen's dissolve (word_40298): the map's new picture comes in pixel by pixel. A red moon gate takes the party away (out, then in at the far side) and the telescope's view goes
// out and comes back.
#include "engine/backend.h"
#include "engine/framebuffer.h"
#include "ultima6/session.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

static std::vector<uint8_t> view(const Framebuffer &f) {
	std::vector<uint8_t> v;
	for (int y = 8; y < 168; ++y)
		v.insert(v.end(), f.pixels() + y * Framebuffer::WIDTH + 8, f.pixels() + y * Framebuffer::WIDTH + 168);
	return v;
}

static int differ(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b) {
	int n = 0;
	for (size_t i = 0; i < a.size(); ++i)
		n += a[i] != b[i];
	return n;
}

int main() {
	World *wp = new World;
	World &w = *wp;
	if (!w.load("u6/game")) {
		std::printf("skip u6 (no game data)\n");
		return 0;
	}
	Game g(w);
	static Framebuffer fb;
	g.render(fb);
	const std::vector<uint8_t> before = view(fb);
	std::vector<std::vector<uint8_t>> frames;
	g.animationFrame = [&]() {
		g.render(fb);
		frames.push_back(view(fb));
		if (const char *out = std::getenv("SHOTS"))
			if (frames.size() == 16 || frames.size() == 48)
				fb.savePng((std::string(out) + "/dissolve" + std::to_string(frames.size()) + ".png").c_str(), 2);
	};
	g.gateTravel(899, 499, 0);
	// the members walk into the gate and dissolve one by one, then the far side shows without them and the party dissolves in
	CHECK(frames.size() > 66, "out, the far side empty, in");
	if (frames.size() > 66) {
		const size_t n = frames.size();
		const std::vector<uint8_t> &gone = frames[n - 34], &far = frames[n - 33], &there = frames[n - 1];
		CHECK(differ(before, gone) > 0 && differ(before, gone) < 3000, "the party has gone, the place stays");
		CHECK(differ(gone, far) > 5000, "another place");
		CHECK(differ(far, there) > 0 && differ(far, there) < 3000, "the party comes in");
		const int half = differ(frames[16], before), whole = differ(frames[32], before);
		CHECK(half > 0 && half < whole, "pixel by pixel");
	}
	std::printf("gate: %zu frames\n", frames.size());
	const int k = w.addToInventory(w.actors.partyRoster[0], 0x9A, 0, 1);
	(void)k;
	frames.clear();
	g.render(fb);
	const std::vector<uint8_t> home = view(fb);
	World::Obj o = w.objects[w.actorObject(w.actors.partyRoster[0])];
	o.status = 0;
	o.actor = -1;
	o.parent = -1;
	o.type = 0x9A;
	o.frame = 0;
	o.quantity = 1;
	o.x = (uint16_t)(g.x + 1);
	o.y = (uint16_t)g.y;
	o.z = (uint8_t)g.z;
	w.objects.push_back(o);
	w.addToMap((int)w.objects.size() - 1);
	g.useObjectForTest((int)w.objects.size() - 1);
	g.handleKey(KEY_RIGHT);
	CHECK(frames.size() > 64 && differ(frames[40], home) > 5000, "the view flies out");
	g.render(fb);
	CHECK(differ(view(fb), home) < 3000, "and is back without a key");
	std::printf("telescope: %zu frames\n", frames.size());
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
