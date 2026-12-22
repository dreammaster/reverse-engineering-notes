#include "caption.h"
#include <math.h>

namespace {

/// Apply c = c / 2 + add (5 bit channels, as the engine's 16 bit screen) to the pixels of a rectangle.
void halve(std::vector<uint8_t> &rgba, int bufW, int bufH, int x0, int y0, int x1, int y1, int add) {
	for (int y = y0 < 0 ? 0 : y0; y < y1 && y < bufH; y++) {
		for (int x = x0 < 0 ? 0 : x0; x < x1 && x < bufW; x++) {
			uint8_t *p = &rgba[(y * bufW + x) * 4];
			for (int c = 0; c < 3; c++) {
				const int v = (p[c] >> 4) + add;
				p[c] = (uint8_t)((v << 3) | (v >> 2));
			}
		}
	}
}

} // End of anonymous namespace

Caption captionLayout(const QgfFont &font, const std::string &text) {
	const int lineHeight = font.lineHeight();
	int w = (int)(sqrt((double)font.textWidth(text) * lineHeight) * 3.0);
	w = (w + 3) & ~3;

	Caption c;
	for (size_t pos = 0; pos < text.size();) {
		const size_t n = font.lineBreak(text, pos, w);
		c.lines.push_back(text.substr(pos, n));
		pos += n;
	}
	c.x0 = 320 - (w >> 1);
	c.x1 = 320 + (w >> 1);
	c.y0 = 8;
	c.y1 = (int)c.lines.size() * lineHeight + 12;
	return c;
}

Caption menuLayout(const QgfFont &font, const std::vector<std::string> &items, int bufH) {
	Caption c;
	int w = 0;
	for (size_t i = 0; i < items.size(); i++) {
		const int width = font.textWidth(items[i]);
		w = width > w ? width : w;
	}
	w = (w + 24 + 3) & ~3;
	c.lines = items;
	c.x0 = 320 - (w >> 1);
	c.x1 = 320 + (w >> 1);
	c.y1 = bufH - 8;
	c.y0 = c.y1 - (int)items.size() * font.lineHeight() - 4;
	return c;
}

void captionDraw(const QgfFont &font, const Caption &caption, std::vector<uint8_t> &rgba, int bufW, int bufH, const uint8_t color[3],
                 int marked, const uint8_t markColor[3]) {
	// one pixel frame around the box, then the darkened inside (sub_43F390, sub_43F2A0)
	const int left = caption.x0 - 3, right = caption.x1 + 3, top = caption.y0 - 1, bottom = caption.y1 + 1;
	halve(rgba, bufW, bufH, left, top, right, top + 1, 16);
	halve(rgba, bufW, bufH, left, bottom - 1, right, bottom, 16);
	halve(rgba, bufW, bufH, left, top + 1, left + 1, bottom - 1, 16);
	halve(rgba, bufW, bufH, right - 1, top + 1, right, bottom - 1, 16);
	halve(rgba, bufW, bufH, left + 1, caption.y0, right - 1, caption.y1, 0);

	const int centre = (caption.x0 + caption.x1) >> 1;
	int y = caption.y0 + font.lineHeight();
	for (size_t i = 0; i < caption.lines.size(); i++) {
		const std::string &line = caption.lines[i];
		font.draw(rgba, bufW, bufH, centre - (font.textWidth(line) >> 1), y, line, (int)i == marked && markColor ? markColor : color, false);
		y += font.lineHeight();
	}
}
