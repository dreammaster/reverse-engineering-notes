// A shot as it is seen, in all three games: the arrow (or the gun's bolt) flies over the map while the attack is made (the frames of fly_missile; test_u6_original_flight checks them
// against the originals' own).
#include "engine/framebuffer.h"
#include "ultima6/session.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, what, name); ++failures; } } while (0)

// the weapon is readied, its ammunition carried; the Avatar stands on open ground and shoots three squares to the east
static void shoot(const char *name, GameId game, const char *dir, int weaponType, int ammoType, int noise) {
	World *wp = new World; // (too big for the stack)
	World &w = *wp;
	w.game = game;
	if (!w.load(dir)) {
		std::printf("skip %s (no game data)\n", name);
		delete wp;
		return;
	}
	w.objects.reserve(w.objects.size() + 256);
	Game g(w);
	const int avatar = w.actors.partyRoster[0];
	std::vector<int> held;
	w.inventory(avatar, held, false);
	for (int i : held)
		if (w.objects[i].location() == ObjRecord::READIED)
			w.objects[i].status = (uint8_t)((w.objects[i].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
	const int weapon = w.addToInventory(avatar, weaponType, 0, 1);
	w.objects[weapon].status = (uint8_t)((w.objects[weapon].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
	const int ammo = w.addToInventory(avatar, ammoType, 0, 10);
	w.objects[ammo].quantity = 10;
	if (game != GameId::Ultima6) { // a clear row of the surface to shoot along
		const int px = g.x, py = g.y;
		bool found = false;
		for (int dy = -40; dy <= 40 && !found; ++dy)
			for (int dx = -40; dx <= 40 && !found; ++dx) {
				const int x0 = px + dx, y0 = py + dy;
				std::vector<std::pair<int, int>> path;
				bool open = w.boltPath(0, x0, y0, x0 + 4, y0, 8, path);
				for (int i = 0; i <= 4 && open; ++i) {
					std::vector<int> here;
					w.objectsAt(x0 + i, y0, 0, here);
					open = here.empty() && !(w.flags.flags1[w.map.tile(0, x0 + i, y0) & 0x7FF] & 2);
				}
				if (!open)
					continue;
				found = true;
				for (int m = 1; m < w.actors.partySize; ++m)
					w.moveObject(w.actorObject(w.actors.partyRoster[m]), x0 - 20, y0 - 20, 0);
				w.moveObject(w.actorObject(avatar), x0, y0, 0);
				g.x = x0;
				g.y = y0;
				g.z = 0;
			}
		CHECK(found, "an open row");
	}

	static Framebuffer base, shot;
	g.render(base);
	std::vector<int> at;
	int frames = 0;
	g.animationFrame = [&]() {
		g.render(shot);
		int right = -1; // the furthest thing that differs in the Avatar's row, east of him
		for (int y = 82; y < 94; ++y)
			for (int x = 104; x < 168; ++x)
				if (shot.pixels()[y * Framebuffer::WIDTH + x] != base.pixels()[y * Framebuffer::WIDTH + x])
					right = std::max(right, x);
		at.push_back(right);
		if (const char *out = std::getenv("SHOTS"))
			shot.savePng((std::string(out) + name + std::to_string(frames) + ".png").c_str(), 1);
		++frames;
	};
	std::vector<int> sounds;
	g.sound = [&](int effect, int) { sounds.push_back(effect); };
	g.handleKey('A');
	for (int i = 0; i < 3; ++i)
		g.handleKey(KEY_RIGHT);
	g.handleKey(KEY_ENTER);
	// three squares: Ultima VI and Savage Empire show an arrow every few pixels, Martian Dreams at every one
	CHECK(frames >= (game == GameId::MartianDreams ? 40 : 7), "the shot is shown on its way");
	int risen = 0;
	for (size_t i = 1; i < at.size(); ++i)
		risen += at[i] > at[i - 1];
	CHECK(risen >= 4, "it goes east from frame to frame");
	CHECK(w.quantityOf(w.objects[ammo]) == 9, "one of the ammunition is spent");
	if (noise >= 0)
		CHECK(std::find(sounds.begin(), sounds.end(), noise) != sounds.end(), "the sound of the shot");
	if (failures)
		for (const std::string &l : g.log)
			std::printf("  log: %s\n", l.c_str());
	std::printf("%s: %d frames\n", name, frames);
	delete wp;
}

int main() {
	shoot("u6", GameId::Ultima6, "u6/game", 0x29, 0x37, -1);
	shoot("md", GameId::MartianDreams, "md/game/MARTIAN", 0x2F, 0x3F, 6); // (ds:0CB6)
	shoot("se", GameId::SavageEmpire, "se/game/SAVAGE", 0x1F, 0x2D, 2); // (cs:1F01)
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
