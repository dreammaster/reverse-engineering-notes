#include "gateway/blit.h"

namespace GW {

bool planSurfaceDraw(const SurfaceInfo &s, const ScreenInfo &screen, int16_t x, int16_t y, uint16_t page, uint16_t function, PlanarBlit &b) {
	int16_t availableWidth = (int16_t)(screen.width - x);
	if (availableWidth <= 0)
		return false;
	uint16_t rowBytes = s.bytesPerRow;
	uint8_t lastMask = (uint8_t)s.edgeMask;
	if (availableWidth < s.width) {                           // the picture is cut off at the right edge of the screen
		const uint32_t bits = (uint32_t)(uint16_t)availableWidth * screen.bitsPerPixel;
		rowBytes = (uint16_t)(bits / 8);
		const unsigned rest = bits % 8;
		if (rest)
			rowBytes++;
		lastMask = (uint8_t)(0xFF << ((((rest & 0xFF) ^ 7) + 1) & 7));
	}
	int16_t availableHeight = (int16_t)(screen.height - y);
	if (availableHeight <= 0)
		return false;
	b.rows = (uint16_t)(availableHeight < s.height ? availableHeight : s.height);
	b.rowBytes = rowBytes;
	b.lastByteMask = lastMask;
	b.sourceStride = s.rowStride;
	b.mono = s.type == 1;
	b.x = x;
	b.destStride = screen.rowStride;
	b.function = function & 3;
	b.destOffset = (uint16_t)((uint16_t)(screen.pageSize * page) + (uint16_t)((uint16_t)y * screen.rowStride) + ((uint16_t)x >> 3));
	b.sourceStart = s.dataOffset;
	return true;
}

void blitPlanar(PlanarTarget &t, const uint8_t *source, const PlanarBlit &b) {
	const unsigned shift = (unsigned)b.x & 7;
	const unsigned count = shift ? b.rowBytes + 1u : b.rowBytes;          // destination bytes of a row: the picture is moved right by `shift` bits
	const unsigned groups = b.mono ? 1 : 4;
	uint16_t src = b.sourceStart;
	uint16_t dest = b.destOffset;
	for (uint16_t row = 0; row < b.rows; row++) {
		for (unsigned g = 0; g < groups; g++) {
			const uint8_t planes = b.mono ? 0x0F : (uint8_t)(1 << g);
			for (unsigned d = 0; d < count; d++) {
				// destination byte d = the low bits of source byte d-1 followed by the high bits of source byte d (the bits that belong to the picture: the mask)
				unsigned data = 0, mask = 0;
				if (d < b.rowBytes) {
					data = (unsigned)source[(uint16_t)(src + d)] >> shift;
					mask = (d + 1 == b.rowBytes ? b.lastByteMask : 0xFFu) >> shift;
				}
				if (d > 0 && d - 1 < b.rowBytes) {
					data |= ((unsigned)source[(uint16_t)(src + d - 1)] << (8 - shift)) & 0xFF;
					mask |= ((d == b.rowBytes ? b.lastByteMask : 0xFFu) << (8 - shift)) & 0xFF;
				}
				if (mask)
					t.combine((uint16_t)(dest + d), (uint8_t)mask, planes, (uint8_t)data, b.function);
			}
			src = (uint16_t)(src + b.sourceStride);
		}
		dest = (uint16_t)(dest + b.destStride);
	}
}

} // namespace GW
