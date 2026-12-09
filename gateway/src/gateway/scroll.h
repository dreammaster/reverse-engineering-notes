/* Scrolling a rectangle of the screen up by some pixel rows: the readable form of the text window scroller sub_23162 (0x23162) of the original.
 *
 * The rectangle is given in pixels; the bytes of its rows are moved up and the freed rows at the bottom are cleared to 0.  How the rows lie in video memory depends on the
 * card the game found: EGA planar (80 or 100 bytes per row; the bytes of the four planes are moved together by the latches of the card), CGA (two banks for the even and
 * odd rows) or 320 pixels of one byte (mode 13h).  The code has no connection to the emulated machine: the memory is a ScrollTarget.
 */
#ifndef GATEWAY_SCROLL_H
#define GATEWAY_SCROLL_H

#include <stdint.h>

namespace GW {

enum ScrollLayout { kScrollCga, kScrollPlanar80, kScrollLinear320, kScrollPlanar100 };

/** the video memory (a 64K segment: offsets wrap around) */
class ScrollTarget {
public:
	virtual ~ScrollTarget() {}
	virtual uint8_t read(uint16_t offset) = 0;
	virtual void write(uint16_t offset, uint8_t value) = 0;
	/** planar cards: a write now stores the latched bytes of all planes (one read and one write copy a byte of all four planes) */
	virtual void copyThroughLatches() = 0;
	/** back to the normal way to write: the bytes written are the data */
	virtual void writeNormally() = 0;
};

/** scrolls the rectangle (left, top) - (right, bottom) up by lines rows; origin is the offset of the pixel (left, top) */
void scrollUp(ScrollLayout layout, int16_t lines, int16_t left, int16_t top, int16_t right, int16_t bottom, uint16_t origin, ScrollTarget &target);

} // namespace GW

#endif
