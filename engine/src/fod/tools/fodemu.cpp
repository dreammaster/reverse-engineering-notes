// fodemu: runs the original FOD.EXE / KEH.EXE in the 8086 interpreter with DOS/BIOS/video stubs. Reference oracle for the
// Fountain of Dreams engine (development tool only; the engine does not use it). It borrows the interpreter, the EXEPACK
// loader and the EGA plane model from the Wasteland code.
//
//   fodemu <exe> <gamedir> <savedir> <command>...
//
// The game directory is never written: files the program writes go to <savedir>, which is read first.
// commands: gfx <0-3>       (CGA, Tandy, EGA, VGA: patches the video mode byte of <savedir>/DISK1..3; before run)
//           run <millions> | key <hex scan+ascii> | type <text> | keyrep <hex> <n> | idle on|off | log
//           shot <png> | dump <file> | regs | peek <seg:off> <len> | poke <seg:off> <byte> | bp <seg:off> | trace <n>
//           watch <seg:off> (print args at a routine) | text <seg:off> (print its far string argument) | finish <n> (run to a breakpoint, pressing space)
// Segments are those of the running program: its load module starts at 1000h. Start with FOD.EXE and press P to reach
// KEH.EXE: FOD sets the video mode and fills video memory tables that KEH's drawing code uses.
#include "shared/bytes.h"
#include "shared/image.h"
#include "wasteland1/ega.h"
#include "wasteland1/exe.h"
#include "wasteland1/x86.h"
#include <algorithm>
#include <array>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>

namespace fs = std::filesystem;

namespace {

constexpr uint16_t kEnvSeg = 0x0F00, kPspSeg = 0x0FF0, kLoadSeg = 0x1000, kTopSeg = 0x9FFF;

std::string lower(std::string s) {
	for (char &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

struct Dos {
	x86::Cpu cpu;
	wl::Ega ega;
	std::array<uint8_t, 0x10000> vga{};          // mode 13h frame buffer
	std::array<std::array<uint8_t, 3>, 256> dac{};
	std::string gameDir, saveDir;
	std::map<int, FILE *> files;
	std::deque<uint16_t> keys;
	int pendingScan = -1;                         // second byte of an extended key
	int videoMode = 3, cgaSelect = 0x30;
	uint16_t nextFree = 0;
	std::map<uint16_t, uint16_t> blocks;          // segment -> paragraphs of each allocated block
	uint16_t dta[2] = {kPspSeg, 0x80};
	bool needKey = false, exited = false, detectIdle = true, logDos = false;
	int idlePolls = 0;
	uint64_t nextTick = 0;
	std::set<uint32_t> breaks;
	std::set<uint32_t> watches, texts;

	Dos(const std::string &game, const std::string &save) : gameDir(game), saveDir(save) {
		fs::create_directories(saveDir);
		cpu.onWrite = [this](uint32_t a, uint8_t v) {
			if (videoMode == 0x13) vga[a - 0xA0000] = v; else ega.write(a, v);
		};
		cpu.onRead = [this](uint32_t a) { return videoMode == 0x13 ? vga[a - 0xA0000] : ega.read(a); };
		cpu.onIn = [this](x86::Cpu &, uint16_t port, bool) -> uint16_t {
			if (port == 0x3DA) { ega.status ^= 9; return uint16_t(ega.status); }
			if (port == 0x3C5) return ega.seqIdx == 2 ? ega.mapMask : 0;
			if (port == 0x3CF) return ega.gc[ega.gcIdx & 15];
			return 0;
		};
		cpu.onOut = [this](x86::Cpu &, uint16_t port, uint16_t v, bool wide) { out(port, v, wide); };
		cpu.onInt = [this](x86::Cpu &, int n) { return interrupt(n); };
		cpu.mem[0xF0000] = 0xCF;                    // every vector points at an IRET
		for (int i = 0; i < 256; ++i) { cpu.ww(0, uint16_t(i * 4), 0); cpu.ww(0, uint16_t(i * 4 + 2), 0xF000); }
	}

	void out(uint16_t port, uint16_t v, bool wide) {
		switch (port) {
		case 0x3C4: ega.seqIdx = uint8_t(v & 31); if (wide && ega.seqIdx == 2) ega.mapMask = uint8_t(v >> 8); break;
		case 0x3C5: if (ega.seqIdx == 2) ega.mapMask = uint8_t(v); break;
		case 0x3CE: ega.gcIdx = uint8_t(v & 15); if (wide) ega.gc[ega.gcIdx] = uint8_t(v >> 8); break;
		case 0x3CF: ega.gc[ega.gcIdx & 15] = uint8_t(v); break;
		case 0x3D4: ega.crtcIdx = uint8_t(v & 31); if (wide) ega.crtc[ega.crtcIdx] = uint8_t(v >> 8); break;
		case 0x3D5: ega.crtc[ega.crtcIdx & 31] = uint8_t(v); break;
		case 0x3D9: cgaSelect = v & 0xFF; break;
		default: break;
		}
	}

	// Writes the DOS memory control block chain (one header paragraph before each block): the MS C run time walks it.
	void writeMcbs() {
		uint16_t last = 0;
		auto mcb = [&](uint32_t at, uint16_t owner, uint32_t size) {
			cpu.wb(uint16_t(at), 0, 'M');
			cpu.ww(uint16_t(at), 1, owner);
			cpu.ww(uint16_t(at), 3, uint16_t(size));
			last = uint16_t(at);
		};
		mcb(kPspSeg - 1, kPspSeg, uint32_t(nextFree) - kPspSeg);
		uint32_t at = nextFree;
		for (const auto &b : blocks) {
			const uint32_t head = uint32_t(b.first) - 1;
			if (head > at) mcb(at, 0, head - at - 1);
			mcb(head, kPspSeg, b.second);
			at = uint32_t(b.first) + b.second;
		}
		if (kTopSeg > at) mcb(at, 0, kTopSeg - at - 1);
		cpu.wb(last, 0, 'Z');
	}

	// Loads a program at kLoadSeg: FOD.EXE is a plain MZ file, KEH.EXE is EXEPACKed.
	void boot(const std::string &exe) {
		const shared::Bytes file = shared::readFile(exe);
		auto w = [&](size_t o) { return uint16_t(file.at(o) | (file.at(o + 1) << 8)); };
		const size_t header = size_t(w(8)) * 16, stub = header + size_t(w(0x16)) * 16;
		wl::ExeImage img;
		if (stub + 18 <= file.size() && w(stub + 16) == 0x4252) img = wl::loadExePack(file, kLoadSeg);
		else {
			const size_t total = size_t(w(4)) * 512 - (w(2) ? 512 - w(2) : 0);
			img.image.assign(file.begin() + long(header), file.begin() + long(total));
			for (int i = 0; i < w(6); ++i) {
				const size_t r = size_t(w(0x18)) + 4 * size_t(i), at = size_t(w(r + 2)) * 16 + w(r);
				const uint16_t v = uint16_t((img.image.at(at) | (img.image.at(at + 1) << 8)) + kLoadSeg);
				img.image[at] = uint8_t(v); img.image[at + 1] = uint8_t(v >> 8);
			}
			img.entryIp = w(0x14); img.entryCs = uint16_t(w(0x16) + kLoadSeg);
			img.initialSp = w(0x10); img.initialSs = uint16_t(w(0x0E) + kLoadSeg);
		}
		std::memset(&cpu.mem[kLoadSeg * 16], 0, size_t(kTopSeg - kLoadSeg) * 16);
		std::memcpy(&cpu.mem[kLoadSeg * 16], img.image.data(), img.image.size());
		cpu.ww(kPspSeg, 0, 0x20CD);
		cpu.ww(kPspSeg, 2, kTopSeg);
		cpu.ww(kPspSeg, 0x2C, kEnvSeg);
		cpu.wb(kPspSeg, 0x80, 0); cpu.wb(kPspSeg, 0x81, 0x0D);
		const std::string prog = "C:\\" + fs::path(exe).filename().string();
		const char env[] = {0, 0, 1, 0};
		for (int i = 0; i < 4; ++i) cpu.wb(kEnvSeg, uint16_t(i), uint8_t(env[i]));
		for (size_t i = 0; i <= prog.size(); ++i) cpu.wb(kEnvSeg, uint16_t(4 + i), uint8_t(prog.c_str()[i]));
		cpu.cs = img.entryCs; cpu.ip = img.entryIp;
		cpu.ss = img.initialSs; cpu.sp = img.initialSp;
		cpu.ds = cpu.es = kPspSeg;
		cpu.ax = 0;
		cpu.setFlag(x86::IF, true);
		blocks.clear();
		nextFree = kTopSeg;                           // DOS gives a program all memory until it shrinks its block
		writeMcbs();
	}

	std::string readName(uint16_t seg, uint16_t off) {
		std::string s;
		for (int i = 0; i < 128; ++i) { const char c = char(cpu.rb(seg, uint16_t(off + i))); if (!c) break; s += c; }
		const size_t slash = s.find_last_of("\\/:");
		return slash == std::string::npos ? s : s.substr(slash + 1);
	}

	static std::string find(const std::string &dir, const std::string &name) {
		std::error_code ec;
		for (const auto &e : fs::directory_iterator(dir, ec))
			if (lower(e.path().filename().string()) == lower(name)) return e.path().string();
		return {};
	}

	void carry(bool c) { cpu.setFlag(x86::CF, c); }
	void ok(uint16_t ax) { cpu.ax = ax; carry(false); }
	void error(uint16_t code) { cpu.ax = code; carry(true); }

	void openFile(const std::string &name, bool write, bool create) {
		std::string path = find(saveDir, name);
		if (path.empty()) {
			const std::string original = find(gameDir, name);
			if ((write || create) ) {
				path = saveDir + "/" + name;
				if (!create) {
					if (original.empty()) return error(2);
					fs::copy_file(original, path);
				}
			} else path = original;
		}
		FILE *f = path.empty() ? nullptr : std::fopen(path.c_str(), create ? "w+b" : write ? "r+b" : "rb");
		std::fprintf(stderr, "%s %s%s\n", create ? "create" : "open", name.c_str(), f ? "" : ": failed");
		if (!f) return error(2);
		int handle = 5;
		while (files.count(handle)) ++handle;
		files[handle] = f;
		ok(uint16_t(handle));
	}

	void keyByte() {   // DOS character input: extended keys come as 0 followed by the scan code
		uint8_t c;
		if (pendingScan >= 0) { c = uint8_t(pendingScan); pendingScan = -1; }
		else {
			const uint16_t k = keys.front(); keys.pop_front();
			c = uint8_t(k);
			if (c == 0) pendingScan = k >> 8;
		}
		cpu.ax = uint16_t((cpu.ax & 0xFF00) | c);
		idlePolls = 0;
	}
	bool keyReady() const { return pendingScan >= 0 || !keys.empty(); }
	void polled() { if (!keyReady() && detectIdle && ++idlePolls > 200) needKey = true; }
	void waitKey() { cpu.ip = uint16_t(cpu.ip - 2); needKey = true; }

	bool dosCall() {
		x86::Cpu &c = cpu;
		const uint8_t ah = uint8_t(c.ax >> 8), al = uint8_t(c.ax);
		if (logDos && ah != 0x0B && ah != 0x06)
			std::fprintf(stderr, "int21 AX=%04X BX=%04X CX=%04X DX=%04X ES=%04X at %04X:%04X\n", c.ax, c.bx, c.cx, c.dx, c.es, c.cs, c.ip);
		switch (ah) {
		case 0x06:
			if (uint8_t(c.dx) != 0xFF) { std::putchar(uint8_t(c.dx)); return true; }
			if (keyReady()) { keyByte(); c.setFlag(x86::ZF, false); } else { c.ax &= 0xFF00; c.setFlag(x86::ZF, true); polled(); }
			return true;
		case 0x07: case 0x08: if (keyReady()) keyByte(); else waitKey(); return true;
		case 0x09: for (uint16_t p = c.dx; c.rb(c.ds, p) != '$'; ++p) std::putchar(c.rb(c.ds, p)); return true;
		case 0x0B: c.ax = uint16_t((c.ax & 0xFF00) | (keyReady() ? 0xFF : 0)); polled(); return true;
		case 0x19: c.ax = uint16_t((c.ax & 0xFF00) | 2); return true;
		case 0x1A: dta[0] = c.ds; dta[1] = c.dx; return true;
		case 0x25: c.ww(0, uint16_t(al * 4), c.dx); c.ww(0, uint16_t(al * 4 + 2), c.ds); return true;
		case 0x2A: c.cx = 1990; c.dx = 0x0101; c.ax &= 0xFF00; return true;   // fixed date and time: deterministic runs
		case 0x2C: c.cx = 0x0C00; c.dx = 0; return true;
		case 0x30: c.ax = 0x0005; c.bx = 0; c.cx = 0; return true;
		case 0x33: c.dx = 0; return true;
		case 0x35: c.bx = c.rw(0, uint16_t(al * 4)); c.es = c.rw(0, uint16_t(al * 4 + 2)); return true;
		case 0x3C: openFile(readName(c.ds, c.dx), true, true); return true;
		case 0x3D: openFile(readName(c.ds, c.dx), (al & 3) != 0, false); return true;
		case 0x3E: { auto it = files.find(c.bx); if (it != files.end()) { std::fclose(it->second); files.erase(it); } carry(false); return true; }
		case 0x3F: {
			auto it = files.find(c.bx);
			if (it == files.end()) { if (c.bx < 5) ok(0); else error(6); return true; }
			std::vector<uint8_t> buf(c.cx);
			std::fseek(it->second, 0, SEEK_CUR);
			const size_t n = std::fread(buf.data(), 1, buf.size(), it->second);
			for (size_t i = 0; i < n; ++i) c.wb(c.ds, uint16_t(c.dx + i), buf[i]);
			ok(uint16_t(n));
			return true;
		}
		case 0x40: {
			auto it = files.find(c.bx);
			if (it == files.end()) {
				if (c.bx >= 5) { error(6); return true; }
				for (uint16_t i = 0; i < c.cx; ++i) std::putchar(c.rb(c.ds, uint16_t(c.dx + i)));
				ok(c.cx);
				return true;
			}
			std::fseek(it->second, 0, SEEK_CUR);
			for (uint16_t i = 0; i < c.cx; ++i) std::fputc(c.rb(c.ds, uint16_t(c.dx + i)), it->second);
			std::fflush(it->second);
			ok(c.cx);
			return true;
		}
		case 0x41: {
			const std::string path = find(saveDir, readName(c.ds, c.dx));
			if (path.empty()) error(2); else { fs::remove(path); ok(0); }
			return true;
		}
		case 0x42: {
			auto it = files.find(c.bx);
			if (it == files.end()) { error(6); return true; }
			const long off = long(int32_t((uint32_t(c.cx) << 16) | c.dx));
			std::fseek(it->second, off, al == 0 ? SEEK_SET : al == 1 ? SEEK_CUR : SEEK_END);
			const long pos = std::ftell(it->second);
			c.dx = uint16_t(uint32_t(pos) >> 16);
			ok(uint16_t(pos));
			return true;
		}
		case 0x44: if (al == 0) { c.dx = c.bx < 5 ? 0x80D3 : 0x0002; carry(false); } else error(1); return true;
		case 0x43: {   // file attributes
			const std::string name = readName(c.ds, c.dx);
			if (find(saveDir, name).empty() && find(gameDir, name).empty()) error(2);
			else { c.cx = 0x20; ok(0); }
			return true;
		}
		case 0x48: {   // first fit; a block takes one paragraph more than asked, like the DOS block header
			uint32_t at = nextFree, largest = 0;
			auto gap = [&](uint32_t end) { if (end > at + 1) largest = std::max(largest, end - at - 1); return end >= at + 1 + c.bx; };
			for (const auto &b : blocks) {
				if (gap(uint32_t(b.first) - 1)) break;
				at = uint32_t(b.first) + b.second;
			}
			if (gap(kTopSeg)) { blocks[uint16_t(at + 1)] = c.bx; ok(uint16_t(at + 1)); writeMcbs(); }
			else { c.bx = uint16_t(largest); error(8); }
			return true;
		}
		case 0x49: blocks.erase(c.es); writeMcbs(); carry(false); return true;
		case 0x4A: {   // resize: fails with the largest possible size when the next block is in the way
			const bool program = c.es == kPspSeg;
			if (!program && !blocks.count(c.es)) { error(9); return true; }
			uint32_t limit = kTopSeg;
			const auto next = program ? blocks.begin() : blocks.upper_bound(c.es);
			if (next != blocks.end()) limit = uint32_t(next->first) - 1;
			if (uint32_t(c.es) + c.bx > limit) { c.bx = uint16_t(limit - c.es); error(8); return true; }
			if (program) nextFree = uint16_t(c.es + c.bx); else blocks[c.es] = c.bx;
			writeMcbs();
			carry(false);
			return true;
		}
		case 0x4B: {   // exec: the child replaces the parent (FOD never needs it back); video memory stays as it is
			const std::string name = readName(c.ds, c.dx);
			std::string path = find(gameDir, name);
			if (path.empty()) path = find(gameDir, name + ".EXE");
			if (path.empty()) { error(2); return true; }
			std::fprintf(stderr, "exec %s\n", name.c_str());
			for (auto &f : files) std::fclose(f.second);
			files.clear();
			boot(path);
			return true;
		}
		case 0x4C: std::fprintf(stderr, "exit %d\n", al); exited = true; c.halted = true; return true;
		default: std::fprintf(stderr, "int 21h AH=%02X unhandled at %04X:%04X\n", ah, c.cs, c.ip); carry(true); return true;
		}
	}

	void setDac(int index, uint8_t r, uint8_t g, uint8_t b) { dac[index & 255] = {uint8_t(r & 63), uint8_t(g & 63), uint8_t(b & 63)}; }

	bool interrupt(int n) {
		x86::Cpu &c = cpu;
		const uint8_t ah = uint8_t(c.ax >> 8), al = uint8_t(c.ax);
		switch (n) {
		case 0x10:
			if (ah == 0) {
				videoMode = al & 0x7F;
				std::fprintf(stderr, "video mode %02Xh\n", videoMode);
				std::memset(ega.planes, 0, sizeof ega.planes);
				std::memset(&c.mem[0xB8000], 0, 0x8000);
				vga.fill(0);
			} else if (ah == 0x05) {                  // display page (EGA 640x200: 16 KB pages)
				const uint16_t start = uint16_t(al * 0x4000);
				ega.crtc[0xC] = uint8_t(start >> 8); ega.crtc[0xD] = uint8_t(start);
			} else if (ah == 0x0B) {
				if ((c.bx >> 8) == 0) cgaSelect = (cgaSelect & 0x20) | (c.bx & 0x1F);
				else cgaSelect = (cgaSelect & ~0x20) | ((c.bx & 1) << 5);
			} else if (c.ax == 0x1012) {
				for (int i = 0; i < c.cx; ++i) {
					const uint16_t p = uint16_t(c.dx + 3 * i);
					setDac(c.bx + i, c.rb(c.es, p), c.rb(c.es, uint16_t(p + 1)), c.rb(c.es, uint16_t(p + 2)));
				}
			} else if (ah == 0x0F) {
				c.ax = uint16_t((80 << 8) | videoMode);
			} else std::fprintf(stderr, "int 10h AX=%04X ignored\n", c.ax);
			return true;
		case 0x16:
			if (ah == 0) { if (keys.empty()) waitKey(); else { c.ax = keys.front(); keys.pop_front(); idlePolls = 0; } }
			else if (ah == 1) { if (keys.empty()) { c.setFlag(x86::ZF, true); polled(); } else { c.setFlag(x86::ZF, false); c.ax = keys.front(); } }
			else c.ax = 0;
			return true;
		case 0x1A: if (ah == 0) { c.dx = c.rw(0x40, 0x6C); c.cx = c.rw(0x40, 0x6E); c.ax &= 0xFF00; } return true;
		case 0x33: if (c.ax == 0) c.ax = 0; return true;   // no mouse
		case 0x20: exited = true; c.halted = true; return true;
		case 0x21: return dosCall();
		default: return false;
		}
	}

	std::string run(uint64_t maxSteps) {
		needKey = false;
		idlePolls = 0;
		const uint64_t end = cpu.steps + maxSteps;
		while (cpu.steps < end) {
			if (!cpu.step()) return cpu.fault.empty() ? (exited ? "exit" : "halt") : cpu.fault;
			if (needKey) return "key";
			if (cpu.steps >= nextTick) {                // IRQ0, about 18.2 Hz at 1M instructions a second
				nextTick = cpu.steps + 55000;
				const uint32_t t = (uint32_t(cpu.rw(0x40, 0x6C)) | (uint32_t(cpu.rw(0x40, 0x6E)) << 16)) + 1;
				cpu.ww(0x40, 0x6C, uint16_t(t)); cpu.ww(0x40, 0x6E, uint16_t(t >> 16));
				if (cpu.flag(x86::IF)) cpu.interrupt(8, false);
			}
			if (!watches.empty() && watches.count(x86::Cpu::lin(cpu.cs, cpu.ip)))   // near entry: return offset, then arguments
				std::printf("watch %04X:%04X ret=%04X args=%d,%d ax=%d var22=%d var30=%d\n", cpu.cs, cpu.ip, cpu.rw(cpu.ss, cpu.sp),
				            int16_t(cpu.rw(cpu.ss, uint16_t(cpu.sp + 2))), int16_t(cpu.rw(cpu.ss, uint16_t(cpu.sp + 4))), int16_t(cpu.ax),
				            int16_t(cpu.rw(cpu.ss, uint16_t(cpu.bp - 0x22))), int16_t(cpu.rw(cpu.ss, uint16_t(cpu.bp - 0x30))));
			if (!texts.empty() && texts.count(x86::Cpu::lin(cpu.cs, cpu.ip))) {   // near entry, a far string as the first argument
				const uint16_t off = cpu.rw(cpu.ss, uint16_t(cpu.sp + 2)), seg = cpu.rw(cpu.ss, uint16_t(cpu.sp + 4));
				std::string t;
				for (uint16_t i = 0; i < 200; ++i) {
					const uint8_t ch = cpu.rb(seg, uint16_t(off + i));
					if (!ch) break;
					t += ch == '\r' ? std::string("\\r") : std::string(1, char(ch));
				}
				std::printf("text ret=%04X %s\n", cpu.rw(cpu.ss, cpu.sp), t.c_str());
			}
			if (!breaks.empty() && breaks.count(x86::Cpu::lin(cpu.cs, cpu.ip))) return "bp";
		}
		return "steps";
	}

	// The visible picture as RGB, at the resolution of the video mode.
	shared::Image screenshot() {
		static const uint32_t ega16[16] = {0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
		                                   0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff};
		const int width = videoMode == 0x0E ? 640 : 320;
		shared::Image img(width, 200);
		for (int y = 0; y < 200; ++y)
			for (int x = 0; x < width; ++x) {
				uint32_t rgb = 0;
				switch (videoMode) {
				case 0x04: case 0x05: {
					const uint8_t b = cpu.mem[0xB8000 + (y & 1) * 0x2000 + (y >> 1) * 80 + (x >> 2)];
					const int v = (b >> (6 - 2 * (x & 3))) & 3;
					const int bright = (cgaSelect & 0x10) ? 8 : 0, pal1 = (cgaSelect >> 5) & 1;
					rgb = ega16[v == 0 ? (cgaSelect & 15) : v * 2 + pal1 + bright];
					break;
				}
				case 0x09: {
					const uint8_t b = cpu.mem[0xB8000 + (y & 3) * 0x2000 + (y >> 2) * 160 + (x >> 1)];
					rgb = ega16[(x & 1) ? b & 15 : b >> 4];
					break;
				}
				case 0x0D: case 0x0E: {
					const size_t start = (size_t(ega.crtc[0xC]) << 8) | ega.crtc[0xD];
					const size_t off = (start + size_t(y) * size_t(width / 8) + size_t(x >> 3)) & 0xFFFF;
					int col = 0;
					for (int p = 0; p < 4; ++p) col |= ((ega.planes[p][off] >> (7 - (x & 7))) & 1) << p;
					rgb = ega16[col];
					break;
				}
				case 0x13: {
					const auto &d = dac[vga[size_t(y) * 320 + size_t(x)]];
					rgb = uint32_t((d[0] * 255 / 63) << 16 | (d[1] * 255 / 63) << 8 | (d[2] * 255 / 63));
					break;
				}
				default: break;
				}
				img.set(x, y, {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)});
			}
		return img;
	}

	// Selects the video mode the game will use: byte 6 of the save files (Disk1::gfxMode), patched in the save directory.
	void selectGfx(uint8_t mode) {
		for (const char *name : {"DISK1", "DISK2", "DISK3"}) {
			const std::string copy = saveDir + "/" + name, original = find(gameDir, name);
			if (find(saveDir, name).empty()) { if (original.empty()) continue; fs::copy_file(original, copy); }
			FILE *f = std::fopen(find(saveDir, name).c_str(), "r+b");
			if (!f) continue;
			std::fseek(f, 6, SEEK_SET);
			std::fputc(mode, f);
			std::fclose(f);
		}
	}
};

bool parseAddr(const char *s, uint16_t &seg, uint16_t &off) {
	unsigned a = 0, b = 0;
	if (std::sscanf(s, "%x:%x", &a, &b) != 2) return false;
	seg = uint16_t(a); off = uint16_t(b);
	return true;
}

} // namespace

int main(int argc, char **argv) {
	if (argc < 5) { std::fprintf(stderr, "usage: fodemu <exe> <gamedir> <savedir> <commands...>\n"); return 1; }
	try {
		auto dos = std::make_unique<Dos>(argv[2], argv[3]);
		dos->boot(argv[1]);
		x86::Cpu &c = dos->cpu;
		uint16_t anyKey = 0x3920;
		for (int i = 4; i < argc; ++i) {
			const std::string cmd = argv[i];
			const bool one = i + 1 < argc, two = i + 2 < argc;
			if (cmd == "gfx" && one) dos->selectGfx(uint8_t(std::atoi(argv[++i])));
			else if (cmd == "run" && one) {
				const std::string why = dos->run(uint64_t(std::atof(argv[++i]) * 1e6));
				std::printf("run: %s at %04X:%04X (%llu steps)\n", why.c_str(), c.cs, c.ip, (unsigned long long)c.steps);
			} else if (cmd == "finish" && one) {
				std::string why;
				for (int n = std::atoi(argv[++i]); n > 0 && why != "bp"; --n) {
					why = dos->run(5000000);
					if (why == "key") dos->keys.push_back(n % 2 ? anyKey : uint16_t(0x3920));   // space for messages, anyKey for menus
				}
				std::printf("finish: %s\n", why.c_str());
			} else if (cmd == "anykey" && one) anyKey = uint16_t(std::strtoul(argv[++i], nullptr, 16));   // what finish presses
			else if (cmd == "key" && one) dos->keys.push_back(uint16_t(std::strtoul(argv[++i], nullptr, 16)));
			else if (cmd == "keyrep" && two) {
				const uint16_t k = uint16_t(std::strtoul(argv[++i], nullptr, 16));
				for (int n = std::atoi(argv[++i]); n > 0; --n) dos->keys.push_back(k);
			} else if (cmd == "type" && one) { for (char ch : std::string(argv[++i])) dos->keys.push_back(uint16_t(uint8_t(ch))); }
			else if (cmd == "log") dos->logDos = true;   // print every DOS call
			else if (cmd == "idle" && one) dos->detectIdle = std::string(argv[++i]) == "on";
			else if (cmd == "shot" && one) dos->screenshot().writePng(argv[++i]);
			else if (cmd == "dump" && one) {   // the whole 1 MB address space
				FILE *f = std::fopen(argv[++i], "wb");
				if (f) { std::fwrite(c.mem, 1, size_t(1) << 20, f); std::fclose(f); }
			} else if (cmd == "regs") {
				std::printf("AX=%04X BX=%04X CX=%04X DX=%04X SI=%04X DI=%04X BP=%04X SP=%04X CS=%04X DS=%04X ES=%04X SS=%04X IP=%04X\n",
				            c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp, c.sp, c.cs, c.ds, c.es, c.ss, c.ip);
			} else if (cmd == "bp" && one) {
				uint16_t s, o;
				if (parseAddr(argv[++i], s, o)) dos->breaks.insert(x86::Cpu::lin(s, o));
			} else if (cmd == "text" && one) {
				uint16_t s, o;
				if (parseAddr(argv[++i], s, o)) dos->texts.insert(x86::Cpu::lin(s, o));
			} else if (cmd == "watch" && one) {
				uint16_t s, o;
				if (parseAddr(argv[++i], s, o)) dos->watches.insert(x86::Cpu::lin(s, o));
			} else if (cmd == "trace" && one) {
				for (int n = std::atoi(argv[++i]); n > 0; --n) {
					std::printf("%04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X si=%04X di=%04X\n", c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.si, c.di);
					if (!c.step()) break;
				}
			} else if (cmd == "peek" && two) {
				uint16_t s, o;
				if (!parseAddr(argv[++i], s, o)) continue;
				const int len = std::atoi(argv[++i]);
				for (int j = 0; j < len; ++j) {
					if (j % 16 == 0) std::printf("%s%04X:%04X:", j ? "\n" : "", s, uint16_t(o + j));
					std::printf(" %02X", c.rb(s, uint16_t(o + j)));
				}
				std::printf("\n");
			} else if (cmd == "poke" && two) {
				uint16_t s, o;
				if (!parseAddr(argv[++i], s, o)) continue;
				c.wb(s, o, uint8_t(std::strtoul(argv[++i], nullptr, 16)));
			} else { std::fprintf(stderr, "unknown command %s\n", cmd.c_str()); return 1; }
		}
	} catch (const std::exception &e) {
		std::fprintf(stderr, "error: %s\n", e.what());
		return 1;
	}
	return 0;
}
