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

/** the line as the planar driver draws it: Bresenham from the left point to the right one; a horizontal line is drawn byte-wise with the pattern, anchored at its start */
void drawLinePlanar(PlanarRaster &r, uint8_t pattern, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
	if (x0 == x1) {                                           // vertical: from the upper end down
		int16_t y = y0, n = (int16_t)(y1 - y0);
		if (n < 0) {
			n = (int16_t)-n;
			y = y1;
		}
		for (int i = 0; i <= n; i++)
			r.pixel(x0, (int16_t)(y + i));
		return;
	}
	if ((int16_t)(x1 - x0) < 0) {
		int16_t t = x0; x0 = x1; x1 = t;
		t = y0; y0 = y1; y1 = t;
	}
	const int16_t dx = (int16_t)(x1 - x0);
	int16_t dy = (int16_t)(y1 - y0);
	if (dy == 0) {
		const unsigned shift = (unsigned)x0 & 7;
		r.span(y0, x0, x1, (uint8_t)((pattern >> shift) | (pattern << (8 - shift))));
		return;
	}
	const int16_t stepY = dy < 0 ? -1 : 1;
	if (dy < 0)
		dy = (int16_t)-dy;
	const bool yMajor = dy > dx;
	const int major = yMajor ? dy : dx, minor = yMajor ? dx : dy;
	int error = 2 * minor - major;
	const int stepStraight = 2 * minor, stepDiagonal = 2 * minor - 2 * major;
	int16_t x = x0, y = y0;
	for (int i = 0; i <= major; i++) {
		r.pixel(x, y);
		if (!yMajor) {
			x++;
			if (error < 0) {
				error += stepStraight;
			} else {
				error += stepDiagonal;
				y = (int16_t)(y + stepY);
			}
		} else {
			y = (int16_t)(y + stepY);
			if (error < 0) {
				error += stepStraight;
			} else {
				error += stepDiagonal;
				x++;
			}
		}
	}
}

/** rotates the line pattern one bit to the left; true when the bit that fell out of the top was set (that pixel is drawn) */
inline bool nextPatternBit(uint16_t &bits) {
	const bool set = (bits & 0x8000) != 0;
	bits = (uint16_t)((bits << 1) | (set ? 1 : 0));
	return set;
}

/** the line made of single pixels: the pattern bit of every pixel decides whether it is drawn; the first pixel only counts when the state allows drawing (the outline of a
 *  rectangle leaves the end points out so that the corners are not drawn twice) */
void drawLineGeneric(ScreenState &s, ScreenDriver &d, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
	uint16_t bits = s.patternBits;
	const uint16_t color = s.penColor;
	const bool first = s.drawEnabled == 1;
	if (y0 == y1) {
		if (x1 < x0) {
			const int16_t t = x0; x0 = x1; x1 = t;
		}
		if (first && nextPatternBit(bits))
			d.plot(s, (uint16_t)x0, (uint16_t)y0, color);
		int16_t x = x0;
		do {                                                  // (even a line of one point goes on to the next pixel)
			x++;
			if (nextPatternBit(bits))
				d.plot(s, (uint16_t)x, (uint16_t)y0, color);
		} while (x < x1);
		return;
	}
	int16_t dx = (int16_t)(x1 - x0), dy = (int16_t)(y1 - y0);
	const int16_t sx = dx == 0 ? 0 : (dx < 0 ? -1 : 1), sy = dy == 0 ? 0 : (dy < 0 ? -1 : 1);
	const uint16_t adx = (uint16_t)(dx < 0 ? -dx : dx), ady = (uint16_t)(dy < 0 ? -dy : dy);
	const uint16_t major = ady > adx ? ady : adx;
	int16_t x = x0, y = y0;
	if (first && nextPatternBit(bits))
		d.plot(s, (uint16_t)x, (uint16_t)y, color);
	uint16_t errX = 0, errY = 0;
	for (uint16_t n = (uint16_t)(major + 1); n != 0; n--) {
		errX = (uint16_t)(errX + adx);
		errY = (uint16_t)(errY + ady);
		bool step = false;
		if ((int16_t)errX > (int16_t)major) {
			step = true;
			errX = (uint16_t)(errX - major);
			x = (int16_t)(x + sx);
		}
		if ((int16_t)errY > (int16_t)major) {
			step = true;
			errY = (uint16_t)(errY - major);
			y = (int16_t)(y + sy);
		}
		if (step && nextPatternBit(bits))
			d.plot(s, (uint16_t)x, (uint16_t)y, color);
	}
}

} // namespace

/** the clipping outcode of a point: one bit for each side of the rectangle it is beyond */
static unsigned outCode(const ScreenState &s, int16_t x, int16_t y) {
	unsigned code = 0;
	if (x < s.clipLeft) code |= 1;
	if (y < s.clipTop) code |= 2;
	if (x > s.clipRight) code |= 4;
	if (y > s.clipBottom) code |= 8;
	return code;
}

/** a line from a point at the clip edge: the other coordinate is moved along the line (the original multiplies and divides with 16 bit signed numbers) */
static int16_t along(int16_t a, int16_t b, int16_t c) {
	return c == 0 ? 0 : (int16_t)((int32_t)(int16_t)a * (int16_t)b / (int16_t)c);
}

bool clipLine(const ScreenState &s, int16_t &x0, int16_t &y0, int16_t &x1, int16_t &y1) {
	bool swapped = false;
	for (;;) {
		const unsigned c0 = outCode(s, x0, y0), c1 = outCode(s, x1, y1);
		if ((c0 | c1) == 0)
			break;
		if (c0 & c1)
			return false;
		unsigned code = c0;
		if (c0 == 0) {                                        // work on the end that is outside
			int16_t t = x0; x0 = x1; x1 = t;
			t = y0; y0 = y1; y1 = t;
			code = c1;
			swapped = true;
		}
		if (code & 1) {
			y0 = (int16_t)(y0 + along((int16_t)(y1 - y0), (int16_t)(s.clipLeft - x0), (int16_t)(x1 - x0)));
			x0 = s.clipLeft;
		} else if (code & 2) {
			x0 = (int16_t)(x0 + along((int16_t)(x1 - x0), (int16_t)(s.clipTop - y0), (int16_t)(y1 - y0)));
			y0 = s.clipTop;
		} else if (code & 4) {
			y0 = (int16_t)(y0 + along((int16_t)(y1 - y0), (int16_t)(s.clipRight - x0), (int16_t)(x1 - x0)));
			x0 = s.clipRight;
		} else if (code & 8) {
			x0 = (int16_t)(x0 + along((int16_t)(x1 - x0), (int16_t)(s.clipBottom - y0), (int16_t)(y1 - y0)));
			y0 = s.clipBottom;
		}
	}
	if (swapped) {
		int16_t t = x0; x0 = x1; x1 = t;
		t = y0; y0 = y1; y1 = t;
	}
	return true;
}

uint16_t screenSpan(ScreenState &s, ScreenDriver &d, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
	if (s.clipEnabled == 1 && !clipLine(s, x0, y0, x1, y1))
		return 0;
	const LineDriverKind kind = d.lineDriver(s);
	if (kind == kLineDriverNone)
		return 0xFFFA;
	const uint16_t bits = s.patternBits;
	if (kind == kLineDriverPlanar && (s.lineWidth >> 1) == 0 && (bits == 0xFFFF || (y0 == y1 && (bits >> 8) == (bits & 0xFF)))) {
		drawLinePlanar(d.raster(s), (uint8_t)bits, x0, y0, x1, y1);
		return 0;
	}
	if (kind == kLineDriverLinear && (s.lineWidth >> 1) == 0 && bits == 0xFFFF && s.writeMode == 0) {
		d.linearLine(s, x0, y0, x1, y1);
		return 0;
	}
	drawLineGeneric(s, d, x0, y0, x1, y1);
	return 0;
}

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
