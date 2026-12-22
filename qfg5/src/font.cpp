#include "font.h"

namespace {

enum {
	kHeaderSize = 24,
	kWidthsSize = 512,                                   // only the first 256 are used
	kOffsetsPos = kHeaderSize + kWidthsSize,
	kGlyphsPos = kOffsetsPos + 2 * 256 * 4               // the second table is all zero
};

int32_t readS32(const uint8_t *p) {
	return (int32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24));
}

} // End of anonymous namespace

bool qgfParse(const uint8_t *data, size_t size, QgfFont *font, std::string *err) {
	if (size < kGlyphsPos) {
		*err = "font too short";
		return false;
	}
	font->height = readS32(data);
	font->baseline = readS32(data + 4);
	font->spacing = readS32(data + 8);
	font->leading = readS32(data + 12);
	font->shaded = readS32(data + 16) != 0;
	font->shadow = readS32(data + 20) != 0;
	for (int c = 0; c < 256; c++) {
		QgfGlyph &g = font->glyphs[c];
		g.width = (int8_t)data[kHeaderSize + c];
		g.data.clear();
		size_t pos = (uint32_t)readS32(data + kOffsetsPos + 4 * c);
		if (!pos)
			continue;
		for (int row = 0; row < font->height; row++) {
			int x = 0;
			while (x < g.width) {
				if (pos + 2 > size) {
					*err = "glyph data past the end";
					return false;
				}
				QgfPixel px = {(int8_t)data[pos], (int8_t)data[pos + 1]};
				pos += 2;
				g.data.push_back(px);
				x += px.alpha < 0 ? -px.alpha : 1;
			}
		}
	}
	return true;
}

int QgfFont::textWidth(const std::string &text) const {
	int w = -spacing;
	for (size_t i = 0; i < text.size(); i++)
		w += glyphs[(uint8_t)text[i]].width + spacing;
	return w < 0 ? 0 : w;
}

size_t QgfFont::lineBreak(const std::string &text, size_t pos, int width) const {
	const size_t len = text.size() - pos;
	size_t n = 0;
	for (int w = -spacing; n < len; n++) {   // sub_4CBB40: characters that fit
		w += glyphs[(uint8_t)text[pos + n]].width + spacing;
		if (w > width)
			break;
	}
	if (n < len) {
		if (text[pos + n] == ' ') {
			n++;
		} else {
			size_t k = n;
			while (k > 0 && text[pos + k - 1] != ' ' && text[pos + k - 1] != '-' && text[pos + k - 1] != '\n')
				k--;
			if (k > 0)
				n = k;
		}
	}
	const size_t newline = text.find('\n', pos);
	if (newline != std::string::npos && newline - pos + 1 < n)
		n = newline - pos + 1;
	return n ? n : 1;   // the original would loop on a character wider than the line
}

int QgfFont::draw(std::vector<uint8_t> &rgba, int bufW, int bufH, int x, int y, const std::string &text, const uint8_t color[3], bool shading) const {
	const bool shade = shading && shaded && shadow;
	for (size_t i = 0; i < text.size(); i++) {
		const QgfGlyph &g = glyphs[(uint8_t)text[i]];
		if (!g.data.empty()) {
			int col = 0, row = y - baseline;
			for (size_t k = 0; k < g.data.size(); k++) {
				const QgfPixel &px = g.data[k];
				if (px.alpha < 0) {
					col -= px.alpha;
				} else {
					const int sx = x + col, sy = row;
					if (sx >= 0 && sx < bufW && sy >= 0 && sy < bufH) {
						uint8_t *dst = &rgba[(sy * bufW + sx) * 4];
						for (int c = 0; c < 3; c++) {
							// the original works on 5 bit channels
							int fg = color[c] >> 3, bg = dst[c] >> 3, out = fg;
							if (shaded) {
								if (shade && px.shade > 0)
									bg += bg * px.shade / 31;
								else if (shade && px.shade < 0)
									bg -= bg * -px.shade / 31;
								bg = bg > 31 ? 31 : bg < 0 ? 0 : bg;
								out = fg * px.alpha / 31 + bg * (31 - px.alpha) / 31;
							}
							dst[c] = (uint8_t)((out << 3) | (out >> 2));
						}
					}
					col++;
				}
				if (col >= g.width) {
					col = 0;
					row++;
				}
			}
		}
		x += g.width + spacing;
	}
	return x;
}
