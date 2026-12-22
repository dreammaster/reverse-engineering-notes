/* The spoken-line caption of QGTalkMgr (ShowText 0x473A70, drawn by sub_472230). See docs/formats.md "Captions". */
#ifndef QFG5_CAPTION_H
#define QFG5_CAPTION_H

#include "font.h"
#include <string>
#include <vector>

struct Caption {
	int x0, y0, x1, y1;               ///< text rectangle on the 640 pixel wide screen (x1, y1 exclusive)
	std::vector<std::string> lines;   ///< wrapped as the engine wraps them (a line keeps its trailing space)
};

enum {
	kCaptionFont = 4   ///< text style 7 of the font manager
};

/** Lay out a caption: width 3 * sqrt(text width * line height) rounded up to 4, centred, top at 8. */
Caption captionLayout(const QgfFont &font, const std::string &text);

/** A box of one line per item at the bottom of a screen of height `bufH`, for a conversation menu (the viewer's own layout). */
Caption menuLayout(const QgfFont &font, const std::vector<std::string> &items, int bufH);

/** Draw the frame, the darkened box and the centred lines into an RGBA buffer; line `marked` in `markColor`. */
void captionDraw(const QgfFont &font, const Caption &caption, std::vector<uint8_t> &rgba, int bufW, int bufH, const uint8_t color[3],
                 int marked = -1, const uint8_t markColor[3] = 0);

#endif
