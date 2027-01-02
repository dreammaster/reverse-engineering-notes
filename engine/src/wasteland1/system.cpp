#include "wasteland1/system.h"
#include "wasteland1/exe.h"
#include "wasteland1/host.h"
#include "wasteland1/mainloop.h"
#include "wasteland1/mouse.h"
#include <cstring>
#include <stdexcept>
#include <string>

namespace wl {
namespace {

constexpr uint32_t codeLinear = 0x10000;
constexpr uint16_t gfxSegment = 0x2AE2, gfxSegmentAt = 0x9165, lineStarts = 0x8DF9;
constexpr uint32_t gfx = uint32_t(gfxSegment) << 4;

std::string name(Machine &m, uint16_t at) {
	std::string s;
	for (uint16_t i = 0; i < 80 && m.d8(uint16_t(at + i)); ++i) s += char(m.d8(uint16_t(at + i)));
	return s;
}
void load(Machine &m, uint16_t nameAt, uint32_t to, uint16_t count) {
	if (!loadHostFile(m, name(m, nameAt), to, count)) throw std::runtime_error("cannot open " + name(m, nameAt));
}

} // namespace

void loadProgram(Machine &m, const Bytes &image) {
	if (image.size() > 2 && image[0] == 'M' && image[1] == 'Z') {   // WL.EXE itself: unpack it
		const ExeImage exe = loadExePack(image, codeLinear >> 4);
		std::memcpy(&m.mem[codeLinear], exe.image.data(), exe.image.size());
	} else {
		std::memcpy(&m.mem[codeLinear], image.data(), image.size());
	}
}

void setVideoMode(Machine &m, bool graphics) {
	if (!graphics) return;
	for (uint16_t i = 0; i < 200; ++i) m.setD16(uint16_t(lineStarts + i * 2), uint16_t(i * 40));
	const uint32_t copy = (uint32_t(m.d16(gfxSegmentAt)) << 4) + 0xDFE0;
	std::memcpy(&m.mem[copy], &m.mem[kDsLinear + lineStarts], 400);
}

void startGame(Machine &m) {
	m.setD16(gfxSegmentAt, gfxSegment);
	m.setD16(0x472F, 0x4731);   // the read buffer
	m.setD16(0x472D, 0x5931);   // the picture buffer
	m.d8(0x92F4) = 2;           // the default drive
	load(m, 0x9204, kDsLinear + 0x92F1, 2);   // INFO
	m.d8(0xA414) = 1;           // installed on a hard disk: the game files are read as files
	m.d8(0x9167) = m.d8(0x92F2);
	load(m, 0x91C5, codeLinear, 0x2000);          // WLA.BIN
	load(m, 0x91CD, gfx + 0xB4E0, 0x1580);        // COLORF.FNT
	load(m, 0x91FA, gfx + 0x920, 0x4800);         // TITLE.PIC, each line XORed with the one above
	for (uint32_t i = 0; i < 0x23B8 * 2; i += 2) {
		m.mem[gfx + 0x920 + 144 + i] ^= m.mem[gfx + 0x920 + i];
		m.mem[gfx + 0x920 + 145 + i] ^= m.mem[gfx + 0x920 + i + 1];
	}
	load(m, 0x91D8, kDsLinear + 0x7E0B, 0x7E0);   // CURS
	load(m, 0x91DD, gfx + 0x420, 0x500);          // IC0_9.WLF
	load(m, 0x91E7, gfx + 0xDA60, 0x500);         // MASKS.WLF
	load(m, 0x91F1, gfx + 0x100, 0x320);          // TRANSTBL
	setVideoMode(m, true);
	if (m.input.mouseEnabled) {
		m.d8(0x8DDB) = 1;
		m.input.rangeMaxX = 0x130;
		m.input.rangeMaxY = 0xC1;
		uint8_t al = 0;
		pollMouse(m, al);
	}
	try {
		titleView(m);
	} catch (const ExitProgram &) {
	}
	setVideoMode(m, false);
}

} // namespace wl
