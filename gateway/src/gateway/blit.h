/* Drawing a picture ("surface") on the EGA screen: the readable form of Surface_draw (0x2AD0E) and its planar blit routine (sub_2B000) of the original.
 *
 * A picture is stored row by row in bit planes: for a colour picture four consecutive source rows are the planes 0..3 of one scanline, for a one bit picture (a mask or
 * a monochrome image) one row is used for all planes.  It is drawn at any pixel position (not only on byte boundaries) with one of four functions (replace, and, or,
 * xor) combined with what is on the screen.  The code has no connection to the emulated machine: the source bytes come from a 64K window and the screen is a PlanarTarget.
 */
#ifndef GATEWAY_BLIT_H
#define GATEWAY_BLIT_H

#include <stdint.h>

namespace GW {

/** a planar screen: one byte holds 8 pixels of one plane */
class PlanarTarget {
public:
	virtual ~PlanarTarget() {}
	/** in the planes of planeMask (bit 0 = plane 0 ...) the bits of the byte at offset that are set in bitMask become function(data, old): 0 replace, 1 and, 2 or, 3 xor */
	virtual void combine(uint16_t offset, uint8_t bitMask, uint8_t planeMask, uint8_t data, int function) = 0;
};

/** the fields of a picture that the drawing needs (the original's surface structure: +12h type, +14h row stride, +18h data, +2Ch width, +2Eh height, +30h bytes per row,
 *  +32h mask of the last byte) */
struct SurfaceInfo {
	uint8_t type;                 // 1: one bit picture, else four planes
	uint16_t rowStride;           // bytes from one source row to the next
	int16_t width, height;        // in pixels
	uint16_t bytesPerRow;
	uint16_t edgeMask;            // the low byte: the bits of the last byte of a row that belong to the picture
	uint16_t dataOffset;          // offset of the first row in the segment of the data
};

/** the screen (the original's video table entry: +17h bits per pixel, +18h width, +1Ah height, +1Ch bytes per row, +22h bytes per page) */
struct ScreenInfo {
	uint8_t bitsPerPixel;
	int16_t width, height;
	uint16_t rowStride;
	uint16_t pageSize;
};

struct PlanarBlit {
	uint16_t sourceStart;         // offset of the first source row in the source window
	uint16_t sourceStride;
	uint16_t rowBytes;            // source bytes per row
	uint8_t lastByteMask;
	uint16_t rows;                // scanlines to draw
	bool mono;
	int16_t x;                    // only the low 3 bits matter: the bit position in the first destination byte
	uint16_t destOffset;          // byte offset of the first destination byte (page, row and x / 8 included)
	uint16_t destStride;
	int function;
};

/** works out what is drawn of the picture at (x, y) on a page: false when nothing of it is on the screen */
bool planSurfaceDraw(const SurfaceInfo &surface, const ScreenInfo &screen, int16_t x, int16_t y, uint16_t page, uint16_t function, PlanarBlit &blit);

/** draws; source is the 64K window (a segment) that the picture's data is in */
void blitPlanar(PlanarTarget &target, const uint8_t *source, const PlanarBlit &blit);

} // namespace GW

#endif
