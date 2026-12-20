#include "ultima6/text_window.h"

namespace Ultima6 {
namespace Ultima6 {

void TextWindow::newLine() {
	_lines.push_back("");
	if ((int)_lines.size() > maxLines())
		_lines.erase(_lines.begin());
}

int TextWindow::lineWidth(const std::string &line) const {
	int w = 0;
	for (char c : line)
		w += _font->wouWidth[(uint8_t)c];
	return w;
}

// APPROX(42): not the original's exact behaviour, see docs/approximations.md
void TextWindow::putChar(char c) {
	if (c == '\b') {
		if (!_lines.back().empty())
			_lines.back().erase(_lines.back().size() - 1);
		return;
	}
	if (c == '\n') {
		_fresh = 0;
		newLine();
		return;
	}
	std::string &line = _lines.back();
	bool full = _font && _font->wou ? lineWidth(line) + _font->wouWidth[(uint8_t)c] > _cols * 8 : (int)line.size() >= _cols;
	if (full) {
		// wrap at the last space of the full line, as the game's word wrapping does
		size_t space = line.rfind(' ');
		std::string carry;
		if (_font && _font->wou) {
			// the games with the proportional font wrap each printed string by itself: what an earlier call put on the line stays ("with bare hands-" and then "what?" keeps "what?" for the next line), only the
			// word being printed moves (compared with the running originals)
			const size_t start = space == std::string::npos ? 0 : space + 1;
			const size_t from = std::max(start, _fresh); // the part that moves: the word, or what of it this call has added
			if (c != ' ' && from < line.size() && !(space == std::string::npos && from == 0)) {
				carry = line.substr(from);
				line.erase(from == start && space != std::string::npos ? space : from);
			}
		} else if (c != ' ' && space != std::string::npos) {
			carry = line.substr(space + 1);
			line.erase(space);
		}
		newLine();
		_lines.back() = carry;
		_fresh = 0;
		if (c == ' ')
			return; // the space that caused the wrap is dropped
	}
	_lines.back() += c;
}

void TextWindow::print(const std::string &text) {
	_fresh = _lines.back().size(); // what this call adds to the line starts here
	for (char c : text)
		putChar(c);
}

void TextWindow::clear() {
	_lines.assign(1, "");
}

void TextWindow::draw(Framebuffer &screen, const Font &font) const {
	int x0 = _col * 8, y0 = _row * 8;
	screen.fillRect(x0, y0, _cols * 8, _rows * 8, _bg);
	if (font.wou) {
		for (size_t i = 0; i < _lines.size(); ++i) {
			int x = x0, y = y0 + (int)i * font.wouHeight;
			for (char ch : _lines[i]) {
				uint8_t c = (uint8_t)ch;
				int w = font.wouWidth[c];
				for (int r = 0; r < font.wouHeight; ++r)
					for (int b = 0; b < w; ++b)
						if (font.wouPixels[c][r * w + b] && x + b < Framebuffer::WIDTH && y + r < Framebuffer::HEIGHT)
							screen.pixels()[(y + r) * Framebuffer::WIDTH + x + b] = (uint8_t)_fg;
				x += w;
			}
		}
		return;
	}
	// the newest line sits on the last row once the window has filled up
	int first = (int)_lines.size() > _rows ? 0 : 0;
	for (size_t i = first; i < _lines.size(); ++i) {
		const std::string &line = _lines[i];
		for (size_t k = 0; k < line.size(); ++k) {
			const uint8_t *g = font.glyph[(uint8_t)line[k]];
			for (int r = 0; r < 8; ++r)
				for (int b = 0; b < 8; ++b)
					if (g[r] & (0x80 >> b))
						screen.pixels()[(y0 + (int)i * 8 + r) * Framebuffer::WIDTH + x0 + (int)k * 8 + b] = (uint8_t)_fg;
		}
	}
}

void TextWindow::drawCursor(Framebuffer &screen, const Font &font, int glyph, unsigned seed) const {
	if (!font.wou || _lines.empty())
		return;
	int line = (int)_lines.size() - 1;
	int x = _col * 8 + lineWidth(_lines.back()), y = _row * 8 + line * font.wouHeight;
	if (x + (glyph ? font.wouWidth[glyph] : 8) > (_col + _cols) * 8) { // it does not fit: the next line
		x = _col * 8;
		y += font.wouHeight;
	}
	if (y + font.wouHeight > (_row + _rows) * 8)
		return;
	if (glyph == 0) { // Martian Dreams' cursor: a blob in the middle of an 8 x 8 cell with a speck or two around it that move at random
		static const char *const BLOB[8] = {"........", "........", "...##...", "..####..", "..####..", "...##...", "........", "........"};
		for (int r = 0; r < 8; ++r)
			for (int b = 0; b < 8; ++b)
				if (BLOB[r][b] == '#' && x + b < Framebuffer::WIDTH)
					screen.pixels()[(y + r) * Framebuffer::WIDTH + x + b] = (uint8_t)_fg;
		for (int k = 0; k < 2; ++k) {
			seed = seed * 1103515245u + 12345u;
			int px = (seed >> 16) & 7, py = (seed >> 20) & 7;
			if (x + px < Framebuffer::WIDTH)
				screen.pixels()[(y + py) * Framebuffer::WIDTH + x + px] = (uint8_t)_fg;
		}
		return;
	}
	const int w = font.wouWidth[glyph];
	for (int r = 0; r < font.wouHeight; ++r)
		for (int b = 0; b < w; ++b)
			if (font.wouPixels[glyph][r * w + b] && x + b < Framebuffer::WIDTH)
				screen.pixels()[(y + r) * Framebuffer::WIDTH + x + b] = (uint8_t)_fg;
}

} // namespace Ultima6
} // namespace Ultima6
