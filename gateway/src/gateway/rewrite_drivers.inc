/* The drawing routines of the graphics library that the hardware modes share or the simple modes have: the line clipper and the pixel of the 320 pixel wide mode.  Included by rewrite.cpp
 * (inside its namespace, after rewrite_surface.inc). */

enum { kStateFunction = 0x16, kClipLine = 0x2C055, kPlotLinear = 0x2C2EB, kLinearPixelAddressEa = 0x2B5A5 };

/** which sides of the clipping rectangle a point is outside of: 1 left, 2 above, 4 right, 8 below */
unsigned clipCode(int16_t x, int16_t y) {
	const uint16_t state = kScreenStateOffset;
	unsigned code = 0;
	if (x < (int16_t)rw(kLibraryDataSegment, state + kStateClipLeft))
		code |= 1;
	if (y < (int16_t)rw(kLibraryDataSegment, state + kStateClipTop))
		code |= 2;
	if (x > (int16_t)rw(kLibraryDataSegment, state + kStateClipRight))
		code |= 4;
	if (y > (int16_t)rw(kLibraryDataSegment, state + kStateClipBottom))
		code |= 8;
	return code;
}

/** the new coordinate of a point that moves along a line to a border: from + (other - from) * moved / span (integers, truncated toward zero) */
int16_t alongLine(int16_t from, int16_t to, int16_t moved, int16_t span) {
	if (span == 0)
		return from;                                          // (the original would divide by zero)
	return (int16_t)(from + (int16_t)((int32_t)(int16_t)(to - from) * moved / span));
}

/** sub_2C055(x1, y1, x2, y2); retf 8: clips the line to the clipping rectangle (Cohen-Sutherland).  ax, bx, cx, dx = the ends of the clipped line (x1, y1, x2, y2), the carry flag is set
 *  when nothing of it is inside */
void clipLineRoutine(uint16_t) {
	int16_t y2 = (int16_t)farArg(0), x2 = (int16_t)farArg(1), y1 = (int16_t)farArg(2), x1 = (int16_t)farArg(3);
	KeepRegs keep;
	const uint16_t state = kScreenStateOffset;
	bool swapped = false, rejected = false;
	for (;;) {
		unsigned first = clipCode(x1, y1), second = clipCode(x2, y2);
		if ((first | second) == 0)
			break;
		if ((first & second) != 0) {
			rejected = true;
			break;
		}
		if ((first & 0x0F) == 0) {                          // (the first end is inside: work on the other)
			std::swap(x1, x2);
			std::swap(y1, y2);
			std::swap(first, second);
			swapped = true;
		}
		if ((first & 1) != 0) {
			const int16_t border = (int16_t)rw(kLibraryDataSegment, state + kStateClipLeft);
			y1 = alongLine(y1, y2, (int16_t)(border - x1), (int16_t)(x2 - x1));
			x1 = border;
		} else if ((first & 2) != 0) {
			const int16_t border = (int16_t)rw(kLibraryDataSegment, state + kStateClipTop);
			x1 = alongLine(x1, x2, (int16_t)(border - y1), (int16_t)(y2 - y1));
			y1 = border;
		} else if ((first & 4) != 0) {
			const int16_t border = (int16_t)rw(kLibraryDataSegment, state + kStateClipRight);
			y1 = alongLine(y1, y2, (int16_t)(border - x1), (int16_t)(x2 - x1));
			x1 = border;
		} else if ((first & 8) != 0) {
			const int16_t border = (int16_t)rw(kLibraryDataSegment, state + kStateClipBottom);
			x1 = alongLine(x1, x2, (int16_t)(border - y1), (int16_t)(y2 - y1));
			y1 = border;
		}
	}
	if (swapped) {
		std::swap(x1, x2);
		std::swap(y1, y2);
	}
	c.ax = (uint16_t)x1;
	c.bx = (uint16_t)y1;
	c.cx = (uint16_t)x2;
	c.dx = (uint16_t)y2;
	c.cf = rejected;
	returnFar(8);
}

/** sub_2C2EB(colour, y, x); retf 6: a pixel of the 320 pixel wide mode with the function of the drawing state (0 replace, 1 AND, 2 OR, 3 XOR) */
void plotLinearRoutine(uint16_t) {
	const uint8_t colour = (uint8_t)farArg(0);
	const uint16_t y = farArg(1), x = farArg(2);
	KeepRegs keep;
	c.ds = kLibraryDataSegment;
	c.ax = y;
	c.bx = x;
	callRoutine(kLinearPixelAddressEa);
	const uint8_t function = rb(kLibraryDataSegment, (uint16_t)(kScreenStateOffset + kStateFunction));
	const uint16_t segment = c.es, offset = c.bx;
	switch (function) {
	case 0: wb(segment, offset, colour); break;
	case 3: wb(segment, offset, (uint8_t)(rb(segment, offset) ^ colour)); break;
	case 1: wb(segment, offset, (uint8_t)(rb(segment, offset) & colour)); break;
	default: wb(segment, offset, (uint8_t)(rb(segment, offset) | colour)); break;
	}
	c.ax = 0;
	returnFar(6);
}

/** GW_SELFTEST=1: the clipper and the plot routine against the translated ones */
void selfTestDriverRoutines() {
	static bool done = false;
	if (done)
		return;
	done = true;
	RunComparer t;
	SelfTestRandom rng;
	const uint16_t state = kScreenStateOffset;
	for (int trial = 0; trial < 600; trial++) {
		const uint16_t left = (uint16_t)rng.next(300), top = (uint16_t)rng.next(150), right = (uint16_t)(left + rng.next(400)), bottom = (uint16_t)(top + rng.next(250));
		const uint16_t x1 = (uint16_t)((int)rng.next(1000) - 250), y1 = (uint16_t)((int)rng.next(700) - 200), x2 = (uint16_t)((int)rng.next(1000) - 250), y2 = (uint16_t)((int)rng.next(700) - 200);
		t.run("line clipper", trial, [&]() {
			ww(kLibraryDataSegment, state + kStateClipLeft, left);
			ww(kLibraryDataSegment, state + kStateClipTop, top);
			ww(kLibraryDataSegment, state + kStateClipRight, right);
			ww(kLibraryDataSegment, state + kStateClipBottom, bottom);
			const uint16_t args[4] = {y2, x2, y1, x1};
			callWithWords(kClipLine, args, 4);
			return (uint32_t)(c.ax * 7 + c.bx * 131 + c.cx * 8191 + c.dx * 65537u) ^ (c.cf ? 0x80000000u : 0);
		});
	}
	for (int trial = 0; trial < 200; trial++) {
		const uint16_t x = (uint16_t)rng.next(330), y = (uint16_t)rng.next(210), colour = (uint16_t)rng.next(256), function = (uint16_t)rng.next(4);
		t.run("320 wide pixel", trial, [&]() {
			ww(kLibraryDataSegment, state + kStateFunction, function);
			const uint16_t args[3] = {colour, y, x};
			return callWithWords(kPlotLinear, args, 3) & 0xFFFF;
		});
	}
	for (int trial = 0; trial < 500; trial++) {                      // (Screen_dispatchSpanFill in the 320 x 200 mode: solid lines of the fast routine, lines of the other write modes and patterns)
		const uint16_t x0 = (uint16_t)rng.next(330), y0 = (uint16_t)rng.next(210), colour = (uint16_t)rng.next(256);
		const uint16_t kind = (uint16_t)rng.next(10);
		const uint16_t x1 = kind == 0 ? x0 : (uint16_t)rng.next(330), y1 = kind == 1 ? y0 : (uint16_t)rng.next(210);
		const uint16_t function = kind == 2 ? (uint16_t)(1 + rng.next(3)) : 0, bits = kind == 3 ? (uint16_t)rng.next(0x10000) : 0xFFFF;
		const uint16_t clip = kind == 4 ? 1 : 0;
		t.run("320 wide line", trial, [&]() {
			ww(kLibraryDataSegment, kVideoModeOffset, 3);
			ww(kLibraryDataSegment, state, 0);
			ww(kLibraryDataSegment, state + 0x0C, colour);
			ww(kLibraryDataSegment, state + kStateFunction, function);
			ww(kLibraryDataSegment, state + kStateClipEnabled, clip);
			ww(kLibraryDataSegment, state + kStateClipLeft, 20);
			ww(kLibraryDataSegment, state + kStateClipTop, 10);
			ww(kLibraryDataSegment, state + kStateClipRight, 250);
			ww(kLibraryDataSegment, state + kStateClipBottom, 150);
			ww(kLibraryDataSegment, state + kStatePatternBits, bits);
			ww(kLibraryDataSegment, state + kStateLineWidth, 0);
			const uint16_t args[4] = {y1, x1, y0, x0};
			return callWithWords(0x2C6D1, args, 4) & 0xFFFF;
		});
	}
	fprintf(stderr, "[selftest] line clipper, 320 pixel wide plot and lines: %d cases, %d differences%c", t.cases(), t.failures(), 10);
}
