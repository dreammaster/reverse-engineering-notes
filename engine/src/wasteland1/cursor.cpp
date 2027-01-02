#include "wasteland1/cursor.h"

namespace wl {
namespace {

constexpr uint16_t screenAt = 0x7D31, under = 0x7D33, shapes = 0x7E0B, mouseX = 0x7DF9, mouseY = 0x7DFB,
                   shown = 0x8DCB, shape = 0x8DCD, present = 0x8DDB;

void out(Machine &m, uint16_t port, uint8_t v) {
	Ega &e = m.ega;
	if (port == 0x3C4) e.seqIdx = uint8_t(v & 31);
	else if (port == 0x3C5 && e.seqIdx == 2) e.mapMask = v;
	else if (port == 0x3CE) e.gcIdx = uint8_t(v & 15);
	else if (port == 0x3CF) e.gc[e.gcIdx & 15] = v;
}
uint8_t vread(Machine &m, uint16_t at) { return m.ega.read(0xA0000u + at); }
void vwrite(Machine &m, uint16_t at, uint8_t v) { m.ega.write(0xA0000u + at, v); }

} // namespace

void drawMouseCursor(Machine &m) {
	uint16_t at = uint16_t((m.d16(mouseX) >> 3) + m.d16(mouseY) * 40);
	m.setD16(screenAt, at);
	out(m, 0x3CE, 4);
	out(m, 0x3C4, 2);
	uint16_t image = uint16_t(shapes + (m.d16(shape) << 8));
	const int shift = m.d8(mouseX) & 7;
	uint16_t save = under;
	for (int plane = 0; plane < 4; ++plane) {
		out(m, 0x3CF, uint8_t(plane));
		out(m, 0x3C5, uint8_t(1 << plane));
		for (int row = 0; row < 16; ++row) {
			const uint8_t first = vread(m, at), second = vread(m, uint16_t(at + 1));
			m.d8(save++) = first;
			m.d8(save++) = second;
			// the two bytes as one big endian word: mask out the cursor's outline, then add the plane's pixels
			uint16_t value = uint16_t((first << 8) | second);
			const uint16_t mask = m.d16(image);
			image = uint16_t(image + 2);
			value &= uint16_t(~(mask >> shift));
			const uint16_t pixels = m.d16(image);
			value |= uint16_t(pixels >> shift);
			vwrite(m, at, uint8_t(value >> 8));
			vwrite(m, uint16_t(at + 1), uint8_t(value));
			// the third byte takes what the shift pushed out
			uint8_t third = vread(m, uint16_t(at + 2));
			m.d8(save++) = third;
			third &= uint8_t(~uint8_t(uint16_t((mask & 0xFF) << 8) >> shift));
			const uint8_t low = m.d8(image);
			image = uint16_t(image + 2);
			third |= uint8_t(uint16_t(low << 8) >> shift);
			vwrite(m, uint16_t(at + 2), third);
			at = uint16_t(at + 40);
		}
		at = uint16_t(at - 640);
	}
}

void eraseMouseCursor(Machine &m) {
	uint16_t at = m.d16(screenAt);
	if (at == 0xFFFF) return;
	uint16_t save = under;
	out(m, 0x3C4, 2);
	for (int plane = 0; plane < 4; ++plane) {
		out(m, 0x3C5, uint8_t(1 << plane));
		for (int row = 0; row < 16; ++row, at = uint16_t(at + 40))
			for (int i = 0; i < 3; ++i) vwrite(m, uint16_t(at + i), m.d8(save++));
		at = m.d16(screenAt);
	}
	m.setD16(screenAt, 0xFFFF);
}

void moveMouseCursor(Machine &m) {
	if (m.d8(present) != 0) {
		eraseMouseCursor(m);
		drawMouseCursor(m);
	}
	m.setD16(shown, 1);
}

void hideMouseCursor(Machine &m, uint8_t left, uint8_t top, uint8_t right, uint8_t bottom) {
	if (m.d8(present) == 0 || m.d16(shown) == 0) return;
	const uint8_t column = uint8_t(m.d16(mouseX) >> 3), line = m.d8(mouseY);
	if (column > right || uint8_t(column + 2) < left || line > bottom || uint8_t(line + 15) < top) return;
	m.setD16(shown, 0);
	eraseMouseCursor(m);
}

void showMouseCursor(Machine &m) {
	if (m.d8(present) == 0 || m.d16(shown) != 0) return;
	m.setD16(shown, 1);
	drawMouseCursor(m);
}

} // namespace wl
