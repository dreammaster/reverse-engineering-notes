#include "gateway/screen.h"

namespace GW {

namespace {

inline uint16_t rotateLeft(uint16_t v, unsigned n) {
	n &= 15;
	return n ? (uint16_t)((v << n) | (v >> (16 - n))) : v;
}

/** one horizontal line of the interior of a rectangle */
inline void span(ScreenState &s, ScreenDriver &d, uint16_t left, uint16_t right, uint16_t y) {
	d.drawLine(s, left, y, right, y);
}

/** the interior: the solid colour of the pattern, or the pattern - 8 rows repeating, the bits rotated so that the pattern is anchored to the screen */
void fillInterior(ScreenState &s, ScreenDriver &d, uint16_t left, uint16_t top, uint16_t right, uint16_t bottom) {
	const uint16_t savedColor = s.penColor, savedBits = s.patternBits, savedWidth = s.lineWidth;
	s.penColor = s.patternColor;
	s.lineWidth = 1;
	if (s.patternIndex == 0) {
		s.patternBits = 0xFFFF;
		uint16_t y = top;                                     // (the original tests after the first line, with unsigned numbers: a top of -1 draws line -1, 0, 1 ...)
		do
			span(s, d, left, right, y);
		while (++y <= bottom);
	} else {
		const uint8_t *rows = d.pattern(s.patternIndex);
		const unsigned shift = left & 7;
		unsigned row = top & 7;
		uint16_t y = top;
		do {
			if (s.patternTransparent != 1) {                    // the background first, in the background colour
				s.patternBits = 0xFFFF;
				s.penColor = s.backColor;
				span(s, d, left, right, y);
				s.penColor = s.patternColor;
			}
			s.patternBits = rotateLeft((uint16_t)(rows[row] * 0x101), shift);
			span(s, d, left, right, y);
			row = (row + 1) & 7;
		} while (++y <= bottom);
	}
	s.penColor = savedColor;
	s.patternBits = savedBits;
	s.lineWidth = savedWidth;
}

/** the outline: the four sides, each extended by half the line width at its ends so that the corners join */
void drawOutline(ScreenState &s, ScreenDriver &d, uint16_t left, uint16_t top, uint16_t right, uint16_t bottom) {
	s.drawEnabled = 0;
	const uint16_t half = (uint16_t)(s.lineWidth >> 1);
	d.drawLine(s, left, top, left, bottom);
	d.drawLine(s, (uint16_t)(left - half), bottom, (uint16_t)(right + half), bottom);
	d.drawLine(s, right, bottom, right, top);
	d.drawLine(s, (uint16_t)(right + half), top, (uint16_t)(left - half), top);
}

} // namespace

uint16_t screenFillRect(ScreenState &s, ScreenDriver &d, uint16_t left, uint16_t top, uint16_t right, uint16_t bottom, int16_t flags) {
	bool outline = true;
	if (flags >= 2) {
		if ((int16_t)(bottom - top) > 0)
			fillInterior(s, d, left, top, right, bottom);
		outline = (flags & 1) != 0;
	}
	if (outline)
		drawOutline(s, d, left, top, right, bottom);
	s.drawEnabled = 1;
	return 0;
}

uint16_t screenDrawLine(ScreenState &s, ScreenDriver &d, uint16_t x, uint16_t y) {
	const uint16_t x0 = s.penX, y0 = s.penY;
	s.penX = x;
	s.penY = y;
	return d.drawLine(s, x0, y0, x, y);
}

uint16_t screenPlot(ScreenState &s, ScreenDriver &d, uint16_t x, uint16_t y, uint16_t value) {
	if (s.clipEnabled == 1) {
		const int16_t sx = (int16_t)x, sy = (int16_t)y;
		if (sx < s.clipLeft || sy < s.clipTop || sx > s.clipRight || sy > s.clipBottom)
			return 0;
	}
	return d.plot(s, x, y, value);
}

} // namespace GW
