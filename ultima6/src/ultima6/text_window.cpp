#include "ultima6/text_window.h"

#include <algorithm>

namespace Ultima6 {
namespace Ultima6 {

void TextWindow::newLine() {
	_lines.push_back("");
	_drawn = 0;
	if ((int)_lines.size() > maxLines())
		_lines.erase(_lines.begin());
}

bool TextWindow::endLine(const std::string &rest) {
	if (_paging && _byLines && _left <= 1) { // the line is not drawn until a key has been pressed: the bottom row is left empty for the mark
		_held = _lines.back() + "\n" + rest;
		_lines.back().clear();
		_drawn = 0;
		_left = maxLines();
		_paused = true;
		return false;
	}
	if (_paging)
		--_left;
	newLine();
	return true;
}

void TextWindow::resume() {
	if (!_paused)
		return;
	_paused = false;
	std::string held;
	held.swap(_held);
	_fresh = _lines.back().size();
	for (char c : held)
		putChar(c);
}

int TextWindow::lineWidth(const std::string &line) const {
	int w = 0;
	for (char c : line)
		if (!isMark(c))
			w += _font->wouWidth[(uint8_t)c];
	return w;
}

// APPROX(42): not the original's exact behaviour, see docs/approximations.md
void TextWindow::putChar(char c) {
	if (_paused) {
		_held += c;
		return;
	}
	if (c == MARK_PAGE) {
		if (_paging)
			_paused = true;
		else
			putChar('\n');
		return;
	}
	if (c == '\b') {
		if (!_lines.back().empty())
			_lines.back().erase(_lines.back().size() - 1);
		return;
	}
	if (c == '\n') {
		_fresh = 0;
		endLine("");
		return;
	}
	if (isMark(c)) { // a change of colour and the mark take no room
		_lines.back() += c;
		return;
	}
	std::string &line = _lines.back();
	bool full = _font && _font->wou ? lineWidth(line) + _font->wouWidth[(uint8_t)c] > _cols * 8 : (int)(line.size() - std::count_if(line.begin(), line.end(), isMark)) >= _cols;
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
		} else if (c != ' ') {
			// scroll_put_char (all three games): the split is looked for backwards from the new character, at a space or after a hyphen, but not into what was on the screen at the last input ("with bare
			// hands-" and then, after the direction's key, "what?"; "Move-" and "shaman"); without one the line is broken where it is full
			size_t at = line.size();
			while (at > _drawn && line[at - 1] != '-' && !(at < line.size() && line[at] == ' '))
				--at;
			if (at > 0 && at < line.size()) {
				carry = line.substr(line[at] == ' ' ? at + 1 : at);
				line.erase(at);
			}
		}
		_fresh = 0;
		if (!endLine(c == ' ' ? carry : carry + c))
			return;
		_lines.back() = carry;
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
	reset();
}

void TextWindow::draw(Framebuffer &screen, const Font &font) const {
	int x0 = _col * 8, y0 = _row * 8;
	screen.fillRect(x0, y0, _cols * 8, _rows * 8, _bg);
	if (font.wou) {
		for (size_t i = 0; i < _lines.size(); ++i) {
			int x = x0, y = y0 + (int)i * font.wouHeight;
			int colour = _fg;
			for (char ch : _lines[i]) {
				if (isMark(ch)) {
					if (ch != MARK_MORE)
						colour = ch == MARK_ALT ? _alt : _fg;
					continue;
				}
				uint8_t c = (uint8_t)ch;
				int w = font.wouWidth[c];
				for (int r = 0; r < font.wouHeight; ++r)
					for (int b = 0; b < w; ++b)
						if (font.wouPixels[c][r * w + b] && x + b < Framebuffer::WIDTH && y + r < Framebuffer::HEIGHT)
							screen.pixels()[(y + r) * Framebuffer::WIDTH + x + b] = (uint8_t)colour;
				x += w;
			}
		}
		return;
	}
	for (size_t i = 0; i < _lines.size(); ++i) {
		const std::string &line = _lines[i];
		int colour = _fg, column = 0;
		for (size_t k = 0; k < line.size(); ++k) {
			if (isMark(line[k])) {
				if (line[k] != MARK_MORE)
					colour = line[k] == MARK_ALT ? _alt : _fg;
				continue;
			}
			const uint8_t *g = font.glyph[(uint8_t)line[k]];
			for (int r = 0; r < 8; ++r)
				for (int b = 0; b < 8; ++b)
					if (g[r] & (0x80 >> b))
						screen.pixels()[(y0 + (int)i * 8 + r) * Framebuffer::WIDTH + x0 + column * 8 + b] = (uint8_t)colour;
			++column;
		}
	}
}

void TextWindow::scrollForCursor(Framebuffer &screen, const Font &font) const {
	TextWindow scrolled(*this); // (compared with the running original of Savage Empire: "Attack" / "with bare hands-" waiting for its direction)
	scrolled._lines.erase(scrolled._lines.begin());
	scrolled._lines.push_back("");
	scrolled.draw(screen, font);
}

void TextWindow::drawCursor(Framebuffer &screen, const Font &font, int glyph, unsigned seed) const {
	if (_lines.empty())
		return;
	if (!font.wou) { // the 8 x 8 font of the play screens: a glyph of the font after the last character, on the next line when the line is full
		const std::string &last = _lines.back();
		int visible = 0, colour = _fg;
		for (char ch : last) {
			if (ch == MARK_ALT || ch == MARK_NORMAL)
				colour = ch == MARK_ALT ? _alt : _fg;
			else if (!isMark(ch))
				++visible;
		}
		int cx = _col * 8 + visible * 8, cy = _row * 8 + ((int)_lines.size() - 1) * 8;
		if (visible >= _cols) {
			cx = _col * 8;
			cy += 8;
		}
		if (cy + 8 > (_row + _rows) * 8) { // the line is full at the bottom of the window: the window scrolls for the cursor
			scrollForCursor(screen, font);
			cy -= 8;
		}
		if (glyph == 0) { // Martian Dreams' cursor: a blob in the middle of the cell with a speck or two around it that move at random
			static const char *const BLOB[8] = {"........", "........", "...##...", "..####..", "..####..", "...##...", "........", "........"};
			for (int r = 0; r < 8; ++r)
				for (int b = 0; b < 8; ++b)
					if (BLOB[r][b] == '#')
						screen.pixels()[(cy + r) * Framebuffer::WIDTH + cx + b] = (uint8_t)colour;
			for (int k = 0; k < 2; ++k) {
				seed = seed * 1103515245u + 12345u;
				int px = (seed >> 16) & 7, py = (seed >> 20) & 7;
				screen.pixels()[(cy + py) * Framebuffer::WIDTH + cx + px] = (uint8_t)colour;
			}
			return;
		}
		const uint8_t *g = font.glyph[glyph & 127];
		for (int r = 0; r < 8; ++r)
			for (int b = 0; b < 8; ++b)
				if (g[r] & (0x80 >> b))
					screen.pixels()[(cy + r) * Framebuffer::WIDTH + cx + b] = (uint8_t)colour;
		return;
	}
	int line = (int)_lines.size() - 1;
	int x = _col * 8 + lineWidth(_lines.back()), y = _row * 8 + line * font.wouHeight;
	const bool wraps = x + (glyph ? font.wouWidth[glyph] : 8) > (_col + _cols) * 8;
	if (wraps) { // it does not fit: the next line
		x = _col * 8;
		y += font.wouHeight;
	}
	if (y + font.wouHeight > (_row + _rows) * 8) {
		if (!wraps)
			return;
		scrollForCursor(screen, font);
		y -= font.wouHeight;
	}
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
	int colour = _fg;
	for (char ch : _lines.back())
		if (ch == MARK_ALT || ch == MARK_NORMAL)
			colour = ch == MARK_ALT ? _alt : _fg;
	const int w = font.wouWidth[glyph];
	for (int r = 0; r < font.wouHeight; ++r)
		for (int b = 0; b < w; ++b)
			if (font.wouPixels[glyph][r * w + b] && x + b < Framebuffer::WIDTH)
				screen.pixels()[(y + r) * Framebuffer::WIDTH + x + b] = (uint8_t)colour;
}

} // namespace Ultima6
} // namespace Ultima6
