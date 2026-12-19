// The PC that runs Ultima VI's own U.EXE (engine/dos_machine): the title sequence plays, files are opened as the original opens them, the music driver writes the AdLib's registers,
// the keys and the clock work and the program's disk is not changed. Skipped without the game.

#include "engine/dos_machine.h"
#include "files/data_file.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

using namespace Ultima6;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s%c", __FILE__, __LINE__, #cond, 10);      \
			++failures;                                                          \
		}                                                                        \
	} while (0)

static int litPixels(const DosMachine &m) {
	int n = 0;
	for (int i = 0; i < 64000; ++i)
		n += m.vram()[i] != 0;
	return n;
}

int main() {
	Bytes probe;
	if (!readFile("u6/game/U.EXE", probe)) {
		std::printf("skip (no game)%c", 10);
		return 0;
	}
	static DosMachine m("u6/game");
	int oplWrites = 0;
	std::set<int> regs;
	m.onOplWrite = [&](uint8_t reg, uint8_t) {
		++oplWrites;
		regs.insert(reg);
	};
	CHECK(m.load("U.EXE"));
	m.run(1500);
	CHECK(!m.finished());
	CHECK(m.error().empty());
	CHECK(m.videoMode() == 0x13); // the program set the video mode of the VGA
	auto opened = [&](const char *name) { return std::find(m.openLog.begin(), m.openLog.end(), name) != m.openLog.end(); };
	CHECK(opened("CONFIG.U6"));
	CHECK(opened("MCGADRV.BIN"));
	CHECK(opened("U6ADLIB.DRV"));
	// the title sequence: "Origin presents", then "A Lord British Production", then the story's first page; a key ends a wait
	m.run(18000);
	CHECK(litPixels(m) > 1000);
	CHECK(opened("BOOTUP.M"));
	CHECK(oplWrites > 100); // the song is playing: the driver's timer interrupt writes the chip's registers
	CHECK(regs.count(0xB0) == 1 && regs.count(0xA0) == 1 && regs.count(0x20) == 1);
	m.run(4000);
	CHECK(opened("INTRO_1.SHP"));
	// the clock is the machine's own and the disk is untouched: nothing was written
	CHECK(m.clockMs() >= 23500 && m.clockMs() < 24000);
	for (auto &f : m.files())
		std::printf("written: %s (%zu bytes)%c", f.first.c_str(), f.second.size(), 10);
	CHECK(m.files().empty());
	// a key goes to the program: the page turns
	std::vector<uint8_t> before(m.vram(), m.vram() + 64000);
	m.keyPress(13, 0x1C);
	m.run(1500);
	std::vector<uint8_t> after(m.vram(), m.vram() + 64000);
	CHECK(before != after);
	CHECK(m.error().empty());
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
