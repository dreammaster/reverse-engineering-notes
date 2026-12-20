// The whole original game on the emulated PC (ultima6/dos_front_end: DosOriginalGame): the front end makes a character, starts GAME.EXE, GAME.EXE runs the game from the saved game the front
// end wrote and answers the keys. The three games. Skipped without them.

#include "files/data_file.h"
#include "ultima6/dos_front_end.h"
#include "ultima6/session.h"
#include "ultima6/world.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace Ultima6;
using ::Ultima6::Ultima6::DosOriginalGame;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::World;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

struct Player {
	DosOriginalGame &g;
	void run(unsigned ms) {
		for (unsigned t = 0; t < ms; t += 100)
			g.tick(100);
	}
	void press(int key, unsigned wait = 3000) {
		g.handleKey(key);
		run(wait);
	}
	void type(const char *s, unsigned wait = 1000) {
		for (; *s; ++s)
			press((unsigned char)*s, wait);
	}
	bool opened(const char *name) {
		return std::find(g.machine().openLog.begin(), g.machine().openLog.end(), name) != g.machine().openLog.end();
	}
	int lit() {
		Framebuffer f;
		g.render(f);
		int n = 0;
		for (int i = 0; i < 64000; ++i)
			n += f.pixels()[i] != 0;
		return n;
	}
	bool changed(int key, unsigned wait = 4000) {
		Framebuffer a, b;
		g.render(a);
		press(key, wait);
		g.render(b);
		return std::memcmp(a.pixels(), b.pixels(), 64000) != 0;
	}
};

static std::string freshDir(const char *name) {
	return std::string("build/") + name; // (it does not exist: no saved game yet)
}

int main() {
	Bytes probe;
	if (!readFile("u6/game/GAME.EXE", probe) || !readFile("se/game/SAVAGE/GAME.EXE", probe) || !readFile("md/game/MARTIAN/GAME.EXE", probe)) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}

	{ // Ultima VI: the gypsy's questions, the opening scene, then the throne room of Lord British
		static DosOriginalGame g("u6/game", freshDir("orig_u6_none"));
		CHECK(g.ok());
		g.machine().setUnixTime(1000000000);
		Player p{g};
		p.run(9000);
		p.press(KEY_ESC, 5000);
		p.press(KEY_ESC, 5000);
		p.press(KEY_ESC, 6000);
		p.press(KEY_DOWN, 1500);
		p.press(KEY_ENTER, 3000);
		p.type("Paul", 400);
		p.press(KEY_ENTER, 3000);
		p.press('m', 3000);
		p.press('c', 4000);
		for (int i = 0; i < 16; ++i)
			p.press('A', 8000);
		for (int i = 0; i < 45; ++i)
			p.press(KEY_SPACE, 8000);
		CHECK(g.error().empty() && !g.finished());
		CHECK(p.opened("U6.1") && p.opened("SAVEGAME/OBJBLKBC")); // GAME.EXE has the game
		CHECK(g.machine().videoMode() == 0x13);
		CHECK(p.lit() > 30000);
		CHECK(p.changed(KEY_RIGHT));
		// the game saves itself (control-S, "Save game?", yes); the saved game is a whole one that the port's engine loads, with the character that was made and the party in the throne room
		p.press(19, 3000);
		p.press('y', 8000);
		g.writeSaves("build/orig_u6_save");
		static World w;
		w.game = GameId::Ultima6;
		CHECK(w.load("u6/game", nullptr, "build/orig_u6_save"));
		CHECK(std::string((const char *)w.actors.partyNames[0]) == "Paul");
		CHECK(w.actors.partySize == 4);
		{ // the edge of the map window (the ragged frame, tiles 0x1B0-0x1B7) is the same pixels as the original's; its corner has the mouse arrow
			Game game(w);
			Framebuffer mine, theirs;
			game.render(mine);
			g.render(theirs);
			int different = 0;
			for (int y = 8; y < 168; ++y)
				for (int x = 8; x < 168; ++x) {
					bool ring = x < 16 || y < 16 || x >= 160 || y >= 160;
					if (ring && !(x < 24 && y < 24) && mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x])
						++different;
				}
			CHECK(different == 0);
			// Lord British on his throne (actor 5): the squares of the throne are the same pixels, which they only are when the things are put in the original's order (he is drawn over the throne
			// that spills into his square from the squares beside and below it)
			const auto &av = w.objects[w.actorObject(w.actors.partyRoster[0])];
			const auto &lb = w.objects[w.actorObject(5)];
			const int cx = lb.x - (av.x - 5), cy = lb.y - (av.y - 5);
			CHECK(cx >= 1 && cx < 10 && cy >= 1 && cy < 10);
			int throne = 0;
			for (int y = 8 + (cy - 1) * 16; y < 8 + (cy + 1) * 16; ++y)
				for (int x = 8 + cx * 16; x < 8 + (cx + 2) * 16; ++x)
					throne += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(throne == 0);
			// the party panel (the sky with the sun and the moons, the party list: the tiles, the names, the hit points) is the original's pixels
			int panel = 0;
			for (int y = 6; y < 104; ++y)
				for (int x = 168; x < 312; ++x)
					panel += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(panel == 0);
		}
		{ // the throne room of Lord British: 307, 352
			const auto &av = w.objects[w.actorObject(w.actors.partyRoster[0])];
			CHECK(av.x >= 306 && av.x <= 308 && av.y == 352 && av.z == 0); // (one step to the right was taken)
		}
		CHECK(w.actors.hp[w.actors.partyRoster[0]] > 0);
		// the people stand on top of what lies on their squares (the carpet), as in the original's screen: the last of a square's things is drawn last
		for (int m = 0; m < w.actors.partySize; ++m) {
			const auto &o = w.objects[w.actorObject(w.actors.partyRoster[m])];
			std::vector<int> here;
			w.objectsAt(o.x, o.y, o.z, here);
			CHECK(!here.empty() && w.objects[here.back()].actor >= 0);
		}
	}

	{ // Savage Empire: Intanya's questions, Journey Onward, the question about the manual that GAME.EXE asks
		static DosOriginalGame g("se/game/SAVAGE", freshDir("orig_se_none"));
		CHECK(g.ok());
		g.machine().setUnixTime(1000000000);
		Player p{g};
		p.run(1500);
		for (int i = 0; i < 10; ++i)
			p.press(KEY_ESC);
		p.press('c');
		for (int i = 0; i < 4; ++i)
			p.press(KEY_SPACE);
		p.run(8000);
		p.type("Tesla");
		p.press(KEY_ENTER);
		for (int i = 0; i < 25; ++i)
			p.press('a');
		p.run(15000);
		p.press('j', 10000);
		CHECK(g.error().empty() && !g.finished());
		CHECK(p.opened("SAVEGAME/OBJBLKCB") && p.opened("SYSTEM.LZC"));
		CHECK(p.lit() > 30000);
		// Intanya's last question (the manual), then the shaman's reply and the hut
		p.run(10000);
		for (int i = 0; i < 4; ++i)
			p.press(KEY_SPACE, 5000);
		p.run(3000);
		for (const char *c = "Clashes"; *c; ++c)
			p.press((unsigned char)*c, 1500);
		p.press(KEY_ENTER, 8000);
		for (int i = 0; i < 6; ++i)
			p.press(KEY_ENTER, 6000);
		{ // a poisoned member and a hurt one (the colours of the hit points, `sub_1E13A`): poked into the data segment of GAME.EXE (ds 0x3FA6, the roster at 4EDA, the status at 6CF0, the hit points at 6DF4)
			auto &cpu = g.machine().cpu();
			const int r0 = cpu.read8(0x3FA6, 0x4EDA), r1 = cpu.read8(0x3FA6, 0x4EDB);
			cpu.write8(0x3FA6, 0x6CF0 + r0, cpu.read8(0x3FA6, 0x6CF0 + r0) | 8);
			cpu.write8(0x3FA6, 0x6DF4 + r1, 5);
			p.press(KEY_SPACE, 3000);
		}
		p.press(19, 3000); // the game saves itself here too
		p.press('y', 8000);
		g.writeSaves("build/orig_se_save");
		static World w;
		w.game = GameId::SavageEmpire;
		CHECK(w.load("se/game/SAVAGE", nullptr, "build/orig_se_save"));
		CHECK(std::string((const char *)w.actors.partyNames[0]) == "Tesla");
		{ // the strip across the top (draw_sky: the tiles of the sky with the sun, the frame's pieces and the icons) is the original's pixels (the mouse arrow is in the corner)
			Game game(w);
			Framebuffer mine, theirs;
			game.render(mine);
			g.render(theirs);
			int different = 0;
			for (int y = 0; y < 16; ++y)
				for (int x = 0; x < 176; ++x)
					if (!(x < 24 && y < 24) && mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x])
						++different;
			CHECK(different == 0);
			// the party list (the pictures, the names, the hit points) in the panel
			int panel = 0;
			for (int y = 8; y < 104; ++y)
				for (int x = 184; x < 312; ++x)
					panel += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(panel == 0);
			// the frame's pieces between the list and the message window (the window's text is the game's own history, not comparable here; its place and prompt were compared by hand)
			int message = 0;
			for (int y = 112; y < 128; ++y)
				for (int x = 184; x < 312; ++x)
					message += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(message == 0);
			// the stats page (sub_1E384): the backdrop of the place behind the face, the numbers and the buttons (the mouse arrow of the click is left out; the port's message lines below y 112 are
			// not the original's yet)
			g.handleKey(KEY_MOUSE_LEFT, 260, 14);
			p.run(3000);
			Framebuffer stats;
			g.render(stats);
			game.handleKey(0x5000 + 0x100);
			Framebuffer minePage;
			game.render(minePage);
			int page = 0;
			for (int y = 6; y < 112; ++y)
				for (int x = 184; x < 312; ++x)
					if (!(x >= 252 && x < 276 && y >= 8 && y < 32))
						page += minePage.pixels()[y * 320 + x] != stats.pixels()[y * 320 + x];
			CHECK(page == 0);
			// the inventory page (sub_1EFF8): back to the list with the button, then a click on the face of the first member shows the doll, the places of what is readied, the pack, the weights and the
			// buttons as the original draws them (the arrow of the click and the animated tile of the pocketwatch are left out)
			g.handleKey(KEY_MOUSE_LEFT, 208, 106);
			p.run(3000);
			game.handleKey(0x5000);
			g.handleKey(KEY_MOUSE_LEFT, 200, 14);
			p.run(3000);
			Framebuffer inv;
			g.render(inv);
			game.handleKey(game.mouseKey(200, 14, false));
			Framebuffer mineInv;
			game.render(mineInv);
			int pack = 0;
			for (int y = 2; y < 112; ++y)
				for (int x = 184; x < 312; ++x)
					if (!(x >= 192 && x < 220 && y >= 8 && y < 30))
						pack += mineInv.pixels()[y * 320 + x] != inv.pixels()[y * 320 + x];
			CHECK(pack == 0);
			// a click on the knife of the pack readies it, as the original does (its status becomes readied), and the doll's place takes it
			game.handleKey(game.mouseKey(256, 40, false));
			int readied = 0;
			for (const auto &o : w.objects)
				readied += !o.deleted && o.type == 0x2C && o.parent == w.actors.partyRoster[0] && o.location() == ObjRecord::READIED;
			CHECK(readied == 1);
			auto samePage = [&](int cx, int cy) { // the page of the original and of the port after a click at (cx, cy), as above (the arrow stays out)
				Framebuffer a, b;
				g.render(a);
				game.render(b);
				int diff = 0;
				for (int y = 2; y < 112; ++y)
					for (int x = 184; x < 312; ++x)
						if (!(x >= 192 && x < 220 && y >= 8 && y < 30) && !(x >= cx && x < cx + 12 && y >= cy && y < cy + 16))
							diff += a.pixels()[y * 320 + x] != b.pixels()[y * 320 + x];
				return diff == 0;
			};
			g.handleKey(KEY_MOUSE_LEFT, 256, 40);
			p.run(3000);
			CHECK(samePage(256, 40));
			game.handleKey(game.mouseKey(192, 48, false)); // and a click on its place puts it back
			readied = 0;
			for (const auto &o : w.objects)
				readied += !o.deleted && o.type == 0x2C && o.parent == w.actors.partyRoster[0] && o.location() == ObjRecord::READIED;
			CHECK(readied == 0);
			g.handleKey(KEY_MOUSE_LEFT, 192, 48);
			p.run(3000);
			CHECK(samePage(192, 48));
		}
	}

	{ // Martian Dreams: Dr. Freud's questions, Continue Game, the cabin of the space bullet
		static DosOriginalGame g("md/game/MARTIAN", freshDir("orig_md_none"));
		CHECK(g.ok());
		g.machine().setUnixTime(1000000000);
		Player p{g};
		p.run(1500);
		for (int i = 0; i < 10; ++i)
			p.press(KEY_ESC);
		p.press(KEY_DOWN);
		p.press(KEY_ENTER);
		for (int i = 0; i < 5; ++i)
			p.press(KEY_SPACE);
		p.run(5000);
		p.type("Tesla");
		p.press(KEY_ENTER);
		for (int i = 0; i < 40; ++i)
			p.press('a');
		p.run(15000);
		p.press(KEY_DOWN);
		p.press(KEY_ENTER, 10000);
		CHECK(g.error().empty() && !g.finished());
		CHECK(p.opened("SAVEGAME/OBJBLKCB") || p.opened("MAP"));
		CHECK(p.lit() > 30000);
		CHECK(p.changed(KEY_LEFT));
		{ // a poisoned and a hurt member and the psychic numbers (`sub_30773`, the icons): poked into the data segment of GAME.EXE (ds 0x3FAB: the roster at 4EA4, the status at 6CBA, the hit points at 6DBE, the numbers at 16B0)
			auto &cpu = g.machine().cpu();
			const int r0 = cpu.read8(0x3FAB, 0x4EA4), r1 = cpu.read8(0x3FAB, 0x4EA5), r2 = cpu.read8(0x3FAB, 0x4EA6);
			cpu.write8(0x3FAB, 0x6CBA + r0, cpu.read8(0x3FAB, 0x6CBA + r0) | 8);
			cpu.write8(0x3FAB, 0x6DBE + r1, 5);
			cpu.write8(0x3FAB, 0x16B0 + 2 * r0, 0x23);
			cpu.write8(0x3FAB, 0x16B1 + 2 * r1, 4);
			cpu.write8(0x3FAB, 0x16B0 + 2 * r2, 0x50);
			cpu.write8(0x3FAB, 0x16B1 + 2 * r2, 5);
			p.press(KEY_SPACE, 3000);
		}
		p.press(19, 3000); // the game saves itself here too
		p.press('y', 8000);
		g.writeSaves("build/orig_md_save");
		static World w;
		w.game = GameId::MartianDreams;
		CHECK(w.load("md/game/MARTIAN", nullptr, "build/orig_md_save"));
		CHECK(std::string((const char *)w.actors.partyNames[0]) == "Tesla");
		{ // the map window (160 x 144 pixels from row 16, the frame has the rest, under it too) is the original's pixels, but for the squares near people (their idle frames change with time)
			Game game(w);
			Framebuffer mine, theirs;
			game.render(mine);
			g.render(theirs);
			const auto &av = w.objects[w.actorObject(w.actors.partyRoster[0])];
			int different = 0;
			for (int y = 16; y < 168; ++y) // (rows 160 to 167 are the frame's)
				for (int x = 8; x < 168; ++x) {
					const int cx = (x - 8) / 16, cy = (y - 8) / 16;
					bool near = false;
					for (const auto &o : w.objects)
						near |= o.actor >= 0 && o.z == av.z && std::abs(o.x - (av.x - 5) - cx) <= 1 && std::abs(o.y - (av.y - 5) - cy) <= 1;
					if (!near && mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x])
						++different;
				}
			CHECK(different == 0);
			// the sky (sub_1F39A: the picture of the morning moved sixteen pixels an hour, in the window x 32-143, y 2-12) is the original's pixels
			int sky = 0;
			for (int y = 2; y <= 12; ++y)
				for (int x = 32; x <= 143; ++x)
					sky += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(sky == 0);
			// the party list: the pillars, the pictures, the names centred on their column and the hit points (the 8 x 8 font of SYSTEM.LZC)
			int panel = 0;
			for (int y = 2; y < 112; ++y)
				for (int x = 184; x < 312; ++x)
					panel += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(panel == 0);
			// the frame's pieces between the list and the message window (the window's text is the game's own history, not comparable here; its place and prompt were compared by hand)
			int message = 0;
			for (int y = 112; y < 128; ++y)
				for (int x = 184; x < 312; ++x)
					message += mine.pixels()[y * 320 + x] != theirs.pixels()[y * 320 + x];
			CHECK(message == 0);
			// a click on the first member's name shows the stats page (draw_party_panel): the panel and its backdrop portrait, the numbers and the buttons are the original's pixels (the mouse arrow
			// that the original draws at the click is left out)
			g.handleKey(KEY_MOUSE_LEFT, 260, 14);
			p.run(3000);
			Framebuffer stats;
			g.render(stats);
			game.handleKey(0x5000 + 0x100); // KEY_PANEL: the stats page of member 0
			Framebuffer minePage;
			game.render(minePage);
			int page = 0;
			for (int y = 2; y < 112; ++y)
				for (int x = 184; x < 312; ++x)
					if (!(x >= 252 && x < 276 && y >= 8 && y < 32))
						page += minePage.pixels()[y * 320 + x] != stats.pixels()[y * 320 + x];
			CHECK(page == 0);
			// the inventory page (sub_3195D): back to the list with the button, then a click on the face of the first member shows the doll, the places of what is readied, the pack, the weights and the
			// buttons as the original draws them (the arrow of the click and the animated tile of the pocketwatch are left out)
			g.handleKey(KEY_MOUSE_LEFT, 208, 106);
			p.run(3000);
			game.handleKey(0x5000);
			g.handleKey(KEY_MOUSE_LEFT, 200, 14);
			p.run(3000);
			Framebuffer inv;
			g.render(inv);
			game.handleKey(game.mouseKey(200, 14, false));
			Framebuffer mineInv;
			game.render(mineInv);
			int pack = 0;
			for (int y = 2; y < 112; ++y)
				for (int x = 184; x < 312; ++x)
					if (!(x >= 192 && x < 220 && y >= 8 && y < 30)&& !(x >= 248 && x < 264 && y >= 32 && y < 48))
						pack += mineInv.pixels()[y * 320 + x] != inv.pixels()[y * 320 + x];
			CHECK(pack == 0);
		}
	}

	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
