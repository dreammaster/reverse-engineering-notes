/* The drawing state and the front end of the original's graphics library (the "Screen" layer above the per-video-mode drivers): rectangles with a fill pattern and an
 * outline, lines from the pen position, single pixels.  This is the readable form of the assembly routines Screen_fillRect (0x2CDCE), Screen_drawLine (0x2C696) and
 * sub_2C1BC (plot a pixel); the work that depends on the video mode (spans, pixels) is left to a ScreenDriver, so the code has no connection to the emulated machine.
 */
#ifndef GATEWAY_SCREEN_H
#define GATEWAY_SCREEN_H

#include <stdint.h>

namespace GW {

/** the drawing state (the original keeps it at DS:2CEE, 0x2C bytes; the words at 4..0xB are not used by the routines handled here) */
struct ScreenState {
	uint16_t customDriver;        // 00: 1 = the driver number is given by driverIndex, else the video mode (DS:word_C97FC) selects it
	uint16_t driverIndex;         // 02
	uint16_t reserved[4];         // 04..0B
	uint16_t penColor;            // 0C: the colour of lines and fills
	uint16_t backColor;           // 0E: the colour behind a fill pattern
	uint16_t drawEnabled;         // 10: 0 while the outline of a rectangle is drawn, 1 otherwise
	uint16_t penX;                // 12
	uint16_t penY;                // 14
	uint16_t writeMode;           // 16: passed on to the drivers (see Screen_setWriteMode)
	uint16_t clipEnabled;         // 18: 1 = clip to the rectangle below
	int16_t clipLeft;             // 1A
	int16_t clipTop;              // 1C
	int16_t clipRight;            // 1E
	int16_t clipBottom;           // 20
	uint16_t patternIndex;        // 22: fill pattern 0 (solid) .. 11
	uint16_t patternColor;        // 24: colour of the set bits of the pattern
	uint16_t patternTransparent;  // 26: 1 = leave the background of the pattern as it is
	uint16_t patternBits;         // 28: the line pattern for the current span (0xFFFF solid)
	uint16_t lineWidth;           // 2A
};

enum { kScreenStateSize = 0x2C };

/** how a video mode draws lines */
enum LineDriverKind {
	kLineDriverNone,         // no driver for the video mode: the line is refused (0xFFFA)
	kLineDriverGeneric,      // lines are made of single pixels (ScreenDriver::plot)
	kLineDriverPlanar,       // EGA/VGA planar modes: solid lines and horizontal lines with an 8 pixel pattern go through a PlanarRaster
	kLineDriverOther,        // something the readable code does not handle (the caller keeps the original routine)
	kLineDriverLinear        // the 320 x 200 mode with a byte per pixel: solid lines of the write mode 0 go through ScreenDriver::linearLine
};

/** the planar (EGA) frame buffer as the line drawer sees it: pixels get the pen colour combined with the old pixel by the write mode (replace, and, or, xor) */
class PlanarRaster {
public:
	virtual ~PlanarRaster() {}
	virtual void pixel(int16_t x, int16_t y) = 0;
	/** the pixels x0..x1 of row y; pattern holds the 8 pixels of an aligned byte (bit 7 = leftmost), a pixel is set where its bit in pattern is */
	virtual void span(int16_t y, int16_t x0, int16_t x1, uint8_t pattern) = 0;
};

/** what depends on the video mode */
class ScreenDriver {
public:
	virtual ~ScreenDriver() {}
	/** draws the line (x0, y0) - (x1, y1) with the colour, pattern and clipping of the state (the state may be changed by the callee); returns the driver's result */
	virtual uint16_t drawLine(ScreenState &state, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) = 0;
	/** sets one pixel (the third value is the colour or operation word of the caller); returns the driver's result */
	virtual uint16_t plot(ScreenState &state, uint16_t x, uint16_t y, uint16_t value) = 0;
	/** the 8 rows of a fill pattern (1..11; 0 is solid) */
	virtual const uint8_t *pattern(unsigned index) = 0;
	/** the way the current video mode draws lines */
	virtual LineDriverKind lineDriver(const ScreenState &state) = 0;
	/** the frame buffer for kLineDriverPlanar, drawing with the pen colour and write mode of the state */
	virtual PlanarRaster &raster(const ScreenState &state) = 0;
	/** kLineDriverLinear: a solid line of the pen colour (x0, y0) - (x1, y1) */
	virtual void linearLine(const ScreenState &, int16_t, int16_t, int16_t, int16_t) {}
};

/** clips the line to the rectangle (Cohen-Sutherland); false when nothing of it is inside */
bool clipLine(const ScreenState &state, int16_t &x0, int16_t &y0, int16_t &x1, int16_t &y1);
/** Screen_dispatchSpanFill: clips (when enabled) and draws a line with the pen colour, the line pattern (patternBits, one bit per pixel) and the drivers of the video mode;
 *  returns 0, or 0xFFFA when the video mode has no driver */
uint16_t screenSpan(ScreenState &state, ScreenDriver &driver, int16_t x0, int16_t y0, int16_t x1, int16_t y1);

/** flags: 0 or 1 = outline only, 2 = fill, 3 = fill and outline */
uint16_t screenFillRect(ScreenState &state, ScreenDriver &driver, uint16_t left, uint16_t top, uint16_t right, uint16_t bottom, int16_t flags);
/** draws a line from the pen position to (x, y) and moves the pen there */
uint16_t screenDrawLine(ScreenState &state, ScreenDriver &driver, uint16_t x, uint16_t y);
/** clips (when enabled) and sets a pixel; 0 for a pixel outside the clipping rectangle (the original returns an undefined value) */
uint16_t screenPlot(ScreenState &state, ScreenDriver &driver, uint16_t x, uint16_t y, uint16_t value);

} // namespace GW

#endif
