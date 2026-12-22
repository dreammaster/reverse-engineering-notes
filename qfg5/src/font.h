/* QGF fonts (SPK type 14, HDNW.SPK ids 0..4). See docs/formats.md "QGF fonts". Drawing follows sub_4CBB80. */
#ifndef QFG5_FONT_H
#define QFG5_FONT_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

struct QgfPixel {
	int8_t alpha;   ///< 0..31 opacity; negative: a transparent run of -alpha pixels
	int8_t shade;   ///< background shading before blending: > 0 lighter, < 0 darker (in 31sts)
};

struct QgfGlyph {
	int width;
	std::vector<QgfPixel> data;   ///< the rows one after another, runs still encoded; empty when the character has no glyph
	QgfGlyph() : width(0) {
	}
};

struct QgfFont {
	int height;      ///< glyph rows
	int baseline;    ///< rows above the baseline
	int spacing;     ///< extra advance between characters (may be negative)
	int leading;     ///< added to the height for the distance between lines (-3, -2 or 0)
	bool shaded;     ///< glyphs are anti-aliased (otherwise every covered pixel is drawn solid)
	bool shadow;     ///< the shade bytes may be applied to the background
	QgfGlyph glyphs[256];

	int lineHeight() const {
		return height + leading;
	}

	/// Number of bytes of `text` from `pos` that go on one line of at most `width` pixels (sub_4CCE00): breaks after a space, '-' or newline.
	size_t lineBreak(const std::string &text, size_t pos, int width) const;

	/// Pixel width of a string (sub_4CBAC0): the advances without the last spacing, never below 0.
	int textWidth(const std::string &text) const;

	/**
	 * Draw a string into an RGBA buffer with its baseline at `y`.
	 *
	 * @param shading apply the shade bytes (needs a shaded font with `shadow`)
	 * @return the pen position after the last character
	 */
	int draw(std::vector<uint8_t> &rgba, int bufW, int bufH, int x, int y, const std::string &text, const uint8_t color[3], bool shading = true) const;
};

bool qgfParse(const uint8_t *data, size_t size, QgfFont *font, std::string *err);

#endif
