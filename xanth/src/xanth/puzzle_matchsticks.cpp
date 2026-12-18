// The matchsticks puzzle (sub_69FF7 of the original, reached through the overlay thunk sub_3130B from the object handler of the matchbox puzzle): eleven figures made of
// matches on a wooden table. The player moves the given number of matches (each of them once) to other places so that the figure holds the required number of squares and
// every match is a side of some square. A match is picked up and put down with the mouse (click it, click the new place), or with the keys (Tab picks the next match, the
// arrows move it, Enter puts it down). Buttons: Help, Prev, Next, Undo, Done. The function returns how many of the eleven puzzles have been solved (the caller needs
// more than two to reward the player); the solved flags live in the original's data segment (0x327C) and so survive between visits.
//
// The original also lets a match be dragged with the button held; the input of the standalone game only reports presses, so a drag is not told from a click here.
#include "xanth/display.h"

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <string>

#include "legend/draw.h"
#include "xanth/logic/logic.h"

namespace Xanth {

using namespace Legend;

namespace {

// the board: cell (x, y) of the figure is a match; an even y is a horizontal match of row y / 2, an odd y a vertical match between two rows (the word_8AAB8.. variables)
const int kOriginX = 5, kOriginY = 10, kCellW = 34, kCellH = 29;
const int kCols = 7, kRows = 13;           // word_8AAC0, word_8AAC2: the matches' x runs over 0..6, y over 0..12
const int kBoardRight = 0x109;             // the right edge of the board (show_background of the original clears 0..0x109)
const int kLevels = 11;
const unsigned kSolvedFlags = 0x327C;      // the eleven "solved" bytes in the data segment
const unsigned kPaletteBytes = 0x3268;     // five colours (6-bit r, g, b and a pad) for the match: head, body, light, shadows
const int kColourHead = 0x50, kColourHeadLit = 0x51, kColourBodyDark = 0x52, kColourBody = 0x53, kColourBodyLight = 0x54, kColourHighlight = 0x10;
const int kMsgHelp = 0xF0410000, kMsgTask = 0xF0410001, kMsgThere = 0xF0410002, kMsgMoved = 0xF0410003, kMsgCorrect = 0xF0410004, kMsgWrong = 0xF0410005;

// the figures of the original (its table at offset 0x278 of the work segment: moves, squares, count and a far pointer to the matches): each match is a position (x, y)
struct Figure {
	uint8 moves, squares, count;
	uint8 pos[16][2];
};
const Figure kFigures[kLevels] = {
	{2, 2, 8, {{0, 2}, {1, 0}, {1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2}, {2, 3}}},
	{3, 2, 10, {{0, 0}, {0, 2}, {0, 4}, {1, 0}, {1, 4}, {2, 1}, {2, 2}, {2, 3}, {2, 4}, {3, 3}}},
	{4, 2, 7, {{0, 2}, {1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}}},
	{2, 3, 10, {{0, 4}, {1, 1}, {1, 3}, {1, 0}, {1, 4}, {2, 1}, {2, 2}, {2, 4}, {3, 1}, {3, 3}}},
	{3, 3, 12, {{0, 2}, {0, 4}, {0, 5}, {0, 6}, {1, 1}, {1, 2}, {1, 3}, {2, 2}, {2, 3}, {2, 4}, {2, 6}, {3, 5}}},
	{4, 3, 16, {{0, 0}, {0, 1}, {0, 2}, {0, 3}, {0, 5}, {0, 6}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 6}, {2, 3}, {2, 4}, {2, 5}, {2, 6}, {3, 5}}},
	{3, 4, 13, {{0, 4}, {0, 5}, {0, 6}, {1, 2}, {1, 3}, {1, 6}, {2, 0}, {2, 1}, {2, 2}, {2, 3}, {2, 4}, {2, 6}, {3, 5}}},
	{4, 4, 16, {{0, 0}, {0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {2, 3}, {2, 4}, {2, 5}, {2, 6}, {3, 5}}},
	{2, 5, 16, {{0, 0}, {0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 2}, {1, 4}, {2, 2}, {2, 4}, {2, 5}, {2, 6}, {3, 1}, {3, 3}, {3, 5}}},
	{3, 5, 16, {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 6}, {1, 1}, {1, 4}, {1, 5}, {1, 6}, {2, 1}, {2, 2}, {2, 3}, {2, 4}, {2, 5}, {2, 6}, {3, 3}}},
	{4, 5, 12, {{0, 2}, {0, 4}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {2, 0}, {2, 2}, {3, 0}, {3, 1}, {3, 2}, {3, 3}}},
};

struct Match {
	int x, y;
	bool moved;        // the second byte of the original's record: a match that has been moved cannot be moved again
};

struct Button {
	int x, y;
	const char *label;
};
const int kButtonW = 0x30, kButtonH = 11;
const Button kButtons[5] = {{266, 120, "Help"}, {266, 136, "Prev"}, {266, 152, "Next"}, {266, 168, "Undo"}, {266, 184, "Done"}};
enum { BTN_HELP = 1, BTN_PREV, BTN_NEXT, BTN_UNDO, BTN_DONE };

// the keys (as sub_261DE returns them: the ASCII code, or 0x100 + the scan code for the function and cursor keys)
enum {
	KEY_TAB = 9, KEY_ENTER = 0x0D, KEY_ESC = 0x1B, KEY_SPACE = 0x20, KEY_BACKTAB = 0x10F,
	KEY_F1 = 0x13B, KEY_F2 = 0x13C, KEY_F3 = 0x13D, KEY_F4 = 0x13E, KEY_F5 = 0x13F,
	KEY_UP = 0x148, KEY_LEFT = 0x14B, KEY_RIGHT = 0x14D, KEY_DOWN = 0x150
};

int cdiv(int a, int b) { return a / b; }   // (C division truncates towards zero, like idiv)

/** Copies a block of `src` (corners included) to (dx, dy) of `dst`. */
void copyBlock(Surface &dst, const Surface &src, int x1, int y1, int x2, int y2, int dx, int dy) {
	dst.copyFrom(src, Common::Rect((int16)x1, (int16)y1, (int16)(x2 + 1), (int16)(y2 + 1)), dx, dy);
}

/** A one pixel frame (corners included). */
void frameBlock(Surface &s, int x1, int y1, int x2, int y2, int colour) {
	s.frameRect(Common::Rect((int16)x1, (int16)y1, (int16)(x2 + 1), (int16)(y2 + 1)), (byte)colour);
}

} // namespace

class MatchsticksPuzzle {
public:
	explicit MatchsticksPuzzle(Display &d) : _d(d), _s(d._screen), _bg(320, 200), _level(0), _moves(0), _squares(0), _count(0), _undoCount(0), _sel(0), _holding(false), _redraw(false), _mouseMode(false), _sceneActive(false), _sceneX(0), _sceneY(0), _undoEnabled(true), _quit(false), _first(false), _var2(0) {
		memset(_match, 0, sizeof(_match));
		_held.x = _held.y = 0;
		_held.moved = false;
	}

	int run(bool first);

private:
	enum Result { Continue, Evaluate, Reload, Exit };

	Display &_d;
	Surface &_s;
	Surface _bg;                       // the picture of the table
	int _level, _moves, _squares, _count;
	Match _match[16];
	struct Undo {
		int index;
		Match old;
	} _undo[32];
	int _undoCount;
	int _sel;                          // var_6: the match last selected (index) or, after a click on nothing, 0
	bool _holding;                     // var_A: a match is picked up
	Match _held;                       // var_22 / var_20: the picked-up match and where it is now
	bool _redraw, _mouseMode;
	Surface _scene;                    // the part of the board under the held match
	bool _sceneActive;
	int _sceneX, _sceneY;
	bool _undoEnabled, _quit;
	bool _first;
	int _var2;                         // var_2 of the original: how many puzzles were solved when one was last solved (it is not set again when a try fails)

	const Font &font13() const { return _d._ms.font13(); }
	const Font &font10() const { return _d._ms.font10(); }
	const Font &font1() const { return _d._ms.font1(); }

	uint8 &solved(int level) { return _d._game->dseg8(kSolvedFlags + level); }
	int solvedCount() {
		int n = 0;
		for (int i = 0; i < 12; i++)
			if (solved(i))
				n++;
		return n;
	}

	// ---- the drawing primitives of the original's graphics layer
	void line(int x1, int y1, int x2, int y2, int colour);
	/** show_background: the table's picture over a rectangle (all edges included). */
	void showBackground(int x1, int y1, int x2, int y2);
	/** sub_6956D: the pixels of a rectangle one shade darker (4 palette entries down, not below 0x11). */
	void shade(int x1, int y1, int x2, int y2);

	// ---- the match
	void drawMatch(int x, int y, bool highlight);      // sub_6962C
	void eraseMatch(int x, int y);                     // sub_695CC
	int findMatch(int x, int y) const;                 // sub_69AB2: index + 1, 0 = none
	void cellAt(int px, int py, int &cx, int &cy) const;     // sub_69CA3
	int countSquares() const;                          // sub_69B00
	void placeHeld();                                  // sub_69981
	void undoMove();                                   // sub_69D37

	// ---- the screen
	void setupScreen();
	void fadeOut();                                    // Screen_FadeOut (without waiting for the input: a scripted source would lose its events to the pauses)
	void drawButton(int i, bool enabled);
	void flashButton(int i);                           // click_button_?
	void showMoves();                                  // sub_694F0
	void message(const std::string &text);             // sub_69A22
	void taskMessage();
	void loadFigure();
	void help();                                       // sub_69DD6
	void capture(int cx, int cy);                      // Image_Create of the cell
	void restoreScene();
	void putHeld();                                    // the held match highlighted in its cell
	void pickUpOrMove();                               // what the original does at loc_6A7BC when var_E is set

	// ---- the input
	Result key(int k);
	Result click(int x, int y);
	Result move(int x, int y);
	void track(int x, int y);                          // loc_6A7F1: the held match follows the pointer
	void dropAtPointer();                              // loc_6A717
	Result cycle(bool forward, bool cancelHold);
	Result navigate(bool next);
	Result evaluate();
	int hitButton(int x, int y) const;
	static int normaliseKey(int k);
	bool pauseFor(unsigned ms);
};

// ------------------------------------------------------------------------------------------------------------------------------------------------ primitives

void MatchsticksPuzzle::line(int x1, int y1, int x2, int y2, int colour) {
	// (all the lines of the match are horizontal or vertical)
	if (x1 > x2)
		std::swap(x1, x2);
	if (y1 > y2)
		std::swap(y1, y2);
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			_s.put(x, y, (byte)colour);
}

void MatchsticksPuzzle::showBackground(int x1, int y1, int x2, int y2) {
	if (x2 < x1 || y2 < y1)
		return;
	copyBlock(_s, _bg, x1, y1, x2, y2, x1, y1);
}

void MatchsticksPuzzle::shade(int x1, int y1, int x2, int y2) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++) {
			int c = _s.get(x, y) - 4;
			if (c < 0x11)
				c = 0x11;
			_s.put(x, y, (byte)c);
		}
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the match

void MatchsticksPuzzle::drawMatch(int px, int py, bool highlight) {
	int X = px * kCellW + kOriginX;
	int Y = cdiv(py, 2) * kCellH + kOriginY;
	if (py & 1) {
		// a vertical match: 4 wide and 26 high
		Y += 4;
		if (highlight) {
			line(X, Y + 1, X, Y + 3, kColourHighlight);
			line(X + 1, Y, X + 1, Y + 0x18, kColourHighlight);
			line(X + 2, Y, X + 2, Y + 0x18, kColourHighlight);
			line(X + 3, Y + 1, X + 3, Y + 3, kColourHighlight);
		} else {
			line(X + 1, Y, X + 2, Y, kColourBodyDark);
			line(X, Y + 1, X, Y + 3, kColourBodyDark);
			line(X + 3, Y + 1, X + 3, Y + 3, kColourBodyDark);
			line(X + 1, Y + 1, X + 1, Y + 3, kColourHeadLit);
			line(X + 2, Y + 1, X + 2, Y + 3, kColourHeadLit);
			line(X + 1, Y + 4, X + 2, Y + 4, kColourHead);
			line(X + 1, Y + 5, X + 1, Y + 0x18, kColourBody);
			line(X + 2, Y + 5, X + 2, Y + 0x18, kColourBodyLight);
			// the shadow on the table: right of the match, below the head and under the foot
			shade(X + 4, Y + 2, X + 4, Y + 4);
			shade(X + 3, Y + 4, X + 3, Y + 0x19);
			shade(X + 2, Y + 0x19, X + 2, Y + 0x19);
		}
	} else {
		// a horizontal match: 31 wide and 4 high
		X += 4;
		if (highlight) {
			line(X + 1, Y, X + 3, Y, kColourHighlight);
			line(X, Y + 1, X + 0x1D, Y + 1, kColourHighlight);
			line(X, Y + 2, X + 0x1D, Y + 2, kColourHighlight);
			line(X + 1, Y + 3, X + 3, Y + 3, kColourHighlight);
		} else {
			line(X + 1, Y, X + 3, Y, kColourBodyDark);
			line(X, Y + 1, X, Y + 2, kColourBodyDark);
			line(X + 1, Y + 3, X + 3, Y + 3, kColourBodyDark);
			line(X + 1, Y + 1, X + 3, Y + 1, kColourHeadLit);
			line(X + 1, Y + 2, X + 3, Y + 2, kColourHeadLit);
			line(X + 4, Y + 1, X + 4, Y + 2, kColourHead);
			line(X + 5, Y + 1, X + 0x1D, Y + 1, kColourBody);
			line(X + 5, Y + 2, X + 0x1D, Y + 2, kColourBodyLight);
			shade(X + 2, Y + 4, X + 4, Y + 4);
			shade(X + 4, Y + 3, X + 0x1E, Y + 3);
			shade(X + 0x1E, Y + 2, X + 0x1E, Y + 2);
		}
	}
}

void MatchsticksPuzzle::eraseMatch(int px, int py) {
	int X = px * kCellW + kOriginX;
	int Y = cdiv(py, 2) * kCellH + kOriginY;
	if (py & 1) {
		Y += 4;
		showBackground(X, Y, X + 4, Y + 0x19);
	} else {
		X += 4;
		showBackground(X, Y, X + 0x1E, Y + 4);
	}
}

int MatchsticksPuzzle::findMatch(int x, int y) const {
	for (int i = 0; i < _count; i++)
		if (_match[i].x == x && _match[i].y == y)
			return i + 1;
	return 0;
}

void MatchsticksPuzzle::cellAt(int px, int py, int &cx, int &cy) const {
	py -= kOriginY;
	px -= kOriginX;
	cx = cdiv(px, kCellW);
	cy = cdiv(py, kCellH) * 2;
	int xr = px % kCellW, yr = py % kCellH;
	// (the pointer is in the left triangle of the cell: the vertical match on its left edge; in the right one: the vertical match of the next cell; at the top: the
	// horizontal match; below the middle: the cell below)
	if (xr <= yr && kCellH - yr >= xr) {
		cy++;
	} else if (kCellW - yr >= xr || yr - kCellH + kCellW >= xr) {
		if (kCellH / 2 < yr)
			cy += 2;
	} else {
		cx++;
		cy++;
	}
}

int MatchsticksPuzzle::countSquares() const {
	bool used[17];
	memset(used, 0, sizeof(used));
	int squares = 0;
	for (int y = 0; y < kRows - 1; y += 2) {
		for (int x = 0; x < kCols - 1; x++) {
			for (int s = 1; s < 6; s++) {
				// the right end of the top edge and the foot of the left edge must be there, else no bigger square starts here either (the original stops looking at once)
				if (!findMatch(x + s - 1, y))
					break;
				const int bottom = y + 2 * s;
				if (!findMatch(x, bottom - 1))
					break;
				int i = 0;
				for (; i < s; i++) {
					if (!findMatch(x + s, y + 1 + 2 * i) || !findMatch(x + i, bottom))
						break;
				}
				if (i < s)
					continue;
				squares++;
				for (i = 0; i < s; i++) {
					used[findMatch(x + i, y)] = true;
					used[findMatch(x, 2 * i + y + 1)] = true;
					used[findMatch(x + s, 2 * i + y + 1)] = true;
					used[findMatch(x + i, bottom)] = true;
				}
			}
		}
	}
	for (int i = 1; i <= _count; i++)           // (a match that is not a side of a square: not solved)
		if (!used[i])
			return 0;
	return squares;
}

void MatchsticksPuzzle::placeHeld() {
	drawMatch(_held.x, _held.y, false);
	Match &m = _match[_sel];
	Match nm = _held;
	if (m.x != _held.x || m.y != _held.y) {
		_moves--;
		nm.moved = true;
		if (_undoCount < 32) {
			_undo[_undoCount].index = _sel;
			_undo[_undoCount].old = m;
		}
		_undoCount++;
		if (!_undoEnabled)
			drawButton(BTN_UNDO, true);
		_undoEnabled = true;
		showMoves();
	}
	m = nm;
}

void MatchsticksPuzzle::undoMove() {
	if (_undoCount == 0)
		return;
	_undoCount--;
	int i = _undo[_undoCount].index;
	eraseMatch(_match[i].x, _match[i].y);
	_match[i] = _undo[_undoCount].old;
	drawMatch(_match[i].x, _match[i].y, false);
	_moves++;
	if (_undoCount == 0) {
		drawButton(BTN_UNDO, false);
		_undoEnabled = false;
	}
	showMoves();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the screen

void MatchsticksPuzzle::drawButton(int i, bool enabled) {
	const Button &b = kButtons[i - 1];
	const int x2 = b.x + kButtonW - 1, y2 = b.y + kButtonH;
	if (enabled) {
		buttonFrame(_s, b.x, b.y, x2, y2, true);
		font1().drawText(_s, b.x + (x2 - b.x + 1 - font1().textWidth(b.label)) / 2, b.y + 2, b.label, 0);
	} else {
		// sub_2AF15: the label is greyed out, every second pixel of the area is the button's colour again (the label is drawn first: this is also the state at the start)
		font1().drawText(_s, b.x + (x2 - b.x + 1 - font1().textWidth(b.label)) / 2, b.y + 2, b.label, 0);
		for (int y = b.y + 2; y <= y2 - 2; y++)
			for (int x = b.x + 3; x <= x2 - 3; x++)
				if (((x + y) & 1) == 0)
					_s.put(x, y, 10);
	}
}

void MatchsticksPuzzle::flashButton(int i) {
	// click_button_?: the label moves one pixel down and right inside a dark frame for 150 ms, then the button is as it was
	const Button &b = kButtons[i - 1];
	const int x2 = b.x + kButtonW - 1, y2 = b.y + kButtonH;
	Surface saved = _s;
	Surface inner(x2 - 2 - (b.x + 1) + 1, y2 - 2 - (b.y + 1) + 1);
	copyBlock(inner, _s, b.x + 1, b.y + 1, x2 - 2, y2 - 2, 0, 0);
	copyBlock(_s, inner, 0, 0, inner.width() - 1, inner.height() - 1, b.x + 2, b.y + 2);
	frameBlock(_s, b.x, b.y, x2, y2, 4);
	_d.passTime(150);
	_s = saved;
}

void MatchsticksPuzzle::showMoves() {
	// sub_694F0: the number of moves left in the box at the top right
	char buf[16];
	snprintf(buf, sizeof(buf), "%d", _moves);
	fillArea(_s, 267, 37, 313, 51, 0x17);
	const Font &f = font13();
	const int w = f.textWidth(buf);
	f.drawText(_s, 266 + 0x16 + f.xCenter() - w / 2, 36 + 9 - f.yCenter(), buf, 15, 0x17);
}

void MatchsticksPuzzle::message(const std::string &text) {
	// sub_69A22: the line at the bottom left, white with a black outline, over the table's picture
	const Font &f = font13();
	const int y = 0xC6 - f.lineHeight();
	showBackground(0, y, kBoardRight, 0xC7);
	f.drawTextOutlined(_s, 2, y, text, 15, 0);
}

void MatchsticksPuzzle::taskMessage() {
	char buf[256];
	snprintf(buf, sizeof(buf), _d._game->messages.string(kMsgTask).c_str(), _moves, _moves == 1 ? "" : "es", _squares);
	message(buf);
}

void MatchsticksPuzzle::fadeOut() {
	byte from[768], pal[768];
	memcpy(from, _s.palette, 768);
	for (int level = 0x40; level >= 0; level -= 4) {
		for (int i = 0; i < 768; i++)
			pal[i] = (byte)(from[i] * level / 0x40);
		_s.setPalette(pal);
		_d.passTime(14);
	}
	memset(pal, 0, sizeof(pal));
	_s.setPalette(pal);
}

void MatchsticksPuzzle::setupScreen() {
	// the table is the picture 0x20 (Screen_SaveSubPalette1 makes it the background, show_background draws it), with the interface's colours in 0..79 and the five of the match
	PicImage img;
	MainScreen::loadPicture(_d._files, 0x20, img);
	byte pal[768];
	memcpy(pal, img.hasPalette ? img.palette : _s.palette, 768);
	for (int i = 0; i < 16; i++)                                        // (the grey ramp of the buttons and the text)
		pal[i * 3] = pal[i * 3 + 1] = pal[i * 3 + 2] = (byte)(i * 63 / 15);
	pal[16 * 3] = 63;                                                   // (the yellow of the highlighted match)
	pal[16 * 3 + 1] = 63;
	pal[16 * 3 + 2] = 0;
	pal[254 * 3] = pal[254 * 3 + 1] = pal[254 * 3 + 2] = 16;
	pal[255 * 3] = pal[255 * 3 + 1] = pal[255 * 3 + 2] = 63;
	for (int i = 0; i < 5; i++)
		for (int k = 0; k < 3; k++)
			pal[(kColourHead + i) * 3 + k] = _d._game->dseg8(kPaletteBytes + 4 * i + k);
	_bg.clear(0);
	drawPicture(_bg, img.x, img.y, &img.pixels[0], img.width, img.height, false);
	_s.clear(0);
	_s.setPalette(pal);
	copyBlock(_s, _bg, 0, 0, 319, 199, 0, 0);
	_d._frameDrawn = false;
	_d._picNum = -1;
	_d._hover.clear();
	// "Moves:" above the box that shows the moves left
	const Font &f = font13();
	const std::string label = "Moves:";
	f.drawTextOutlined(_s, 0x122 - f.textWidthOutlined(label) / 2, 0x22 - f.lineHeight(), label, 15, 0);
	bevelFrame(_s, 0x10A, 0x24, 0x13A, 0x34);
	fillArea(_s, 0x10B, 0x25, 0x139, 0x33, 0x17);
	for (int i = 1; i <= 5; i++)
		drawButton(i, true);
}

void MatchsticksPuzzle::help() {
	// sub_69DD6: the board is covered by a framed page of text with an Ok button
	showBackground(0, 0, kBoardRight, 0xC7);
	frameBlock(_s, 8, 6, 0x100, 0xC1, 0);
	raisedBevel(_s, 9, 7, 0xFF, 0xC0);
	bevelFrame(_s, 0x10, 0x0E, 0xF8, 0xAF);
	TextWindow w;
	w.setup(0x11, 0x0F, 0xF7, 0xAE, &font10(), 15, 0x17);
	fillArea(_s, 0x11, 0x0F, 0xF7, 0xAE, 0x17);
	w.print(_s, _d._game->messages.string(kMsgHelp));
	const int bx = 0x6C, by = 0xB2, bx2 = bx + kButtonW - 1, by2 = by + kButtonH;
	buttonFrame(_s, bx, by, bx2, by2, true);
	font1().drawText(_s, bx + (bx2 - bx + 1 - font1().textWidth("Ok")) / 2, by + 2, "Ok", 0);
	if (_d._input) {
		for (;;) {
			InputEvent e = _d._input->wait();
			if (e.type == InputEvent::Move || e.type == InputEvent::Click) {
				_d._mouseX = e.x;
				_d._mouseY = e.y;
			}
			if (e.type == InputEvent::Key || e.type == InputEvent::Quit)
				break;
			if (e.type == InputEvent::Click && e.x >= bx && e.x <= bx2 && e.y >= by && e.y <= by2)
				break;
		}
	}
	// the button flashes, the page goes and the board is drawn again
	{
		Surface saved = _s;
		const int fx2 = bx2, fy2 = by2;
		Surface inner(fx2 - 2 - (bx + 1) + 1, fy2 - 2 - (by + 1) + 1);
		copyBlock(inner, _s, bx + 1, by + 1, fx2 - 2, fy2 - 2, 0, 0);
		copyBlock(_s, inner, 0, 0, inner.width() - 1, inner.height() - 1, bx + 2, by + 2);
		frameBlock(_s, bx, by, fx2, fy2, 4);
		_d.passTime(150);
		_s = saved;
	}
	showBackground(0, 0, kBoardRight, 0xC7);
	for (int i = 0; i < _count; i++)
		drawMatch(_match[i].x, _match[i].y, false);
	taskMessage();
}

void MatchsticksPuzzle::loadFigure() {
	const Figure &f = kFigures[_level];
	_moves = f.moves;
	_squares = f.squares;
	_count = f.count;
	int maxX = 0, maxY = 0;
	for (int i = 0; i < _count; i++) {
		_match[i].x = f.pos[i][0];
		_match[i].y = f.pos[i][1];
		_match[i].moved = false;
		const int ax = _match[i].x - (_match[i].y % 2);
		if (ax > maxX)
			maxX = ax;
		if (_match[i].y > maxY)
			maxY = _match[i].y;
	}
	// the figure is centred on the board
	const int dx = (kCols - maxX - 1) / 2;
	const int dy = 2 * ((kRows - maxY) / 4);
	for (int i = 0; i < _count; i++) {
		_match[i].x += dx;
		_match[i].y += dy;
	}
	for (int i = 0; i < _count; i++)
		drawMatch(_match[i].x, _match[i].y, false);
	taskMessage();
	_undoCount = 0;
	_holding = false;
	_redraw = false;
	_sceneActive = false;
	showMoves();
	drawButton(BTN_UNDO, false);
	_undoEnabled = false;
	_sel = _count;
}

void MatchsticksPuzzle::capture(int cx, int cy) {
	// Image_Create of the cell around a match: 34 x 29 pixels of the board
	_sceneX = cx * kCellW + kOriginX;
	_sceneY = cdiv(cy, 2) * kCellH + kOriginY;
	_scene = Surface(kCellW, kCellH);
	copyBlock(_scene, _s, _sceneX, _sceneY, _sceneX + kCellW - 1, _sceneY + kCellH - 1, 0, 0);
	_sceneActive = true;
}

void MatchsticksPuzzle::restoreScene() {
	if (!_sceneActive)
		return;
	copyBlock(_s, _scene, 0, 0, kCellW - 1, kCellH - 1, _sceneX, _sceneY);
	_sceneActive = false;
}

void MatchsticksPuzzle::pickUpOrMove() {
	if (!_holding) {
		// the selected match is lifted off the board
		_held = _match[_sel];
		eraseMatch(_held.x, _held.y);
	} else {
		restoreScene();
	}
	if (!_mouseMode) {
		// with the keys the pointer goes with the match
		const bool odd = (_held.y & 1) != 0;
		_d._mouseX = _held.x * kCellW + kOriginX + (odd ? 2 : kCellW / 2);
		_d._mouseY = cdiv(_held.y, 2) * kCellH + kOriginY + (odd ? kCellH / 2 : 2);
	}
	capture(_held.x, _held.y);
	drawMatch(_held.x, _held.y, true);
	_holding = true;
	_redraw = false;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the input

int MatchsticksPuzzle::normaliseKey(int k) {
	if (k >= 'a' && k <= 'z')
		k -= 32;
	if (k == 37)                      // (the Windows frontend hands out its own codes for the cursor keys it does not know)
		return KEY_LEFT;
	if (k == 39)
		return KEY_RIGHT;
	return k;
}

int MatchsticksPuzzle::hitButton(int x, int y) const {
	for (int i = 1; i <= 5; i++) {
		const Button &b = kButtons[i - 1];
		if (x >= b.x && x < b.x + kButtonW && y >= b.y && y <= b.y + kButtonH)
			return i;
	}
	return 0;
}

MatchsticksPuzzle::Result MatchsticksPuzzle::cycle(bool forward, bool cancelHold) {
	if (cancelHold && _holding) {
		// the match that is held goes back where it was
		restoreScene();
		drawMatch(_match[_sel].x, _match[_sel].y, false);
		_holding = false;
	}
	if (_count) {
		for (int n = 0; n < _count; n++) {
			if (forward) {
				if (++_sel >= _count)
					_sel = 0;
			} else if (_sel == 0) {
				_sel = _count - 1;
			} else {
				_sel--;
			}
			if (!_match[_sel].moved)
				break;
		}
	}
	_redraw = true;
	return Continue;
}

MatchsticksPuzzle::Result MatchsticksPuzzle::navigate(bool next) {
	// Prev / Next: the neighbouring puzzle; while the player has not been through all of them only the ones not solved yet count
	const int old = _level;
	int n = 0;
	for (;;) {
		if (next) {
			if (++_level >= kLevels) {
				_level = old;
				break;
			}
		} else {
			if (_level == 0) {
				_level = old;                                   // (nothing before this one that is open: the puzzle stays)
				break;
			}
			_level--;
		}
		if (!_first || !solved(_level))
			break;
		if (++n >= kLevels)
			break;
	}
	return _moves ? Reload : Evaluate;
}

void MatchsticksPuzzle::track(int mx, int my) {
	int cx, cy;
	cellAt(mx, my, cx, cy);
	if (cx < 0) {
		cx = 0;
	} else if ((cy % 2) + kCols - 1 < cx) {
		cx = kCols - 1;
	}
	if (cy < 0)
		cy = 0;
	else if (cy >= kRows)
		cy = kRows - 1;
	if (_held.x != cx || _held.y != cy) {
		_held.x = cx;
		_held.y = cy;
		_redraw = true;
	}
}

void MatchsticksPuzzle::dropAtPointer() {
	const int there = findMatch(_held.x, _held.y);
	if (there && there - _sel - 1 != 0) {
		message(_d._game->messages.string(kMsgThere));         // (another match is there already: the held one stays in the hand)
		return;
	}
	_sceneActive = false;
	placeHeld();
	_holding = false;
}

MatchsticksPuzzle::Result MatchsticksPuzzle::move(int x, int y) {
	if (_holding) {
		_mouseMode = true;
		track(x, y);
		if (_redraw)
			pickUpOrMove();
	}
	return Continue;
}

MatchsticksPuzzle::Result MatchsticksPuzzle::click(int x, int y) {
	_mouseMode = true;
	if (!_holding) {
		const int b = hitButton(x, y);
		if (b) {
			flashButton(b);
			switch (b) {
			case BTN_HELP:
				help();
				return Continue;
			case BTN_PREV:
				return navigate(false);
			case BTN_NEXT:
				return navigate(true);
			case BTN_UNDO:
				undoMove();
				return Continue;
			default:
				return Exit;
			}
		}
		int cx, cy;
		cellAt(x, y, cx, cy);
		_sel = findMatch(cx, cy);
		if (!_sel)
			return Continue;
		_sel--;
		if (_match[_sel].moved) {
			message(_d._game->messages.string(kMsgMoved));
			return Continue;
		}
		_redraw = true;
		pickUpOrMove();
		return Continue;
	}
	// a match is held: the click puts it down where the pointer is
	track(x, y);
	if (_redraw)
		pickUpOrMove();
	dropAtPointer();
	return Continue;
}

MatchsticksPuzzle::Result MatchsticksPuzzle::key(int k) {
	_mouseMode = false;
	switch (k) {
	case 'H':
	case KEY_F1:
		flashButton(BTN_HELP);
		help();
		return Continue;
	case 'P':
	case KEY_F2:
		flashButton(BTN_PREV);
		return navigate(false);
	case 'N':
	case KEY_F3:
		flashButton(BTN_NEXT);
		return navigate(true);
	case 'U':
	case KEY_F4:
		flashButton(BTN_UNDO);
		undoMove();
		return Continue;
	case KEY_ESC:
	case 'D':
	case KEY_F5:
		flashButton(BTN_DONE);
		return Exit;
	case KEY_TAB:
	case '+':
	case '=':
		cycle(true, true);
		break;
	case KEY_BACKTAB:
	case '-':
		cycle(false, true);
		break;
	case KEY_LEFT:
		if (_holding && _held.x > 0) {
			_held.x--;
			_redraw = true;
		}
		break;
	case KEY_RIGHT:
		if (_holding && (_held.y % 2) + kCols - 1 > _held.x) {
			_held.x++;
			_redraw = true;
		}
		break;
	case KEY_UP:
	case KEY_DOWN:
		if (_holding && (k == KEY_UP ? _held.y > 0 : kRows - 1 > _held.y)) {
			_held.y += k == KEY_UP ? -1 : 1;
			if ((_held.y % 2) + kCols - 1 <= _held.x)
				_held.x--;
			_redraw = true;
		}
		break;
	case KEY_ENTER:
	case KEY_SPACE:
		if (_holding) {
			_sceneActive = false;
			placeHeld();
			_holding = false;
		} else {
			cycle(true, false);
		}
		break;
	default:
		break;
	}
	if (_redraw)
		pickUpOrMove();
	return Continue;
}

bool MatchsticksPuzzle::pauseFor(unsigned ms) {
	InputEvent e = _d.pauseOn(_d._input, ms);
	return e.type != InputEvent::Quit;
}

MatchsticksPuzzle::Result MatchsticksPuzzle::evaluate() {
	// the last move has been made: is the figure right?
	if (countSquares() == _squares) {
		solved(_level) = 1;
		_var2 = 0;
		for (int i = 0; i < 12; i++)
			if (solved(i))
				_var2++;
		if (_var2 == 11)
			message("Correct.");
		else
			message(_d._game->messages.string(kMsgCorrect));
		if (++_level >= kLevels)
			_level = 0;
	} else {
		message(_d._game->messages.string(kMsgWrong));
	}
	if (!pauseFor(1375))
		_quit = true;
	// (all eleven are solved while the player went through them for the first time: that is all, the puzzle is over)
	if (_quit || (_var2 == kLevels && _first))
		return Exit;
	return Reload;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the puzzle

int MatchsticksPuzzle::run(bool first) {
	Game &g = *_d._game;
	_first = first;
	g.call_object_handler(g.state.v.current_room, 0x18);
	fadeOut();
	setupScreen();
	_level = 0;

	for (;;) {
		// (loc_6A23F) the puzzle to show: the first one not solved yet while the player is going through them for the first time
		if (_first) {
			int n = 0;
			while (n < kLevels && solved(_level)) {
				if (++_level >= kLevels)
					_level = 0;
				n++;
			}
			if (n >= kLevels) {
				_first = false;
				_level = 0;
			}
		}
		loadFigure();

		Result r = Continue;
		if (_d._input) {
			while (r == Continue) {
				InputEvent e = _d._input->wait();
				switch (e.type) {
				case InputEvent::Quit:
					r = Exit;
					break;
				case InputEvent::Key:
					r = key(normaliseKey(e.key));
					break;
				case InputEvent::Click:
					_d._mouseX = e.x;
					_d._mouseY = e.y;
					r = click(e.x, e.y);
					break;
				case InputEvent::Move:
					_d._mouseX = e.x;
					_d._mouseY = e.y;
					r = move(e.x, e.y);
					break;
				default:
					break;
				}
				if (r == Continue && _moves == 0)
					r = Evaluate;
			}
		} else {
			r = Exit;
		}
		if (r == Evaluate) {
			if (_sceneActive && _holding)
				_sceneActive = false;
			r = _moves == 0 ? evaluate() : Reload;
		} else if (r == Reload && _moves == 0) {
			r = evaluate();
		}
		if (r == Exit)
			break;
		showBackground(0, 0, kBoardRight, 0xC7);
	}

	_sceneActive = false;
	fadeOut();
	_d._game->RoomItem_Draw(0x10);
	return solvedCount();
}

int Display::matchsticks(bool first) {
	MatchsticksPuzzle puzzle(*this);
	setCursor(Arrow);
	const int solved = puzzle.run(first);
	setCursor(Hourglass);                          // (the game goes on drawing: sub_69FF7 ends with the hourglass)
	return solved;
}

} // namespace Xanth
