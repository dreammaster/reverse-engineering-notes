// The endings of Savage Empire and Martian Dreams as SAVAGE.EXE and MARTIAN.EXE run them on the emulated PC (ultima6/dos_front_end: DosSpinoffEnding): the scenes follow each other (the picture
// changes with the keys), the credits come last and the program ends. Skipped without the games.

#include "files/data_file.h"
#include "ultima6/dos_front_end.h"

#include <cstdio>
#include <cstring>

using namespace Ultima6;
using ::Ultima6::Ultima6::DosSpinoffEnding;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static void ending(const char *dir, const char *exe, const std::string &tail) {
	static DosSpinoffEnding *e = nullptr;
	delete e;
	e = new DosSpinoffEnding(dir, exe, tail);
	CHECK(e->ok());
	e->machine().setUnixTime(1000000000);
	Framebuffer a, b;
	e->tick(20000);
	e->render(a);
	CHECK(e->machine().videoMode() == 0x13 && e->error().empty());
	int lit = 0;
	for (int i = 0; i < 64000; ++i)
		lit += a.pixels()[i] != 0;
	CHECK(lit > 1000);
	int changes = 0, guard = 0;
	while (!e->finished() && guard++ < 150) {
		e->handleKey(KEY_ENTER);
		e->tick(4000);
		e->render(b);
		if (std::memcmp(a.pixels(), b.pixels(), 64000) != 0)
			++changes;
		std::memcpy(a.pixels(), b.pixels(), 64000);
	}
	CHECK(changes > 5);
	CHECK(e->finished());
	CHECK(e->error().empty());
	if (!e->error().empty())
		std::printf("%s stopped: %s%c", exe, e->error().c_str(), 10);
	CHECK(e->machine().execName().empty()); // the ending does not start another program
}

int main() {
	Bytes probe;
	if (!readFile("se/game/SAVAGE/SAVAGE.EXE", probe) || !readFile("md/game/MARTIAN/MARTIAN.EXE", probe)) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	ending("se/game/SAVAGE", "SAVAGE.EXE", DosSpinoffEnding::savageTail(5, 2, 1, 'A'));
	ending("md/game/MARTIAN", "MARTIAN.EXE", DosSpinoffEnding::martianTail());
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
