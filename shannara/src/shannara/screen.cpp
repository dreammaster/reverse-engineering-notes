#include "shannara/screen.h"

namespace Shannara {

Screen::Screen() : _s(kWidth, kHeight) {
}

void Screen::bevel(int x1, int y1, int x2, int y2, int flags) {
	// draw_bevel: in the 640x480 mode (grafx_mode 5) the edge is two pixels thick - a second pass one pixel outside the rectangle, or one pixel inside it for a raised bevel (flag 4)
	bevelPass(x1, y1, x2, y2, flags);
	int grow = (flags & kBevelRaised) ? -1 : 1;
	bevelPass(x1 - grow, y1 - grow, x2 + grow, y2 + grow, flags);
}

void Screen::bevelPass(int x1, int y1, int x2, int y2, int flags) {
	// the two remap tables of _draw_bevel: lighten[i] = min(i + up, max) for i in [min, max), darken[i] = max(i - down, min); every other index is unchanged
	byte lighten[256], darken[256];
	for (int i = 0; i < 256; i++)
		lighten[i] = darken[i] = (byte)i;
	for (int i = style.min; i < style.max; i++) {
		int up = i + style.up, down = i - style.down;
		lighten[i] = (byte)(up > style.max ? style.max : up);
		darken[i] = (byte)(down < style.min ? style.min : down);
	}
	const byte *topLeft = (flags & kBevelRaised) ? lighten : darken;
	const byte *bottomRight = (flags & kBevelRaised) ? darken : lighten;
	// the top row and the left edge use one table, the right edge and the bottom row the other
	for (int x = x1; x <= x2; x++)
		_s.put(x, y1, topLeft[_s.get(x, y1)]);
	for (int y = y1 + 1; y < y2; y++) {
		_s.put(x1, y, topLeft[_s.get(x1, y)]);
		_s.put(x2, y, bottomRight[_s.get(x2, y)]);
	}
	for (int x = x1; x <= x2; x++)
		_s.put(x, y2, bottomRight[_s.get(x, y2)]);
}

// The interface keeps colour 254 (the pictures' transparent index, also used for highlights) at this dark blue whatever palette a picture brings (seen in the original's
// DAC after the first room is shown).
static void keepInterfaceColors(byte *palette) {
	palette[254 * 3 + 0] = 7;
	palette[254 * 3 + 1] = 7;
	palette[254 * 3 + 2] = 22;
}

void Screen::drawMainFrame(const Legend::PicImage &backdrop) {
	_s.blit(0, 0, &backdrop.pixels[0], backdrop.width, backdrop.height);
	_s.setPalette(backdrop.palette);
	keepInterfaceColors(_s.palette);
	Common::Rect t = textWindow(), p = pictureWindow();
	bevel(t.left - 1, t.top - 1, t.right, t.bottom, kBevelShade);
	_s.fillRect(Common::Rect(t.left, t.top, (int16)(t.right), (int16)(t.bottom)), 0);
	bevel(p.left - 1, p.top - 1, p.right, p.bottom, kBevelShade);
}

void Screen::drawPicture(const Legend::PicImage &pic, int x, int y) {
	if (pic.flags & 0x40) {
		for (int row = 0; row < pic.height; row++)
			for (int col = 0; col < pic.width; col++)
				_s.put(x + col, y + row, (byte)(_s.get(x + col, y + row) ^ pic.pixels[(size_t)row * pic.width + col]));
	} else {
		_s.blit(x, y, &pic.pixels[0], pic.width, pic.height, (pic.flags & 0x20) ? 254 : -1);
	}
}

void Screen::showRoomPicture(const Legend::PicImage &room) {
	if (room.hasPalette) {
		_s.setPalette(room.palette);
		keepInterfaceColors(_s.palette);
	}
	Common::Rect p = pictureWindow();
	_s.blit(p.left, p.top, &room.pixels[0], room.width, room.height);
}

} // namespace Shannara
