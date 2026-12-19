/* The 640x480 screen of Shannara: the marble backdrop (SHAN000.PIC entry 36), the windows of the main screen, bevels, and the pictures of the rooms.
 *
 * Everything is palette indices on a Legend::Surface; the room's own picture palette replaces the whole palette when the picture is shown (the marble and the interface
 * use indices that every room palette keeps). The layout constants come from the window table the original builds in popup_window_event? (0x11054).
 */
#ifndef SHANNARA_SCREEN_H
#define SHANNARA_SCREEN_H

#include "common/types.h"
#include "legend/pic.h"
#include "legend/surface.h"

namespace Shannara {

/** The parameters of set_bevel_style (the game sets them once at start): the shading ramp is [min, max), `up` lightens and `down` darkens. */
struct BevelStyle {
	int color, up, down, min, max;
	BevelStyle() : color(7), up(4), down(3), min(0x11), max(0x19) {}
};

class Screen {
public:
	enum { kWidth = 640, kHeight = 480 };
	enum BevelFlags { kBevelRaised = 4, kBevelShade = 0x10 };

	/** Windows of the main screen (inclusive rectangles). */
	static Common::Rect pictureWindow() { return Common::Rect(10, 9, 539, 303); }   // 528 x 293, the room's picture
	static Common::Rect textWindow() { return Common::Rect(10, 306, 539, 369); }    // the black message area (inclusive 10,306 - 538,368)

	Screen();

	Legend::Surface &surface() { return _s; }
	const Legend::Surface &surface() const { return _s; }
	BevelStyle style;

	/** The marble backdrop with its palette, then the bevels and fills of the main screen's picture and text windows. */
	void drawMainFrame(const Legend::PicImage &backdrop);
	/** draw_bevel with flag 0x10: the edge pixels of the rectangle (inclusive) are lightened or darkened along the ramp (flag 4 swaps the two). */
	void bevel(int x1, int y1, int x2, int y2, int flags);
	/** A picture at (x, y): a plain copy (index 254 transparent when `transparentFlag`), or XORed onto what is there (flag 0x40 pictures). */
	void drawPicture(const Legend::PicImage &pic, int x, int y);
	/** The room's picture in the picture window; its palette becomes the screen's. */
	void showRoomPicture(const Legend::PicImage &room);

private:
	void bevelPass(int x1, int y1, int x2, int y2, int flags);
	Legend::Surface _s;
};

} // namespace Shannara

#endif
