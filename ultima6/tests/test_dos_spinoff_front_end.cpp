// The front ends of Savage Empire and Martian Dreams run as they are (SAVAGE.EXE, MARTIAN.EXE on the emulated PC, ultima6/dos_front_end): the title sequence ends at the menu, the creation of a
// character writes the objlist of the new game (the same as the port's own application of the answers does), the menu's Journey Onward / Continue Game starts GAME.EXE. Skipped without the games.

#include "engine/backend.h"
#include "files/data_file.h"
#include "files/world_data.h"
#include "ultima6/dos_front_end.h"
#include "ultima6/md_create.h"
#include "ultima6/se_front_end.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace Ultima6;
using ::Ultima6::Ultima6::DosSpinoffFrontEnd;
using ::Ultima6::Ultima6::MdNewCharacter;
using ::Ultima6::Ultima6::SeNewCharacter;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static void run(DosSpinoffFrontEnd &f, unsigned ms) {
	for (unsigned t = 0; t < ms; t += 100)
		f.tick(100);
}

static void press(DosSpinoffFrontEnd &f, int key, unsigned wait = 3000) {
	f.handleKey(key);
	run(f, wait);
}

static bool written(DosSpinoffFrontEnd &f) {
	return f.machine().files().count("SAVEGAME/OBJLIST") != 0;
}

// the two games' objlists have one more array of 256 bytes at 0x14F1 than ObjList's layout
static bool loadList(const Bytes &file, ObjList &list) {
	Bytes d = file;
	if (d.size() >= 0x15F1)
		d.erase(d.begin() + 0x14F1, d.begin() + 0x15F1);
	return list.load(d);
}

// the front end's way to the menu: the title sequence goes on until a key skips it (Escape)
static void toMenu(DosSpinoffFrontEnd &f) {
	for (int i = 0; i < 10; ++i)
		press(f, KEY_ESC);
}

static void typeName(DosSpinoffFrontEnd &f, const char *name) {
	for (const char *p = name; *p; ++p)
		press(f, *p, 1000);
	press(f, KEY_ENTER);
}

int main() {
	Bytes probe;
	if (!readFile("se/game/SAVAGE/SAVAGE.EXE", probe) || !readFile("md/game/MARTIAN/MARTIAN.EXE", probe)) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}

	{ // Savage Empire: the menu's Create New Character, Intanya's questions (A to everything), Journey Onward
		static DosSpinoffFrontEnd f("se/game/SAVAGE", "SAVAGE.EXE");
		CHECK(f.ok());
		f.machine().setUnixTime(1000000000); // (the programs seed their random numbers from the time of day)
		int oplWrites = 0;
		auto chip = f.machine().onOplWrite;
		f.machine().onOplWrite = [&](uint8_t reg, uint8_t value) {
			++oplWrites;
			chip(reg, value);
		};
		run(f, 1500);
		CHECK(f.error().empty());
		toMenu(f);
		CHECK(f.machine().videoMode() == 0x13 && f.error().empty());
		CHECK(oplWrites > 100); // the title's music: the driver STRAX.DRV writes the registers of the AdLib
		press(f, 'c');
		for (int i = 0; i < 4; ++i) // (the pages of what Intanya says: each waits for a key; the fourth is followed by the question for the name)
			press(f, KEY_SPACE);
		run(f, 8000);
		typeName(f, "Tesla");
		for (int i = 0; i < 100 && !written(f); ++i)
			press(f, 'a');
		CHECK(written(f) && f.error().empty());
		run(f, 15000);
		press(f, 'j');
		run(f, 3000);
		CHECK(f.finished() && f.wantsGame() && f.hasNewCharacter());
		ObjList made, base;
		Bytes seed;
		CHECK(readFile("se/game/SAVAGE/SAVEGAME/OBJLIST", seed) && loadList(seed, base) && loadList(f.objlist(), made));
		CHECK(std::string((const char *)made.partyNames[0]) == "Tesla");
		SeNewCharacter c;
		c.name = "Tesla";
		c.strength = made.strength[1];
		c.dexterity = made.dexterity[1];
		c.intelligence = made.intelligence[1];
		CHECK(c.strength >= 16 && c.strength <= 33 && c.dexterity >= 16 && c.dexterity <= 33 && c.intelligence >= 16 && c.intelligence <= 33);
		c.applyCreation(base); // what the port does with the answers
		Bytes a, b;
		base.save(a);
		made.save(b);
		CHECK(a.size() == b.size());
		size_t differ = 0;
		for (size_t i = 0; i < a.size() && i < b.size(); ++i)
			if (a[i] != b[i]) {
				if (differ++ < 40)
					std::printf("se objlist differs at 0x%zx: port %02x original %02x%c", i, a[i], b[i], 10);
			}
		CHECK(differ == 0);
		// a game in progress (the objlist the port saved): the menu's Journey Onward starts GAME.EXE and no character is made
		static DosSpinoffFrontEnd g("se/game/SAVAGE", "SAVAGE.EXE", f.objlist());
		g.machine().setUnixTime(1000000000);
		toMenu(g);
		press(g, 'j');
		run(g, 3000);
		CHECK(g.finished() && g.wantsGame() && !g.hasNewCharacter());
	}

	{ // Martian Dreams: Create Character, Dr. Freud's questions (A to everything), Continue Game
		static DosSpinoffFrontEnd f("md/game/MARTIAN", "MARTIAN.EXE");
		CHECK(f.ok());
		f.machine().setUnixTime(1000000000); // (the programs seed their random numbers from the time of day)
		int oplWrites = 0;
		auto chip = f.machine().onOplWrite;
		f.machine().onOplWrite = [&](uint8_t reg, uint8_t value) {
			++oplWrites;
			chip(reg, value);
		};
		run(f, 1500);
		CHECK(f.error().empty());
		toMenu(f);
		CHECK(f.machine().videoMode() == 0x13 && f.error().empty());
		CHECK(oplWrites > 100);
		press(f, KEY_DOWN);
		press(f, KEY_ENTER);
		for (int i = 0; i < 5; ++i)
			press(f, KEY_SPACE);
		run(f, 5000);
		typeName(f, "Tesla");
		for (int i = 0; i < 100 && !written(f); ++i)
			press(f, 'a');
		CHECK(written(f) && f.error().empty());
		run(f, 15000);
		press(f, KEY_DOWN);
		press(f, KEY_ENTER);
		run(f, 3000);
		CHECK(f.finished() && f.wantsGame() && f.hasNewCharacter());
		ObjList made, base;
		Bytes seed;
		CHECK(readFile("md/game/MARTIAN/SAVEGAME/OBJLIST", seed) && loadList(seed, base) && loadList(f.objlist(), made));
		CHECK(std::string((const char *)made.partyNames[0]) == "Tesla");
		MdNewCharacter c;
		c.name = "Tesla";
		c.female = (made.objFrame[1] & 0x3FF) == 0x158;
		c.strength = made.strength[1];
		c.dexterity = made.dexterity[1];
		c.intelligence = made.intelligence[1];
		CHECK(c.strength >= 18 && c.strength <= 26 && c.dexterity >= 18 && c.dexterity <= 26 && c.intelligence >= 18 && c.intelligence <= 26);
		c.applyTo(base);
		Bytes a, b;
		base.save(a);
		made.save(b);
		CHECK(a.size() == b.size());
		size_t differ = 0;
		for (size_t i = 0; i < a.size() && i < b.size(); ++i)
			if (a[i] != b[i]) {
				if (differ++ < 40)
					std::printf("md objlist differs at 0x%zx: port %02x original %02x%c", i, a[i], b[i], 10);
			}
		CHECK(differ == 0);
		static DosSpinoffFrontEnd g("md/game/MARTIAN", "MARTIAN.EXE", f.objlist());
		g.machine().setUnixTime(1000000000);
		toMenu(g);
		press(g, KEY_DOWN);
		press(g, KEY_DOWN);
		press(g, KEY_ENTER);
		run(g, 3000);
		CHECK(g.finished() && g.wantsGame() && !g.hasNewCharacter());
	}

	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
