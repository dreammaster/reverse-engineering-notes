#include "gateway/scroll.h"

namespace GW {

namespace {

/** the bytes of the rectangle's rows: the width in bytes is a trunc division by 8 of the pixels (the sign stays) */
int16_t bytesOfPixels(int16_t pixels) {
	const int16_t sign = pixels < 0 ? -1 : 0;
	int16_t n = (int16_t)((pixels ^ sign) - sign);
	n = (int16_t)(n >> 3);
	return (int16_t)((n ^ sign) - sign);
}

/** the offset of the next row of the CGA layout: even rows are in the first bank (0x2000 on), odd rows in the second (back to the first bank, one row on) */
uint16_t cgaNextRow(unsigned row) {
	return (row & 1) ? 0xE050 : 0x2000;
}

void clearBytes(ScrollTarget &t, uint16_t offset, int16_t count) {
	for (int16_t i = 0; i < count; i++)
		t.write((uint16_t)(offset + i), 0);
}

void copyBytes(ScrollTarget &t, uint16_t to, uint16_t from, int16_t count) {
	for (int16_t i = 0; i < count; i++)
		t.write((uint16_t)(to + i), t.read((uint16_t)(from + i)));
}

/** the layouts with a constant row pitch: rows - lines rows are copied from `lines` rows below, then the `lines` rows at the bottom are cleared */
void scrollPitch(ScrollTarget &t, uint16_t pitch, int16_t lines, int16_t width, int16_t rows, uint16_t origin, bool latches) {
	if (latches)
		t.copyThroughLatches();
	uint16_t row = origin;
	if (rows > 0) {
		const uint16_t shift = (uint16_t)(pitch * (uint16_t)lines);
		for (int16_t r = 0; r < rows; r++) {
			if (width > 0)
				copyBytes(t, row, (uint16_t)(row + shift), width);
			row = (uint16_t)(row + pitch);
		}
	}
	if (latches)
		t.writeNormally();
	for (int16_t r = 0; r < lines; r++) {
		if (width > 0)
			clearBytes(t, row, width);
		row = (uint16_t)(row + pitch);
	}
}

} // namespace

void scrollUp(ScrollLayout layout, int16_t lines, int16_t left, int16_t top, int16_t right, int16_t bottom, uint16_t origin, ScrollTarget &t) {
	const int16_t rows = (int16_t)(bottom - top - lines);                          // rows that move up (the others are cleared)
	switch (layout) {
	case kScrollCga: {
		const int16_t width = bytesOfPixels((int16_t)(right - left + 1));
		int16_t half = lines;                                                      // (lines / 2 rounded towards zero, as the original computes it: also for an odd number of lines
		half = (int16_t)((half - (half < 0 ? -1 : 0)) >> 1);                       //  the source is `half` bank rows below)
		const uint16_t shift = (uint16_t)(half * 0x50);
		uint16_t row = origin;
		unsigned n = 0;
		if (rows > 0)
			for (n = 0; (int16_t)n < rows; n++) {
				if (width > 0)
					copyBytes(t, row, (uint16_t)(row + shift), width);
				row = (uint16_t)(row + cgaNextRow(n));
			}
		for (int16_t i = 0; i < lines; i++) {                                      // (the banks alternate from the first row again: for an odd number of rows moved this is the original's behaviour)
			if (width > 0)
				clearBytes(t, row, width);
			row = (uint16_t)(row + cgaNextRow((unsigned)i));
		}
		break;
	}
	case kScrollPlanar80:
		scrollPitch(t, 0x50, lines, bytesOfPixels((int16_t)(right - left + 1)), rows, origin, true);
		break;
	case kScrollPlanar100:
		scrollPitch(t, 0x64, lines, bytesOfPixels((int16_t)(right - left + 1)), rows, origin, true);
		break;
	case kScrollLinear320:
		scrollPitch(t, 0x140, lines, (int16_t)(right - left + 1), rows, origin, false);
		break;
	}
}

} // namespace GW
