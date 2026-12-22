#ifndef ULTIMA6_ULTIMA6_TEXT_WINDOW_H
#define ULTIMA6_ULTIMA6_TEXT_WINDOW_H

#include "engine/framebuffer.h"
#include "files/tile_data.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Ultima6 {
namespace Ultima6 {

/**
 * One of the text windows of GAME.EXE (sub_17449 defines them in character cells of 8 x 8 pixels).
 * The play screen has the full-screen window, the party panel (columns 22-38, rows 1-12) and the
 * scroll (columns 22-38, rows 14-23: 17 x 10 characters at pixel 176,112) where the game prints.
 * Text is black-ish (colour 0x48) on the parchment (colour 0x31) of PAPER.BMP; words wrap, the
 * oldest line scrolls away.
 */
class TextWindow {
public:
	TextWindow(int col, int row, int cols, int rows, int fg = 0x48, int bg = 0x31)
		: _col(col), _row(row), _cols(cols), _rows(rows), _fg(fg), _bg(bg) {
		_lines.push_back("");
	}

	/** Prints text; '\n' starts a new line. */
	void print(const std::string &text);
	/** printf-style helper for one %s / %d free messages is not needed: callers format themselves. */
	void clear();
	/**
	 * A proportional font (Martian Dreams, Savage Empire) makes the window wrap by pixel width and use the font's height as the line height: the window keeps as many lines as fit
	 * its 8 * rows pixels. The font must outlive the window.
	 */
	void setFont(const Font *font) {
		_font = font;
	}
	/** The conversation window of Savage Empire prints its prompt and what is typed in blue: MARK_ALT switches to the second colour, MARK_NORMAL back (they take no room). */
	enum { MARK_ALT = 1, MARK_NORMAL = 2 };
	void setAltColour(int c) {
		_alt = c;
	}
	/** Martian Dreams' message window fills from the bottom: the newest line is on the last row, a window with few lines has the empty space above them. */
	void setBottomAligned(bool on) {
		_bottom = on;
	}
	void setColours(int fg, int bg) {
		_fg = fg;
		_bg = bg;
	}
	/** Draws the window on the screen. */
	void draw(Framebuffer &screen, const Font &font) const;
	/** The text cursor of Martian Dreams and Savage Empire: a glyph of the font (a skull, a heart) after the last character, on the next line when it does not fit. */
	void drawCursor(Framebuffer &screen, const Font &font, int glyph, unsigned seed = 0) const;
	/** (glyph 0 is Martian Dreams' sparkle, drawn from a random seed.) */

	int cols() const {
		return _cols;
	}
	int rows() const {
		return _rows;
	}
	/** The visible lines, oldest first (the last one is the line being typed). */
	const std::vector<std::string> &lines() const {
		return _lines;
	}
	void setLines(const std::vector<std::string> &lines) {
		_lines = lines;
	}

private:
	void putChar(char c);
	void newLine();

	int maxLines() const {
		return _font && _font->wou ? std::max(1, _rows * 8 / _font->wouHeight) : _rows;
	}
	int lineWidth(const std::string &line) const;

	const Font *_font = nullptr;
	int _col, _row, _cols, _rows, _fg, _bg, _alt = 1;
	bool _bottom = false;
	size_t _fresh = 0; // where the characters of the call in progress begin on the last line
	std::vector<std::string> _lines; // at most _rows
};

} // namespace Ultima6
} // namespace Ultima6

#endif
