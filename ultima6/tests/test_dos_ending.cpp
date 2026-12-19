// Ultima VI's ending as END.EXE runs it on the emulated PC (ultima6/dos_front_end: DosEnding): the pages turn with a key, the credits come last and the program ends. Skipped without the game.

#include "files/data_file.h"
#include "ultima6/dos_front_end.h"

#include <cstdio>
#include <cstring>

using namespace Ultima6;
using ::Ultima6::Ultima6::DosEnding;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

int main() {
	Bytes probe;
	if (!readFile("u6/game/END.EXE", probe)) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	static DosEnding ending("u6/game", 1, 2, 3);
	CHECK(ending.ok());
	Framebuffer a, b;
	ending.tick(4000);
	ending.render(a);
	CHECK(ending.machine().videoMode() == 0x13);
	// the first page: the portal; a different picture after a key
	ending.handleKey(KEY_ENTER);
	ending.tick(4000);
	ending.render(b);
	CHECK(std::memcmp(a.pixels(), b.pixels(), 64000) != 0);
	int guard = 0;
	while (!ending.finished() && guard++ < 60) {
		ending.handleKey(KEY_ENTER);
		ending.tick(3000);
	}
	CHECK(ending.finished());
	CHECK(ending.error().empty());
	// the ending does not start without its arguments: it says what it is for (the program's own text)
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
