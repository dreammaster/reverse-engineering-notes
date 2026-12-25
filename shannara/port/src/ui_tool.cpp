// ui_tool EXE GAMEDIR PICDIR SAVEDIR SCRIPT: runs the whole recompiled game headlessly and feeds it a script of input, taking screenshots and memory dumps:
//   wait MS | key ASCII | scan SCANCODE | move X Y | click X Y | shot FILE.png | peek ADDR LEN | quit
// (numbers decimal, or 0x..). Time is wall-clock: the game's own clock is real time.
#include "host.h"
#include "png.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
	if (getenv("HOST_CALLNAME")) // HOST_CALLNAME=function_name[,count]
		h.traceAddress(h.addrOf(std::string(getenv("HOST_CALLNAME")).substr(0, std::string(getenv("HOST_CALLNAME")).find(','))), strchr(getenv("HOST_CALLNAME"), ',') ? atoi(strchr(getenv("HOST_CALLNAME"), ',') + 1) : 6);
	if (getenv("HOST_CALLADDR"))
		h.traceAddress((uint32_t)strtoul(getenv("HOST_CALLADDR"), nullptr, 16), strchr(getenv("HOST_CALLADDR"), ',') ? atoi(strchr(getenv("HOST_CALLADDR"), ',') + 1) : 6);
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
			} else if (op == "click" || op == "rclick") {
				is >> a >> b;
				mx = (int)a;
				my = (int)b;
				h.setMouse(mx, my, op == "click" ? 1 : 2);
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
				if (FILE *rf = fopen((file + ".idx").c_str(), "wb")) {       // the raw frame: indices then the 768 DAC bytes
					fwrite(f, 1, 640 * 480, rf);
					fwrite(p, 1, 768, rf);
					fclose(rf);
				}
				fprintf(stderr, "shot %s\n", file.c_str());
			} else if (op == "callx") {         // callx ADDR EAX: a register-convention function of the game with eax (ADDR absolute, image delta included)
				is >> std::setbase(0) >> a >> b;
				h.callGuestEax((uint32_t)a, (uint32_t)b);
			} else if (op == "poke") {          // poke ADDR VALUE BYTES (little endian, image delta not added)
				is >> std::setbase(0) >> a >> b;
				long n = 1;
				is >> n;
				for (long i = 0; i < n; i++)
					h.machine().w8((uint32_t)(a + i), (uint8_t)((b >> (8 * i)) & 0xFF));
			} else if (op == "peek") {
				is >> std::setbase(0) >> a >> b;
				fprintf(stderr, "peek %lX:", a);
				for (long i = 0; i < b; i++)
					fprintf(stderr, " %02X", h.machine().r8((uint32_t)(a + i)));
				fprintf(stderr, "\n");
			} else if (op == "regions") {       // the interface's windows and regions (library tables at 0xD45E0.. / 0xD4AE4 / 0xD4B0C, image delta 0x400000)
				const uint32_t D = 0x400000;
				Machine &m = h.machine();
				uint32_t nwin = m.r32(0xCA1FC + D);
				for (uint32_t w = 0; w < nwin && w < 32; w++) {
					uint32_t nreg = m.r32(0xD4AE4 + D + 4 * w), arr = m.r32(0xD4B0C + D + 4 * w);
					fprintf(stderr, "W %u x %d..%d y %d..%d regions %u\n", w, (int)m.r32(0xD4658 + D + 4 * w), (int)m.r32(0xD4680 + D + 4 * w), (int)m.r32(0xD45E0 + D + 4 * w), (int)m.r32(0xD4630 + D + 4 * w), nreg);
					for (uint32_t r = 0; r < nreg && r < 200; r++) {
						uint32_t rec = arr + 32 * r;
						fprintf(stderr, "  R %u type %u flags %02X rect %d,%d - %d,%d poly %u:", r, m.r8(rec), m.r8(rec + 1), (int)m.r32(rec + 2), (int)m.r32(rec + 6), (int)m.r32(rec + 10), (int)m.r32(rec + 14), m.r32(rec + 0x18));
						for (int k = 0; k < 7; k++)
							fprintf(stderr, " %02X", m.r8(rec + 0x12 + k));
						fprintf(stderr, "\n");
					}
				}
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
