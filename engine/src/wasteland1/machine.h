#pragma once
// Native image of the memory WL.EXE works on: the 64 KB data segment (DS = 1CE2h), the 57 KB graphics buffer segment
// (2AE2h) and the EGA planes. Ports of the original routines operate on this image with the same offsets as the
// original, so a state captured from the wlemu oracle can be loaded, a ported routine run, and the result compared
// byte for byte with what the original code produced.
#include "wasteland1/ega.h"
#include "shared/bytes.h"
#include <deque>
#include "wasteland1/input.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace wl {

struct Host;

using shared::Bytes;

constexpr uint32_t kDsLinear = 0x1CE20;      // DS = 1CE2h
constexpr uint32_t kGfxLinear = 0x2AE20;     // seg003 (graphics work buffer, segment 2AE2h)
constexpr size_t kDsSize = 0xE000;
constexpr size_t kGfxSize = 0x39000 - 0x2AE20;

struct Machine {
	Bytes mem = Bytes(1 << 20, 0);
	Ega ega;
	uint16_t regs[14] = {};                  // ax cx dx bx sp bp si di es cs ss ds ip flags (as saved by wlemu)

	// BIOS-level inputs the ported routines poll (not part of the state file)
	Input input;                            // front end events (keys end up in `keys`, the mouse is read by int 33h)
	uint64_t pollLimit = 0, polls = 0;      // replay: WaitForInput at the pollLimit-th keyboard poll
	bool tickOnPoll = false;                // deterministic replays: every empty or full keyboard poll advances the game timer word ds:D150
	std::deque<uint16_t> keys;              // keyboard buffer: scancode << 8 | ascii
	std::function<void()> onIdle;           // called while a routine waits for input or time (lets the front end run)
	std::shared_ptr<Host> host;              // files, timer and speaker (host.h)
	std::function<bool(uint8_t)> onPrint;      // a byte for the printer (int 17h); false: printer fault

	// data segment accessors (offset relative to DS)
	uint8_t &d8(uint16_t off) { return mem[kDsLinear + off]; }
	uint16_t d16(uint16_t off) const { return uint16_t(mem[kDsLinear + off] | (mem[kDsLinear + off + 1] << 8)); }
	void setD16(uint16_t off, uint16_t v) { mem[kDsLinear + off] = uint8_t(v); mem[kDsLinear + off + 1] = uint8_t(v >> 8); }
	uint8_t d8(uint16_t off) const { return mem[kDsLinear + off]; }

	bool loadState(const std::string &path);   // wlemu "save" file
	bool saveState(const std::string &path) const;   // same layout (registers, 1 MB of memory, EGA)
	// Differences against another state: data segment, graphics buffer and the four planes. Prints at most `limit` lines.
	size_t diff(const Machine &other, size_t limit, bool verbose = true) const;
};

} // namespace wl
