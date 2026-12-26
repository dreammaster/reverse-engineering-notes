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
	/** MARK_PAGE (printed): the '*' of scroll_print_wrapped, which waits for a key; MARK_MORE (kept on the line): the "more" mark is shown after it (a conversation's page break). */
	enum { MARK_PAGE = 3, MARK_MORE = 4 };
	static bool isMark(char c) {
		return c == MARK_ALT || c == MARK_NORMAL || c == MARK_MORE;
	}
	/**
	 * Paging (scroll_put_char with flag 0x10): a window that has completed as many lines as it has rows since the last input holds the rest of what is printed and waits (paused())
	 * until resume(). The originals go on waiting for Space, Enter, Escape or a button.
	 */
	void setPaging(bool on) {
		_paging = on;
		reset();
	}
	/** Whether completed lines are counted at all: the originals' scroll has it on only while Look, a book, a conversation and a few long tellings print (flag 0x10 of the window,
	 * cleared when the next input is polled); the '*' of a text waits in any case. */
	void setByLines(bool on) {
		_byLines = on;
	}
	bool paused() const {
		return _paused;
	}
	void resume();
	/** The game has taken an input (poll_key, read_text_line): the count of lines starts again. */
	void inputTaken() {
		_drawn = _lines.back().size(); // what is on the screen while a key is waited for is not moved by the wrapping
		if (!_paused)
			_left = maxLines();
	}
	/** Whether the "more" mark is to be drawn after the last character. */
	bool wantsMore() const {
		return _paused || (!_lines.empty() && !_lines.back().empty() && _lines.back().back() == MARK_MORE);
	}
	void setAltColour(int c) {
		_alt = c;
	}
	/** The text is gone from the screen but the cursor stays on its row (Martian Dreams' screen is painted again after saving and restoring). */
	void wipe() {
		for (std::string &line : _lines)
			line.clear();
		_drawn = 0;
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
		reset();
	}

private:
	void putChar(char c);
	void newLine();
	bool endLine(const std::string &rest); // the line is complete: false when it and `rest` have to wait for a key
	void reset() {
		_paused = false;
		_drawn = 0;
		_held.clear();
		_left = maxLines();
	}

	int maxLines() const {
		return _font && _font->wou ? std::max(1, _rows * 8 / _font->wouHeight) : _rows;
	}
	int lineWidth(const std::string &line) const;
	void scrollForCursor(Framebuffer &screen, const Font &font) const; // the window as it looks with an empty line for the cursor

	const Font *_font = nullptr;
	int _col, _row, _cols, _rows, _fg, _bg, _alt = 1;
	size_t _fresh = 0; // where the characters of the call in progress begin on the last line
	size_t _drawn = 0; // how much of the last line was on the screen at the last input
	std::vector<std::string> _lines; // at most _rows
	bool _paging = false, _paused = false, _byLines = true;
	int _left = 1 << 20;  // lines that may still be completed before a key is wanted (word_48F79)
	std::string _held;   // what has been printed while waiting
};

} // namespace Ultima6
} // namespace Ultima6

#endif
