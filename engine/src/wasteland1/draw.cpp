#include "wasteland1/draw.h"
#include "wasteland1/ending.h"
#include "wasteland1/legacy.h"
#include <array>
#include <utility>

namespace wl {
namespace {

constexpr uint16_t tileSegment = 0x9165;   // ds: the segment with the tiles and the title picture
constexpr uint16_t lineStarts = 0x8DF9;    // ds: screen offset of every line

void hideCursor(Machine &m, uint16_t bx, uint16_t cx) {   // 10EBE: if it is over the rectangle
	X86Regs x;
	x.setBx(bx);
	x.setCx(cx);
	legacy::call(m, 0x0EBE, x);
}
void showCursor(Machine &m) {
	X86Regs x;
	legacy::call(m, 0x0EFA, x);
}

// selects a plane for writing (sequencer map mask) and reading (graphics controller)
void setPlane(Machine &m, int p) {
	m.ega.seqIdx = 2;
	m.ega.gcIdx = 4;
	m.ega.mapMask = uint8_t(1 << p);
	m.ega.gc[4] = uint8_t(p);
}
uint8_t vread(Machine &m, uint16_t at) { return m.ega.read(0xA0000u + at); }
void vwrite(Machine &m, uint16_t at, uint8_t v) { m.ega.write(0xA0000u + at, v); }

// four bytes of packed pixels (high nibble first) as one byte of each plane
std::array<uint8_t, 4> toPlanes(const uint8_t (&packed)[4]) {
	std::array<uint8_t, 4> out = {0, 0, 0, 0};
	for (int pixel = 0; pixel < 8; ++pixel) {
		const uint8_t colour = uint8_t(pixel & 1 ? packed[pixel / 2] & 15 : packed[pixel / 2] >> 4);
		for (int p = 0; p < 4; ++p) out[size_t(p)] = uint8_t((out[size_t(p)] << 1) | ((colour >> p) & 1));
	}
	return out;
}

// `groups` x 8 pixels on `lines` lines of packed pixels at segment:from, to the screen
void drawPacked(Machine &m, uint32_t from, uint16_t at, int groups, int lines) {
	m.ega.seqIdx = 2;
	for (int y = 0; y < lines; ++y, at = uint16_t(at + 40 - groups))
		for (int x = 0; x < groups; ++x, ++at, from += 4) {
			const uint8_t packed[4] = {m.mem[from], m.mem[from + 1], m.mem[from + 2], m.mem[from + 3]};
			const auto planes = toPlanes(packed);
			for (int p = 0; p < 4; ++p) {
				m.ega.mapMask = uint8_t(1 << p);
				vwrite(m, at, planes[size_t(p)]);
			}
		}
}

// every animation list starts again: its first delay
void restartAnimation(Machine &m) {
	uint16_t i = 0;
	do {
		uint16_t at = m.d16(uint16_t(0x8FC0 + i * 2));
		const uint8_t delay = m.d8(at++);
		m.setD16(uint16_t(0x8FCA + i * 2), at);
		m.d8(uint16_t(0x8FBB + i)) = delay;
	} while (++i != m.d16(0x8FB9));
}

// true when map drawing is off for the line being drawn
bool drawingSuppressed(Machine &m) { return m.d8(0x8DD9) != 0 && m.d8(0x4686) < 112; }

// The 16 x 16 tile at ds:4685/4686 is cut at the window edges: the first and last column show one half,
// line 0 only the lower rows (from row `firstRow`), line 128 only the upper eight.
struct TileClip {
	uint16_t screen;
	int skip, width;   // the byte of each row that shows first, and how many
	bool top, bottom;
};
TileClip tileClip(Machine &m) {
	const uint8_t column = m.d8(0x4685), line = m.d8(0x4686);
	TileClip c;
	c.screen = uint16_t(m.d16(uint16_t(lineStarts + line * 2)) + column);
	c.skip = column == 0 ? 1 : 0;
	c.width = column == 0 || column == 36 ? 1 : 2;
	c.top = line == 0;
	c.bottom = line == 128;
	c.screen = uint16_t(c.screen + c.skip);
	return c;
}

} // namespace

void swapTiles(Machine &m, uint8_t a, uint8_t b) {
	const uint32_t base = uint32_t(m.d16(tileSegment)) << 4;
	auto swap = [&](uint16_t x, uint16_t y, int count) {
		for (int i = 0; i < count; ++i) std::swap(m.mem[base + uint16_t(x + i)], m.mem[base + uint16_t(y + i)]);
	};
	swap(uint16_t(a * 128 + 0x420), uint16_t(b * 128 + 0x420), 128);
	// the first ten are sprites: the mask goes with the image (exchanged with a spare slot)
	if (a >= 10 && b >= 10) return;
	swap(uint16_t(0xDA60 + (a < 10 ? a : b) * 32), 0xDF60, 32);
}

void drawEndingPortrait(Machine &m) {
	const uint32_t base = uint32_t(m.d16(tileSegment)) << 4;
	for (int y = 0; y < 104; ++y) drawPacked(m, base + 0x920 + uint32_t(y * 144), uint16_t(321 + y * 40), 13, 1);
	m.mem[base + 0xE192] = m.mem[base + 0xE193] = m.mem[base + 0xE194] = 0;
}

void drawEndingPatch(Machine &m, uint16_t record) {
	const uint32_t base = uint32_t(m.d16(tileSegment)) << 4;
	const uint16_t at = uint16_t(321 + (m.mem[base + record] | (m.mem[base + uint16_t(record + 1)] << 8)));
	m.ega.gcIdx = 4;
	drawPacked(m, base + uint16_t(record + 2), at, 1, 1);
}

void convertTiles(Machine &m) {
	const uint32_t base = uint32_t(m.d16(tileSegment)) << 4;
	uint16_t from = 0x2F60, to = 0x920;
	for (int tile = 0; tile < 163; ++tile, to = uint16_t(to + 96))
		for (int i = 0; i < 32; ++i, ++to, from = uint16_t(from + 4)) {
			uint8_t packed[4];
			for (int k = 0; k < 4; ++k) packed[k] = m.mem[base + uint16_t(from + k)];
			const auto planes = toPlanes(packed);
			for (int p = 0; p < 4; ++p) m.mem[base + uint16_t(to + p * 32)] = planes[size_t(p)];
		}
}

void drawTitlePicture(Machine &m) {
	hideCursor(m, 0x0108, 0x2487);
	drawPacked(m, (uint32_t(m.d16(tileSegment)) << 4) + 0x920, 321, 36, 128);
	// its loop counters live in that segment and end at 0
	const uint32_t base = uint32_t(m.d16(tileSegment)) << 4;
	m.mem[base + 0xE192] = m.mem[base + 0xE193] = m.mem[base + 0xE194] = 0;
	showCursor(m);
}

void drawLocationPicture(Machine &m, uint16_t from) {
	hideCursor(m, 0x0108, uint16_t(0x0108 + 0xB53));
	drawPacked(m, kDsLinear + from, 321, 12, 84);
	m.setD16(0x8FB3, 0);
	m.setD16(0x8FB5, 0);
	restartAnimation(m);
}

void setupAnimation(Machine &m, uint8_t picture) {
	uint16_t from = picture == 52 ? 0 : 0x2700;
	constexpr uint16_t length = 0x8FB7, delays = 0x909C;
	auto take = [&](uint16_t to, uint16_t n) {
		for (uint16_t i = 0; i != n; ++i) m.d8(to++) = m.d8(from++);
	};
	// the delay lists: 0xFF terminated, one per part of the picture that moves
	take(length, 2);
	take(delays, m.d16(length));
	const uint16_t rest = from;
	uint16_t n = m.d16(length), at = delays, list = 0;
	m.setD16(0x8FC0, at);
	do {
		list = uint16_t(list + 2);
		uint8_t b;
		do {
			b = m.d8(at++);
			--n;
		} while (b != 0xFF);
		m.setD16(uint16_t(0x8FC0 + list), at);
	} while (n != 0);
	m.setD16(0x8FB9, uint16_t(list >> 1));
	// the frames: 0xFFFF terminated runs of (position and length, the changed pixels)
	from = rest;
	take(length, 2);
	n = m.d16(length);
	uint16_t frame = 0;
	at = from;
	m.setD16(0x8FD4, at);
	do {
		frame = uint16_t(frame + 2);
		for (;;) {
			const uint16_t run = m.d16(at);
			at = uint16_t(at + 2);
			n = uint16_t(n - 2);
			if (run == 0xFFFF) break;
			const uint16_t bytes = uint16_t((run >> 12) + 1);
			at = uint16_t(at + bytes);
			n = uint16_t(n - bytes);
		}
		m.setD16(uint16_t(0x8FD4 + frame), at);
	} while (n != 0);
	restartAnimation(m);
}

void animateLocation(Machine &m) {
	const uint8_t tick = m.mem[0x46C];
	if (tick == m.d8(0x9164)) return;
	m.d8(0x9164) = tick;
	hideCursor(m, 0x0108, uint16_t(0x0108 + 0xB53));
	m.ega.seqIdx = 2;
	m.ega.gcIdx = 4;
	constexpr uint16_t part = 0x8FB3, left = 0x8FB5;
	m.setD16(part, 0);
	do {
		const uint16_t i = m.d16(part);
		if (m.d8(uint16_t(0x8FBB + i)) != 0) {
			--m.d8(uint16_t(0x8FBB + i));
		} else {
			uint16_t at = m.d16(uint16_t(0x8FCA + i * 2));
			const uint8_t frame = m.d8(at++);
			m.setD16(uint16_t(0x8FCA + i * 2), at);
			uint16_t data = m.d16(uint16_t(0x8FD4 + uint16_t(frame * 2)));
			for (;;) {   // the runs of the frame are XORed onto the picture
				const uint16_t run = m.d16(data);
				data = uint16_t(data + 2);
				if (run == 0xFFFF) break;
				int skip = 3 - (run & 3);   // the run may start inside a group of four bytes
				m.d8(left) = uint8_t(run >> 12);
				const uint16_t position = uint16_t((run >> 2) & 0x3FF);
				uint16_t to = uint16_t(m.d16(uint16_t(0x8E09 + (position / 12) * 2)) + position % 12 + 1);
				do {
					uint8_t plane[4] = {0, 0, 0, 0};
					for (;;) {
						const uint8_t b = m.d8(data++);
						for (int pixel = 0; pixel < 2; ++pixel) {
							const uint8_t colour = uint8_t(pixel ? b & 15 : b >> 4);
							for (int p = 0; p < 4; ++p) plane[p] = uint8_t((plane[p] << 1) | ((colour >> p) & 1));
						}
						if (--skip < 0) {
							--m.d8(left);
							break;
						}
						--m.d8(left);
						if (!(m.d8(left) & 0x80)) continue;
						// the run ends here: shift what there is into place (as 16 bit pairs, like the original)
						uint16_t low = uint16_t(plane[0] | (plane[1] << 8)), high = uint16_t(plane[2] | (plane[3] << 8));
						do {
							low = uint16_t(low << 2);
							high = uint16_t(high << 2);
						} while (--skip >= 0);
						plane[0] = uint8_t(low), plane[1] = uint8_t(low >> 8), plane[2] = uint8_t(high), plane[3] = uint8_t(high >> 8);
						break;
					}
					for (int p = 0; p < 4; ++p) {
						setPlane(m, p);
						vwrite(m, to, uint8_t(vread(m, to) ^ plane[p]));
					}
					++to;
					skip = 3;
				} while (m.d8(left) != 0xFF);
			}
			at = m.d16(uint16_t(0x8FCA + i * 2));
			uint8_t delay = m.d8(at++);
			if (delay == 0xFF) {
				at = m.d16(uint16_t(0x8FC0 + i * 2));
				delay = m.d8(at++);
			}
			m.setD16(uint16_t(0x8FCA + i * 2), at);
			m.d8(uint16_t(0x8FBB + i)) = delay;
		}
		m.setD16(part, uint16_t(i + 1));
	} while (m.d16(part) != m.d16(0x8FB9));
	showCursor(m);
}

void drawTile(Machine &m, uint8_t tile) {
	if (drawingSuppressed(m)) return;
	const uint16_t corner = uint16_t(m.d8(0x4686) | (m.d8(0x4685) << 8));
	hideCursor(m, corner, uint16_t(corner + 0x10F));
	const TileClip c = tileClip(m);
	const uint32_t data = (uint32_t(m.d16(tileSegment)) << 4) + uint16_t(tile * 128 + 0x420);
	for (int p = 0; p < 4; ++p) {
		setPlane(m, p);
		for (int row = c.top ? 8 : 0; row < (c.bottom ? 8 : 16); ++row) {
			// above the window: the first line that shows is left black
			const bool blank = c.top && row == 8;
			const uint32_t from = data + uint32_t(p * 32 + row * 2 + c.skip);
			const uint16_t to = uint16_t(c.screen + row * 40);
			for (int i = 0; i < c.width; ++i) vwrite(m, uint16_t(to + i), blank ? 0 : m.mem[from + uint32_t(i)]);
		}
	}
	showCursor(m);
}

void drawSprite(Machine &m, uint8_t sprite, uint8_t background) {
	if (drawingSuppressed(m)) return;
	const uint16_t corner = uint16_t(m.d8(0x4686) | (m.d8(0x4685) << 8));
	hideCursor(m, corner, uint16_t(corner + 0x10F));
	const TileClip c = tileClip(m);
	const uint32_t base = uint32_t(m.d16(tileSegment)) << 4;
	const uint16_t image = uint16_t(sprite * 128 + 0x420), mask = uint16_t(0xDA60 + sprite * 32);
	const uint16_t under = uint16_t(background * 128 + 0x420);
	// what the original keeps in the tile segment between planes (IDB _transTbl+90h..94h)
	const uint16_t keptMask = uint16_t(mask + c.skip);
	m.mem[base + 0xE190] = uint8_t(keptMask);
	m.mem[base + 0xE191] = uint8_t(keptMask >> 8);
	m.mem[base + 0xE192] = uint8_t(c.screen);
	m.mem[base + 0xE193] = uint8_t(c.screen >> 8);
	m.mem[base + 0xE194] = m.d8(0x4686);
	for (int p = 0; p < 4; ++p) {
		setPlane(m, p);
		for (int row = c.top ? 9 : 0; row < (c.bottom ? 8 : 16); ++row) {
			const uint16_t at = uint16_t(row * 2);
			const uint16_t to = uint16_t(c.screen + row * 40);
			for (int i = 0; i < c.width; ++i) {
				// in the first column the original moves on in the sprite and its mask, but not in the background
				const uint8_t behind = m.mem[base + uint16_t(under + p * 32 + at + i)];
				const uint8_t through = m.mem[base + uint16_t(mask + at + c.skip + i)];
				const uint8_t front = m.mem[base + uint16_t(image + p * 32 + at + c.skip + i)];
				vwrite(m, uint16_t(to + i), uint8_t((behind & through) | front));
			}
		}
	}
	showCursor(m);
}

namespace {

// copies 2 * `words` bytes within the screen, one plane at a time
void copyRow(Machine &m, uint16_t from, uint16_t to, int words, int step) {
	for (int p = 0; p < 4; ++p) {
		setPlane(m, p);
		uint16_t s = from, d = to;
		for (int i = 0; i < words; ++i, s = uint16_t(s + step), d = uint16_t(d + step)) {
			const uint8_t low = vread(m, s), high = vread(m, uint16_t(s + 1));
			vwrite(m, d, low);
			vwrite(m, uint16_t(d + 1), high);
		}
	}
}
uint16_t line(Machine &m, uint16_t table, int y) { return m.d16(uint16_t(table + y * 2)); }

} // namespace

void scrollMapLeft(Machine &m) {
	hideCursor(m, 0x0108, 0x2487);
	for (int y = 8; y < 136; ++y) {
		const uint16_t row = uint16_t(line(m, lineStarts, y) + 1);
		copyRow(m, uint16_t(row + 2), row, 17, 2);
	}
}

void scrollMapRight(Machine &m) {
	hideCursor(m, 0x0108, 0x2487);
	for (int y = 8; y < 136; ++y) {
		const uint16_t row = uint16_t(line(m, lineStarts, y) + 0x21);
		copyRow(m, row, uint16_t(row + 2), 17, -2);
	}
}

void scrollMapUp(Machine &m) {
	hideCursor(m, 0x0109, 0x2487);
	// 8DD9 is the line table 16 lines back
	for (int y = 25; y < 136; ++y)
		copyRow(m, uint16_t(line(m, lineStarts, y) + 1), uint16_t(line(m, 0x8DD9, y) + 1), 18, 2);
}

void scrollMapDown(Machine &m) {
	hideCursor(m, 0x0109, 0x2487);
	// 8E19 is the line table 16 lines on
	for (int y = 119; y > 8; --y)
		copyRow(m, uint16_t(line(m, lineStarts, y) + 1), uint16_t(line(m, 0x8E19, y) + 1), 18, 2);
}

} // namespace wl
