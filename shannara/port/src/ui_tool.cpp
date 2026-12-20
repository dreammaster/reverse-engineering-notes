// ui_tool EXE GAMEDIR PICDIR SAVEDIR SCRIPT: runs the whole recompiled game headlessly and feeds it a script of input, taking screenshots and memory dumps:
//   wait MS | key ASCII | scan SCANCODE | move X Y | click X Y | shot FILE.png | peek ADDR LEN | quit
// (numbers decimal, or 0x..). Time is wall-clock: the game's own clock is real time.
#include "host.h"
#include "png.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

using namespace shannara;

static uint64_t nowMs() { return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int argc, char **argv) {
	setvbuf(stderr, nullptr, _IOLBF, 0);
	if (argc < 6) {
		fprintf(stderr, "usage: ui_tool EXE GAMEDIR PICDIR SAVEDIR SCRIPT\n");
		return 2;
	}
	std::vector<std::string> script;
	{
		std::ifstream f(argv[5]);
		std::string l;
		while (std::getline(f, l))
			if (!l.empty() && l[0] != '#')
				script.push_back(l);
	}
	Host h(argv[1], argv[2], argv[3], argv[4]);
	h.loadNames("reversing/analysis/retail_function_map.tsv");
	size_t pc = 0;
	uint64_t waitUntil = 0;
	int mx = 0, my = 0, pending = 0;
	h.onPump = [&]() {
		uint64_t now = nowMs();
		if (pending) {              // release after a click
			h.setMouse(mx, my, 0);
			pending = 0;
			waitUntil = now + 150;
			return;
		}
		if (now < waitUntil)
			return;
		while (pc < script.size()) {
			std::istringstream is(script[pc++]);
			std::string op;
			is >> op;
			long a = 0, b = 0;
			if (op == "wait") {
				is >> a;
				waitUntil = now + (uint64_t)a;
				return;
			} else if (op == "key") {
				is >> std::setbase(0) >> a;
				h.pushKey((int)a, 0);
			} else if (op == "scan") {
				is >> std::setbase(0) >> a;
				h.pushKey(0, (int)a);
			} else if (op == "move") {
				is >> a >> b;
				mx = (int)a;
				my = (int)b;
				h.setMouse(mx, my, 0);
				waitUntil = now + 100;
				return;
			} else if (op == "click") {
				is >> a >> b;
				mx = (int)a;
				my = (int)b;
				h.setMouse(mx, my, 1);
				pending = 1;
				waitUntil = now + 150;
				return;
			} else if (op == "shot") {
				std::string file;
				is >> file;
				h.flushVram();
				Image img;
				img.w = 640;
				img.h = 480;
				img.rgb.resize(640 * 480 * 3);
				const uint8_t *f = h.frame(), *p = h.palette();
				for (int i = 0; i < 640 * 480; i++)
					for (int c = 0; c < 3; c++) {
						uint8_t v = p[f[i] * 3 + c] & 63;
						img.rgb[i * 3 + c] = (uint8_t)(v * 4 + (v >> 4));
					}
				writePng(file, img);
				fprintf(stderr, "shot %s\n", file.c_str());
			} else if (op == "peek") {
				is >> std::setbase(0) >> a >> b;
				fprintf(stderr, "peek %lX:", a);
				for (long i = 0; i < b; i++)
					fprintf(stderr, " %02X", h.machine().r8((uint32_t)(a + i)));
				fprintf(stderr, "\n");
			} else if (op == "quit") {
				exit(0);
			}
		}
		exit(0);
	};
	try {
		h.run((int64_t)4000 * 1000000LL);
	} catch (const std::exception &x) {
		fprintf(stderr, "exception: %s\n", x.what());
	}
	return 0;
}
