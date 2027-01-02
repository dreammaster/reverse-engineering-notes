// wlrc <image.bin> <gamedir> <command> ...: runs the game without a window.
// Commands are executed in order whenever the program polls the keyboard with an empty buffer:
//   key <hex>    push a BIOS key (scancode << 8 | ascii)      keys <text>   push characters
//   wait <n>     skip n empty polls                            shot <png>    screenshot of the visible page
//   save <file>  state file in the wlemu layout                tick <n>      waits per timer interrupt
#include "wasteland1/host.h"
#include "wasteland1/system.h"
#include "shared/image.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace wl;

static shared::Image screenshot(const Ega &ega) {
	static const uint32_t pal[16] = {0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
	                                 0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff};
	shared::Image img(320, 200);
	for (int y = 0; y < 200; ++y)
		for (int x = 0; x < 320; ++x) {
			const uint32_t c = pal[ega.pixel(x, y)];
			img.set(x, y, {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)});
		}
	return img;
}

int main(int argc, char **argv) {
	if (argc < 3) { std::fprintf(stderr, "usage: wlrc <image.bin> <gamedir> [key <hex> | keys <text> | wait <n> | shot <png> | save <file> | tick <n>]...\n"); return 1; }
	Machine m;
	int waitPolls = 0, next = 3;
	try {
		loadProgram(m, shared::readFile(argv[1]));
		openHost(m, argv[2]);
		m.host->pollsPerTick = 4;
		m.host->maxIdles = 2000000000;
		if (std::getenv("WL_MOUSE")) m.input.mouseEnabled = true;   // mouse driver present (commands move / click)
		bool release = false;
		m.onIdle = [&]() {
			idle(m);
			m.input.pump(m);
			if (waitPolls > 0) { --waitPolls; return; }
			if (release) { release = false; Event e; e.type = Event::MouseUp; e.x = m.input.mouseX; e.y = m.input.mouseY; e.button = BUTTON_LEFT; m.input.post(e); m.input.pump(m); waitPolls = 6; return; }
			while (next < argc) {
				const std::string cmd = argv[next++];
				if (cmd == "key" && next < argc) m.keys.push_back(uint16_t(std::strtoul(argv[next++], nullptr, 16)));
				else if (cmd == "keys" && next < argc) { for (const char *p = argv[next++]; *p; ++p) m.keys.push_back(uint16_t(uint8_t(*p))); }
				else if (cmd == "move" && next + 1 < argc) { Event e; e.type = Event::MouseMove; e.x = std::atoi(argv[next]); e.y = std::atoi(argv[next + 1]); next += 2; m.input.post(e); m.input.pump(m); waitPolls = 6; return; }
				else if (cmd == "click" && next + 1 < argc) { Event e; e.type = Event::MouseDown; e.x = std::atoi(argv[next]); e.y = std::atoi(argv[next + 1]); e.button = BUTTON_LEFT; next += 2; m.input.post(e); m.input.pump(m); release = true; waitPolls = 6; return; }
				else if (cmd == "wait" && next < argc) { waitPolls = std::atoi(argv[next++]); return; }
				else if (cmd == "shot" && next < argc) screenshot(m.ega).writePng(argv[next++]);
				else if (cmd == "save" && next < argc) m.saveState(argv[next++]);
				else if (cmd == "diff" && next < argc) { Machine o; if (!o.loadState(argv[next++])) std::fputs("cannot load state", stderr); else std::printf("%zu differences", m.diff(o, 30)); std::puts(""); }
				else if (cmd == "tick" && next < argc) m.host->pollsPerTick = uint64_t(std::atoll(argv[next++]));
				else { std::fprintf(stderr, "bad command %s\n", cmd.c_str()); throw ExitProgram{1}; }
				if (!m.keys.empty()) return;
			}
			throw ExitProgram{0};
		};
		startGame(m);
	} catch (const ExitProgram &e) {
		return e.code;
	} catch (const std::exception &e) {
		std::fprintf(stderr, "error: %s\n", e.what());
		return 2;
	}
	return 0;
}
