/* The sliding-blocks puzzle (sub_31301, an overlay thunk to sub_6C42D of the original): a full-screen puzzle on the wooden background (XANTH_00 picture 0x20) with three
 * levels. Blocks of four shapes (small 1x1, wide 2x1, tall 1x2, large 2x2) lie on a board of 24 x 20 pixel cells with two cells free; the large block has to be moved to
 * the corner the message at the bottom names. The buttons Help, Next (the next level), Undo, Reset (the level again) and Done (give up) are on the right.
 *
 * A block is picked up with a click (it turns yellow and follows the pointer; it cannot be pushed through other blocks: it slides first right, then left, down and
 * up as far as the way is free), and put down with a click again, or - if the button was held while the block was moved - by letting the button go. The keys do the
 * same: Tab / Shift-Tab (or + and -) pick up the next movable block, the arrow keys move it, Enter or Space puts it down; H, N, U, R and D (or F1 .. F5) are the
 * buttons, Esc is Done. The function returns whether the puzzle was solved (the large block in the corner of the message).
 *
 * The routines are named after those of the original they replace; they draw as it does (the same pixels, in the same colours of the extra palette entries 0x50..0x59).
 */
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "legend/draw.h"
#include "legend/textwindow.h"
#include "xanth/display.h"

namespace Xanth {

using namespace Legend;

namespace {

const int kCellW = 24, kCellH = 20;
const int kStride = 6;                          // the grid has 6 columns and 5 rows (one byte per cell: the block number + 1, 0 = free)
const int kShapeW[5] = {0, 1, 2, 1, 2};         // the shapes 1..4: small, wide, tall, large
const int kShapeH[5] = {0, 1, 1, 2, 2};
const char *const kShapeName[5] = {"", "small", "wide", "tall", "large"};

struct Piece {
	int shape, x, y;
};
struct Level {
	int w, h;                                   // the board in cells
	int goalPiece, goalX, goalY;                // the block that has to go to a cell
	int count;
	Piece pieces[16];
};

const Level kLevels[3] = {
	{4, 5, 0, 0, 3, 9, {{4, 0, 0}, {2, 2, 0}, {2, 2, 1}, {1, 0, 2}, {1, 1, 2}, {3, 0, 3}, {3, 1, 3}, {2, 2, 3}, {2, 2, 4}}},
	{6, 5, 0, 4, 3, 14, {{4, 0, 0}, {2, 2, 0}, {2, 2, 1}, {3, 4, 0}, {3, 5, 0}, {1, 0, 2}, {1, 1, 2}, {2, 4, 2}, {2, 0, 3}, {2, 0, 4}, {3, 2, 3}, {3, 3, 3}, {2, 4, 3}, {2, 4, 4}}},
	{6, 5, 12, 0, 3, 13, {{4, 0, 0}, {2, 2, 0}, {2, 4, 0}, {1, 2, 1}, {1, 3, 1}, {3, 4, 1}, {3, 5, 1}, {2, 0, 2}, {2, 2, 2}, {3, 0, 3}, {3, 1, 3}, {2, 2, 4}, {4, 4, 3}}},
};

// the buttons (draw_button at x, y, width 48, height 12): Help, Next, Undo, Reset, Done
struct ButtonDef {
	int x, y;
	const char *label;
};
const ButtonDef kButtons[5] = {{266, 120, "Help"}, {266, 136, "Next"}, {266, 152, "Undo"}, {266, 168, "Reset"}, {266, 184, "Done"}};
const int kButtonW = 48, kButtonH = 12;
enum { kHelp, kNext, kUndo, kReset, kDone };

// the extra palette entries: the purple of the blocks (0x50 light, 0x51 face, 0x52 dark), the greys of the board (0x53 .. 0x56), the yellow of a block that is held (0x57 .. 0x59)
const byte kPurple[9] = {0x3A, 0x00, 0x3C, 0x31, 0x00, 0x32, 0x28, 0x00, 0x2A};
const byte kGreys[12] = {0x34, 0x34, 0x34, 0x23, 0x23, 0x23, 0x1D, 0x1D, 0x1D, 0x13, 0x13, 0x13};
const byte kYellow[9] = {0x3F, 0x3E, 0x00, 0x37, 0x38, 0x00, 0x2F, 0x2C, 0x00};
enum { cPurpleLight = 0x50, cPurple = 0x51, cPurpleDark = 0x52, cGrey1 = 0x53, cFloor = 0x54, cShadow = 0x55, cGrey4 = 0x56, cYellowLight = 0x57, cYellow = 0x58, cYellowDark = 0x59 };

const int kMsgBlock = 0x44;                     // the texts of the puzzle in XANTHSTR.DAT: 0 the help, 1 the goal
const int kUndoDepth = 256;

} // namespace

class SlidingBlocks {
public:
	explicit SlidingBlocks(Display &d) : _d(d), _s(d._screen), _wood(320, 200) {}
	int run();

private:
	struct Undo {
		int idx;
		Piece old;
	};

	// ---- the graphics layer of the original: a current colour, solid fills, a pen and lines (inclusive of both ends)
	void setColor(int c) { _col = c; }
	void fill(int x1, int y1, int x2, int y2) {
		if (x1 > x2)
			std::swap(x1, x2);
		if (y1 > y2)
			std::swap(y1, y2);
		fillArea(_s, x1, y1, x2, y2, (byte)_col);
	}
	void outline(int x1, int y1, int x2, int y2) {
		for (int x = x1; x <= x2; x++) {
			_s.put(x, y1, (byte)_col);
			_s.put(x, y2, (byte)_col);
		}
		for (int y = y1; y <= y2; y++) {
			_s.put(x1, y, (byte)_col);
			_s.put(x2, y, (byte)_col);
		}
	}
	void line(int x1, int y1, int x2, int y2) {
		int dx = x2 > x1 ? x2 - x1 : x1 - x2, dy = y2 > y1 ? y2 - y1 : y1 - y2;
		int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1;
		int err = dx - dy;
		for (;;) {
			_s.put(x1, y1, (byte)_col);
			if (x1 == x2 && y1 == y2)
				break;
			int e2 = 2 * err;
			if (e2 > -dy) {
				err -= dy;
				x1 += sx;
			}
			if (e2 < dx) {
				err += dx;
				y1 += sy;
			}
		}
	}
	void moveTo(int x, int y) {
		_penX = x;
		_penY = y;
	}
	void lineTo(int x, int y) {
		line(_penX, _penY, x, y);
		_penX = x;
		_penY = y;
	}
	/** show_background: the wooden picture over a rectangle. */
	void background(int x1, int y1, int x2, int y2) {
		for (int y = std::max(y1, 0); y <= std::min(y2, 199); y++)
			for (int x = std::max(x1, 0); x <= std::min(x2, 319); x++)
				_s.put(x, y, _wood.get(x, y));
	}

	// ---- the board
	int cell(int i) const { return i >= 0 && i < kStride * 5 ? _grid[i] : 0; }
	static int shapeW(const Piece &p) { return kShapeW[p.shape]; }
	static int shapeH(const Piece &p) { return kShapeH[p.shape]; }
	void drawFrame();                                   // sub_6BE0A
	void drawPiece(const Piece &p, int id);             // sub_6B4ED: id 0 = the held (yellow) block, otherwise a block on the board (the grid gets its number)
	void erasePiece(const Piece &p);                    // sub_6AF90: the cells it covered show the board again
	bool slide(Piece &p, int ty, int tx);               // sub_6B989: toward the cell (tx, ty) as far as the way is free; true if it moved
	void commit(const Piece &np, int idx);              // sub_6BC79: puts the block down (and remembers the move for Undo)
	void undoMove();                                    // sub_6BFC1
	void findMovable();                                 // sub_6BD7D: the blocks that can move at all, for Tab
	void initLevel();                                   // sub_6C067
	void showGoal();                                    // the message of the level (sub_6BF2B)
	void printMessage(const std::string &text);
	std::string format(std::string fmt, const std::vector<std::string> &args) const;
	void help();                                        // sub_6C11D
	void solvedFlash();                                 // sub_6C3A0
	void drawAllPieces();

	// ---- the buttons
	void drawButton(int i);
	void undoEnabled(bool on);
	void flashButton(int i);                            // click_button_: the button pressed and let go
	int buttonAt(int x, int y) const;

	// ---- input
	InputEvent next(unsigned ms);
	void delay(unsigned ms);
	void waitRelease();                                 // sub_28778
	void poll();                                        // the mouse part of the loop
	void key(int k);
	void refresh();
	void drop();
	bool checkSolved();
	void setPalette(bool yellow);

	Display &_d;
	Surface &_s;
	Surface _wood;
	PicImage _woodPic;
	byte _pal[768];
	int _col = 0, _penX = 0, _penY = 0;

	// the level
	int _level = 0;
	const Level *_lv = nullptr;
	int _W = 0, _H = 0, _X0 = 0, _Y0 = 0, _count = 0;
	Piece _p[16];
	byte _grid[kStride * 5];
	Undo _undo[kUndoDepth];
	int _depth = 0;
	int _mov[16], _movN = 0;

	// the held block
	int _sel = 0;                                       // var_6: the block that is picked up (or chosen), _count = none
	Piece _copy;
	bool _floating = false;                             // var_A: a block is held
	bool _drag = false;                                 // var_C: it is carried with the button held (it is put down when the button is let go)
	bool _refresh = false;                              // var_E
	bool _mouseMode = false;                            // var_10: the last thing the player used was the mouse (otherwise the pointer is moved with the keys)
	int _offX = 0, _offY = 0;                           // where the block is held
	std::vector<byte> _scene;                           // what was under the held block (48 x 40 pixels at _sceneX, _sceneY)
	int _sceneX = 0, _sceneY = 0;
	bool _sceneOn = false;
	unsigned _deadline = 0;

	// the player
	int _xPos = 0, _yPos = 0;
	bool _buttons = false, _seen = false;               // the button now, and the state the last look at the mouse saw (var_14 / var_16)
	std::deque<InputEvent> _pending;                    // what came while the puzzle was busy (a key is not lost during the flash of a button)
	bool _release = false;                              // the source reports the button being let go
	bool _quit = false, _done = false;
	int _result = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------- the board
void SlidingBlocks::drawFrame() {
	// sub_6BE0A: the frame of the board, five pixels around the cells
	int x1 = _X0 - 5, y1 = _Y0 - 5, x2 = _X0 + _W * kCellW + 4, y2 = _Y0 + _H * kCellH + 4;
	setColor(cFloor);
	fill(x1, y1, x2, y2);
	setColor(cGrey1);
	moveTo(x1, y2);
	lineTo(x1, y1);
	lineTo(x2, y1);
	moveTo(x1 + 5, y2 - 4);
	lineTo(x2 - 4, y2 - 4);
	lineTo(x2 - 4, y1 + 5);
	setColor(cGrey4);
	moveTo(x1 + 4, y2 - 4);
	lineTo(x1 + 4, y1 + 4);
	lineTo(x2 - 4, y1 + 4);
	moveTo(x1 + 1, y2);
	lineTo(x2, y2);
	lineTo(x2, y1);
}

void SlidingBlocks::drawPiece(const Piece &p, int id) {
	const int w = shapeW(p), h = shapeH(p);
	const int X = p.x * kCellW + _X0, Y = p.y * kCellH + _Y0;
	const int XR = w * kCellW + X - 1, YB = h * kCellH + Y - 1;
	setColor(id ? cPurple : cYellow);
	fill(X + 1, Y + 1, XR - 1, YB - 1);
	setColor(id ? cPurpleLight : cYellowLight);
	moveTo(X, YB - 1);
	lineTo(X, Y);
	lineTo(XR - 1, Y);
	setColor(id ? cPurpleDark : cYellowDark);
	moveTo(X, YB);
	lineTo(XR, YB);
	lineTo(XR, Y);
	if (!id)
		return;
	// the shadow on the board: three pixels below and to the right of the block where the cells there are free
	setColor(cShadow);
	const int below = p.y + h, right = p.x + w;
	if (right < _W && below < _H && cell(below * kStride + right - 1) != 0 && cell((below - 1) * kStride + right) != 0 && cell(below * kStride + right) == 0)
		fill(XR + 1, YB + 1, XR + 3, YB + 3);
	if (below < _H) {
		int cx = p.x * kCellW + _X0, cxr = cx + kCellW - 1;
		for (int c = p.x; c < right; c++, cx += kCellW, cxr += kCellW) {
			if (cell(below * kStride + c) != 0)
				continue;
			for (int k = 1; k < 4; k++) {
				int sx = (c <= p.x && c != 0 && cell(below * kStride + c - 7) == 0 && cell(below * kStride + c - 1) == 0) ? cx + k : cx;
				int ex = (_W > c + 1 && cell(below * kStride + c + 1) == 0) ? cxr + k : cxr;
				moveTo(sx, YB + k);
				lineTo(ex, YB + k);
			}
		}
	}
	if (right < _W) {
		int ry = p.y * kCellH + _Y0, ryb = ry + kCellH - 1;
		for (int r = p.y; r < below; r++, ry += kCellH, ryb += kCellH) {
			if (cell(r * kStride + right) != 0)
				continue;
			for (int k = 1; k < 4; k++) {
				int sy = (r <= p.y && r * kStride != 0 && cell(r * kStride + right - 7) == 0 && cell(r * kStride + right - 6) == 0) ? ry + k : ry;
				int ey = (_H > r + 1 && cell(r * kStride + right + 6) == 0) ? ryb + k : ryb;
				moveTo(XR + k, sy);
				lineTo(XR + k, ey);
			}
		}
	}
	for (int r = p.y; r < below; r++)
		for (int c = p.x; c < right; c++)
			_grid[r * kStride + c] = (byte)id;
}

void SlidingBlocks::erasePiece(const Piece &p) {
	const int w = shapeW(p), h = shapeH(p);
	for (int r = 0; r < h; r++)
		for (int c = 0; c < w; c++)
			_grid[(p.y + r) * kStride + p.x + c] = 0;
	int y1 = p.y * kCellH + _Y0, y2 = y1 + kCellH - 1;
	for (int row = p.y; row < p.y + h; row++, y1 += kCellH, y2 += kCellH) {
		const int R = row * kStride;
		int X10 = p.x * kCellW + _X0, X1 = X10 + kCellW - 1;
		for (int col = p.x; col < p.x + w; col++, X10 += kCellW, X1 += kCellW) {
			setColor(cFloor);
			fill(X10, y1, X1, y2);
			// what the free cell to the right shows of the shadow
			if (_W > col + 1 && cell(R + col + 1) == 0) {
				if (R != 0 && cell(R + col - 6) == 0 && cell(R + col - 5) == 0) {
					fill(X1 + 1, y1, X1 + 3, y2);
				} else {
					fill(X1 + 1, y1 + 3, X1 + 3, y2);
					if (R != 0 && cell(R + col - 6) == 0)
						for (int k = 1; k < 4; k++)
							line(X1 + k, y1 + k - 1, X1 + k, y1 + 2);
				}
			}
			// below
			if (_H > row + 1 && cell(R + col + 6) == 0) {
				if (col != 0 && cell(R + col - 1) == 0 && cell(R + col + 5) == 0) {
					fill(X10, y2 + 1, X1, y2 + 3);
				} else {
					fill(X10 + 3, y1 + 1, X1, y2 + 3);
					if (col != 0 && cell(R + col - 1) == 0)
						for (int k = 1; k < 4; k++)
							line(X10 + k - 1, y2 + k, X10 + 2, y2 + k);
				}
			}
			// the corner
			if (_W > col + 1 && _H > row + 1 && cell(R + col + 7) == 0) {
				if (cell(R + col + 1) == 0 && cell(R + col + 6) == 0) {
					fill(X1 + 1, y2 + 1, X1 + 3, y2 + 3);
				} else if (cell(R + col + 1) == 0) {
					for (int k = 1; k < 4; k++)
						line(X1 + k, y2 + k, X1 + 3, y2 + k);
				} else if (cell(R + col + 6) == 0) {
					for (int k = 1; k < 4; k++)
						line(X1, y2 + k, X1 + k, y2 + k);
				}
			}
			// the shadow the neighbours throw on this cell: top left corner, top edge, left edge
			setColor(cShadow);
			if ((col == 0 && R == 0) || (col != 0 && R != 0 && cell(R + col - 7) != 0 && cell(R + col - 1) == 0 && cell(R + col - 6) == 0))
				fill(X10, y1, X10 + 2, y1 + 2);
			if (R == 0 || cell(R + col - 6) != 0) {
				if (R == 0 || col == 0) {
					fill(X10, y1, X1, y1 + 2);
				} else if (cell(R + col - 7) == 0 && cell(R + col - 1) == 0) {
					for (int k = 0; k < 3; k++)
						line(X10 + k, y1 + k, X1, y1 + k);
				} else {
					fill(X10, y1, X1, y1 + 2);
				}
			}
			if (col == 0 || cell(R + col - 1) != 0) {
				if (R == 0 || cell(R + col - 6) != 0) {
					fill(X10, y1 + 3, X10 + 2, y2);
				} else if (col != 0 && cell(R + col - 7) == 0) {
					for (int k = 0; k < 3; k++)
						line(X10 + k, y1 + k, X10 + k, y2);
				} else {
					fill(X10, y1, X10 + 2, y2);
				}
			}
		}
	}
}

bool SlidingBlocks::slide(Piece &p, int ty, int tx) {
	bool moved = false;
	const int w = shapeW(p), h = shapeH(p);
	const int s = p.shape;
	// right
	if (p.x + w < _W) {
		while (p.x < tx) {
			const int b = p.y * kStride + p.x;
			if (((s != 1 && s != 3) || cell(b + 1) == 0) && (s != 3 || cell(b + 7) == 0) && ((s != 4 && s != 2) || cell(b + 2) == 0) && (s != 4 || cell(b + 8) == 0)) {
				p.x++;
				moved = true;
				if (p.x + w < _W)
					continue;
			}
			break;
		}
	}
	// left
	if (p.x != 0) {
		do {
			if (p.x <= tx)
				break;
			const int b = p.y * kStride + p.x;
			if (cell(b - 1) == 0 && ((s != 4 && s != 3) || cell(b + 5) == 0)) {
				moved = true;
				p.x--;
				continue;
			}
			break;
		} while (p.x != 0);
	}
	// down
	if (p.y + h < _H) {
		while (p.y < ty) {
			const int b = p.y * kStride + p.x;
			if (((s != 1 && s != 2) || cell(b + 6) == 0) && (s != 2 || cell(b + 7) == 0) && ((s != 4 && s != 3) || cell(b + 12) == 0) && (s != 4 || cell(b + 13) == 0)) {
				p.y++;
				moved = true;
				if (p.y + h < _H)
					continue;
			}
			break;
		}
	}
	// up
	if (p.y != 0) {
		do {
			if (p.y <= ty)
				break;
			const int b = p.y * kStride + p.x;
			if (cell(b - 6) != 0)
				return moved;
			if ((s == 4 || s == 2) && cell(b - 5) != 0)
				return moved;
			moved = true;
			p.y--;
		} while (p.y != 0);
	}
	return moved;
}

void SlidingBlocks::commit(const Piece &np, int idx) {
	drawPiece(np, idx + 1);
	if (_p[idx].x == np.x && _p[idx].y == np.y) {
		_p[idx] = np;
		return;
	}
	if (_depth + 1 >= kUndoDepth) {
		memmove(_undo, _undo + 1, sizeof(Undo) * (kUndoDepth - 1));
		_depth--;
	}
	_undo[_depth].idx = idx;
	_undo[_depth].old = _p[idx];
	_depth++;
	undoEnabled(true);
	_p[idx] = np;
}

void SlidingBlocks::undoMove() {
	if (_depth == 0)
		return;
	_depth--;
	const Undo e = _undo[_depth];
	erasePiece(_p[e.idx]);
	_p[e.idx] = e.old;
	drawPiece(e.old, e.idx + 1);
	if (_depth == 0)
		undoEnabled(false);
	findMovable();
}

void SlidingBlocks::findMovable() {
	static const int kDir[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	_movN = 0;
	for (int i = 0; i < _count; i++) {
		for (int d = 0; d < 4; d++) {
			Piece c = _p[i];
			if (slide(c, c.y + kDir[d][1], c.x + kDir[d][0])) {
				_mov[_movN++] = i + 1;
				break;
			}
		}
	}
}

void SlidingBlocks::drawAllPieces() {
	for (int i = 0; i < _count; i++)
		drawPiece(_p[i], i + 1);
}

void SlidingBlocks::initLevel() {
	for (int i = 0; i < _count; i++)
		_p[i] = _lv->pieces[i];
	memset(_grid, 0, sizeof(_grid));
	drawFrame();
	drawAllPieces();
	_depth = 0;
	undoEnabled(false);
	findMovable();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the texts
std::string SlidingBlocks::format(std::string fmt, const std::vector<std::string> &args) const {
	std::string out;
	size_t next = 0;
	for (size_t i = 0; i < fmt.size(); i++) {
		if (fmt[i] == '%' && i + 1 < fmt.size() && fmt[i + 1] == 's') {
			if (next < args.size())
				out += args[next++];
			i++;
		} else {
			out += fmt[i];
		}
	}
	return out;
}

void SlidingBlocks::printMessage(const std::string &text) {
	const Font &font = _d._ms.font13();
	const int top = 198 - 2 * font.lineHeight() - font.yCenter();
	background(0, top, 0x109, 0xC7);
	TextWindow w;
	w.setup(0, top, 0x109, 0xC7, &font, 15, -1);
	w.setOutline(0);
	w.print(_s, text);
}

void SlidingBlocks::showGoal() {
	// "Move the large block from the lower-right corner to the upper-left corner."
	const Piece &p = _lv->pieces[_lv->goalPiece];
	std::vector<std::string> a;
	a.push_back(p.y != 0 ? "lower" : "upper");
	a.push_back(p.x != 0 ? "right" : "left");
	a.push_back(_lv->goalY != 0 ? "lower" : "upper");
	a.push_back(_lv->goalX != 0 ? "right" : "left");
	printMessage(format(_d._game->messages.string(MSG(kMsgBlock, 1)), a));
}

void SlidingBlocks::help() {
	background(0, 0, 0x109, 0xB0);
	setColor(0);
	outline(8, 6, 0x100, 0xB0);
	raisedBevel(_s, 9, 7, 0xFF, 0xAF);
	bevelFrame(_s, 0x10, 0xE, 0xF8, 0x9A);
	const Piece &p = _lv->pieces[_lv->goalPiece];
	std::vector<std::string> a;
	a.push_back(kShapeName[p.shape]);
	a.push_back(p.y != 0 ? "lower" : "upper");
	a.push_back(p.x != 0 ? "right" : "left");
	a.push_back(_lv->goalY != 0 ? "lower" : "upper");
	a.push_back(_lv->goalX != 0 ? "right" : "left");
	const Font &font = _d._ms.font10();
	TextWindow w;
	w.setup(0x11, 0xF, 0xF7, 0x99, &font, 15, 0x17);
	fillArea(_s, 0x11, 0xF, 0xF7, 0x99, 0x17);          // (the window is cleared first: the page is one square, not the text's own lines)
	// (the first text window of the original has the same box: the dialog's button is added to it)
	const int bx1 = 0x6C, by1 = 0x9F;
	{
		const Font &f1 = _d._ms.font1();
		buttonFrame(_s, bx1, by1, bx1 + kButtonW - 1, by1 + kButtonH - 1, true);
		f1.drawText(_s, bx1 + (kButtonW - f1.textWidth("Ok")) / 2, by1 + 2, "Ok", 0);
	}
	w.print(_s, format(_d._game->messages.string(MSG(kMsgBlock, 0)), a));
	// a key (it is taken) or a click on Ok ends it
	for (;;) {
		InputEvent e = next(20);
		if (e.type == InputEvent::Quit) {
			_quit = true;
			return;
		}
		if (e.type == InputEvent::Key)
			break;
		if (e.type == InputEvent::Move || e.type == InputEvent::Click) {
			_xPos = e.x;
			_yPos = e.y;
			_d._mouseX = e.x;
			_d._mouseY = e.y;
			if (e.type == InputEvent::Click && e.x >= bx1 && e.x < bx1 + kButtonW && e.y >= by1 && e.y < by1 + kButtonH)
				break;
		}
	}
	// the button is pressed and let go
	{
		const int x1 = bx1, y1 = by1, x2 = bx1 + kButtonW - 1, y2 = by1 + kButtonH - 1;
		std::vector<byte> cap;
		const int cw = x2 - 2 - (x1 + 1) + 1, ch = y2 - 2 - (y1 + 1) + 1;
		for (int y = 0; y < ch; y++)
			for (int x = 0; x < cw; x++)
				cap.push_back(_s.get(x1 + 1 + x, y1 + 1 + y));
		for (int y = 0; y < ch; y++)
			for (int x = 0; x < cw; x++)
				_s.put(x1 + 2 + x, y1 + 2 + y, cap[y * cw + x]);
		setColor(4);
		outline(x1, y1, x2, y2);
		delay(150);
		waitRelease();
	}
	background(0, 0, 0x109, 0xB0);
	drawFrame();
	drawAllPieces();
}

void SlidingBlocks::setPalette(bool yellow) {
	// sub_6C3A0: the purple of the blocks becomes yellow for a moment
	memcpy(_pal + cPurpleLight * 3, yellow ? kYellow : kPurple, 9);
	_s.setPalette(_pal);
}

void SlidingBlocks::solvedFlash() {
	for (int i = 0; i < 8; i++) {
		setPalette(true);
		delay(3 * 14);
		setPalette(false);
		delay(3 * 14);
	}
	delay(1000);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the buttons
void SlidingBlocks::drawButton(int i) {
	const ButtonDef &b = kButtons[i];
	const Font &font = _d._ms.font1();
	buttonFrame(_s, b.x, b.y, b.x + kButtonW - 1, b.y + kButtonH - 1, true);
	font.drawText(_s, b.x + (kButtonW - font.textWidth(b.label)) / 2, b.y + 2, b.label, 0);
}

void SlidingBlocks::undoEnabled(bool on) {
	const ButtonDef &b = kButtons[kUndo];
	if (on) {
		const Font &font = _d._ms.font1();
		font.drawText(_s, b.x + (kButtonW - font.textWidth(b.label)) / 2, b.y + 2, b.label, 0);
	} else {
		// the label is greyed out: every second pixel of the area is the button's colour again
		for (int y = b.y + 2; y <= b.y + kButtonH - 1 - 2; y++)
			for (int x = b.x + 3; x <= b.x + kButtonW - 1 - 3; x++)
				if (((x + y) & 1) == 0)
					_s.put(x, y, 10);
	}
}

void SlidingBlocks::flashButton(int i) {
	const int x1 = kButtons[i].x, y1 = kButtons[i].y, x2 = x1 + kButtonW - 1, y2 = y1 + kButtonH - 1;
	const int cw = x2 - 2 - (x1 + 1) + 1, ch = y2 - 2 - (y1 + 1) + 1;
	std::vector<byte> cap;
	for (int y = 0; y < ch; y++)
		for (int x = 0; x < cw; x++)
			cap.push_back(_s.get(x1 + 1 + x, y1 + 1 + y));
	for (int y = 0; y < ch; y++)
		for (int x = 0; x < cw; x++)
			_s.put(x1 + 2 + x, y1 + 2 + y, cap[y * cw + x]);
	setColor(4);
	outline(x1, y1, x2, y2);
	delay(150);
	waitRelease();
	for (int y = 0; y < ch; y++)
		for (int x = 0; x < cw; x++)
			_s.put(x1 + 1 + x, y1 + 1 + y, cap[y * cw + x]);
	setColor(10);
	outline(x1 + 1, y1 + 1, x2 - 1, y2 - 1);
	setColor(15);
	moveTo(x1, y2 - 1);
	lineTo(x1, y1);
	lineTo(x2, y1);
	setColor(6);
	moveTo(x1 + 1, y2);
	lineTo(x2, y2);
	lineTo(x2, y1 + 1);
}

int SlidingBlocks::buttonAt(int x, int y) const {
	for (int i = 0; i < 5; i++)
		if (x >= kButtons[i].x && x < kButtons[i].x + kButtonW && y >= kButtons[i].y && y < kButtons[i].y + kButtonH)
			return i;
	return -1;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- input
InputEvent SlidingBlocks::next(unsigned ms) {
	InputEvent e;
	if (!_pending.empty()) {
		e = _pending.front();
		_pending.pop_front();
		return e;
	}
	e.type = InputEvent::Quit;
	if (!_d._input)
		return e;
	const unsigned before = _d._now;
	e = _d._input->wait(ms);
	if (e.type == InputEvent::Timeout && _d._now == before)
		_d.passTime(ms);
	return e;
}

void SlidingBlocks::delay(unsigned ms) {
	// msleep: the time passes; what the player does meanwhile is kept for the loop
	const unsigned end = _d._now + ms;
	while (_d._now < end) {
		InputEvent e = next(end - _d._now);
		if (e.type == InputEvent::Timeout)
			continue;
		_pending.push_back(e);
		if (_d._now < end)
			_d.passTime(end - _d._now);
		break;
	}
}

void SlidingBlocks::waitRelease() {
	// sub_28778: until the button is let go (a source that does not say when it is let go: it was a click)
	if (!_release) {
		_buttons = false;
		return;
	}
	for (int n = 0; _buttons && n < 1000; n++) {
		InputEvent e = next(20);
		if (e.type == InputEvent::Release) {
			_buttons = false;
		} else if (e.type == InputEvent::Move) {
			_xPos = e.x;
			_yPos = e.y;
			_d._mouseX = e.x;
			_d._mouseY = e.y;
		} else if (e.type == InputEvent::Key) {
			_pending.push_back(e);
		} else if (e.type == InputEvent::Quit) {
			_pending.push_back(e);
			_buttons = false;
		}
	}
	_buttons = false;
}

void SlidingBlocks::drop() {
	_sceneOn = false;
	commit(_copy, _sel);
	findMovable();
	_drag = false;
	_floating = false;
}

bool SlidingBlocks::checkSolved() {
	const Piece &g = _p[_lv->goalPiece];
	if (g.x != _lv->goalX || g.y != _lv->goalY)
		return false;
	printMessage("Correct.");
	_result = 1;
	solvedFlash();
	background(0, 0, 0x109, 0xC7);
	_done = true;
	return true;
}

void SlidingBlocks::refresh() {
	// the block that was chosen is picked up (its place shows the board), or the one that is held moves to its new place
	if (!_floating) {
		_copy = _p[_sel];
		erasePiece(_copy);
	} else if (_sceneOn) {
		for (int y = 0; y < 2 * kCellH; y++)
			for (int x = 0; x < 2 * kCellW; x++)
				_s.put(_sceneX + x, _sceneY + y, _scene[y * 2 * kCellW + x]);
	}
	_sceneOn = false;
	const int x1 = _copy.x * kCellW + _X0, y1 = _copy.y * kCellH + _Y0;
	if (!_floating) {
		if (_mouseMode) {
			_offX = _xPos - x1;
			_offY = _yPos - y1;
		} else {
			_offX = (shapeW(_copy) * kCellW) >> 1;
			_offY = (shapeH(_copy) * kCellH) >> 1;
		}
	}
	if (!_mouseMode) {
		_xPos = x1 + _offX;                              // (the pointer goes to the block: sub_28663)
		_yPos = y1 + _offY;
		_d._mouseX = std::max(0, std::min(319, _xPos));
		_d._mouseY = std::max(0, std::min(199, _yPos));
	}
	_scene.assign(2 * kCellW * 2 * kCellH, 0);
	for (int y = 0; y < 2 * kCellH; y++)
		for (int x = 0; x < 2 * kCellW; x++)
			_scene[y * 2 * kCellW + x] = _s.get(x1 + x, y1 + y);
	_sceneX = x1;
	_sceneY = y1;
	_sceneOn = true;
	drawPiece(_copy, 0);
	if (!_floating) {
		_deadline = _d._now + 250;
		_floating = true;
		_drag = false;
	}
	_refresh = false;
}

void SlidingBlocks::poll() {
	const bool prev = _seen, cur = _buttons;
	_seen = cur;
	_mouseMode = true;
	if (!_floating) {
		if (!cur)
			return;
		const int b = buttonAt(_xPos, _yPos);
		if (b >= 0) {
			flashButton(b);
			switch (b) {
			case kHelp:
				help();
				break;
			case kNext:
				_level = (_level + 1) % 3;
				background(0, 0, 0x109, 0xC7);
				_refresh = false;
				_sel = -1;                                  // (a new level: see run())
				break;
			case kUndo:
				undoMove();
				break;
			case kReset:
				initLevel();
				_sel = _count;
				_floating = false;
				break;
			default:
				_done = true;                               // Done
				break;
			}
			return;
		}
		const int col = (_xPos - _X0) / kCellW, row = (_yPos - _Y0) / kCellH;
		if (row >= 0 && row < _H && col >= 0 && col < _W && cell(row * kStride + col) != 0) {
			_sel = cell(row * kStride + col) - 1;
			_refresh = true;
		} else {
			waitRelease();
		}
		return;
	}
	if (cur == prev || (cur && prev)) {
		// the block follows the pointer
		_refresh = slide(_copy, (_yPos - _offY - _Y0) / kCellH, (_xPos - _offX - _X0) / kCellW);
		if (!_drag && cur && (_refresh || _d._now >= _deadline))
			_drag = true;
	} else if ((cur && !_drag) || (!cur && _drag)) {
		drop();
		if (cur)
			waitRelease();
		checkSolved();
	}
}

void SlidingBlocks::key(int k) {
	_mouseMode = false;
	if (k >= 'a' && k <= 'z')
		k -= 32;
	switch (k) {
	case 'H':
	case 0x13B:
		flashButton(kHelp);
		help();
		break;
	case 'N':
	case 0x13C:
		flashButton(kNext);
		_level = (_level + 1) % 3;
		background(0, 0, 0x109, 0xC7);
		_sel = -1;
		break;
	case 'U':
	case 0x13D:
		if (_depth != 0)
			flashButton(kUndo);
		if (_floating) {
			_sceneOn = false;
			commit(_copy, _sel);
			_drag = false;
			_floating = false;
		}
		undoMove();
		break;
	case 'R':
	case 0x13E:
		flashButton(kReset);
		initLevel();
		_sel = _count;
		_floating = false;
		break;
	case 27:
	case 'D':
	case 0x13F:
		flashButton(kDone);
		_done = true;
		break;
	case 9:
	case 0x10F:
	case '+':
	case '-':
	case '=': {
		if (_floating) {
			drop();
		}
		if (checkSolved())
			break;
		if (_movN != 0) {
			int i = 0;
			while (i < _movN && _mov[i] != _sel + 1)
				i++;
			if (i < _movN) {
				if (k == 9 || k == '+' || k == '=')
					i++;
				else
					i = i == 0 ? _movN - 1 : i - 1;
			} else {
				i = 0;
			}
			if (i >= _movN)
				i = 0;
			_sel = _mov[i] - 1;
			_refresh = true;
		}
		break;
	}
	case 0x148:
	case 0x14B:
	case 0x14D:
	case 0x150: {
		if (!_floating)
			break;
		int y = _copy.y, x = _copy.x;
		if (k == 0x148)
			y--;
		else if (k == 0x14B)
			x--;
		else if (k == 0x14D)
			x++;
		else
			y++;
		_refresh = slide(_copy, y, x);
		break;
	}
	case 0x0D:
	case 0x20:
		if (_floating) {
			drop();
			checkSolved();
		} else {
			if (_sel >= _count)
				_sel = 0;
			_refresh = true;
		}
		break;
	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the puzzle
int SlidingBlocks::run() {
	Display &d = _d;
	d._game->call_object_handler(d._game->state.v.current_room, 0x18);
	d._anims.clear();
	_release = d._input && d._input->setReleaseEvents(true);
	d.fadeScreenOut();
	d._frameDrawn = false;                                // (the puzzle fills the screen: no name of an object under the pointer, as the main screen is left)
	d._picNum = -1;
	d._hover.clear();
	if (!MainScreen::loadPicture(d._files, 0x20, _woodPic)) {
		const intptr_t redraw[5] = {0x10, 0, 0, 0, 0};
		d.other("RoomItem_Draw", redraw, 5);
		return 0;
	}
	// the wood is the background; its palette gets the grey ramp, the white at the end and the colours of the blocks and the board
	drawPicture(_wood, _woodPic.x, _woodPic.y, &_woodPic.pixels[0], _woodPic.width, _woodPic.height, false);
	memset(_pal, 0, sizeof(_pal));
	if (_woodPic.hasPalette)
		memcpy(_pal, _woodPic.palette, 768);
	for (int i = 0; i < 16; i++)
		_pal[i * 3] = _pal[i * 3 + 1] = _pal[i * 3 + 2] = (byte)(i * 63 / 15);
	_pal[255 * 3] = _pal[255 * 3 + 1] = _pal[255 * 3 + 2] = 63;
	memcpy(_pal + cPurpleLight * 3, kPurple, 9);
	memcpy(_pal + cGrey1 * 3, kGreys, 12);
	memcpy(_pal + cYellowLight * 3, kYellow, 9);
	background(0, 0, 319, 199);
	_s.setPalette(_pal);
	for (int i = 0; i < 5; i++)
		drawButton(i);

	_level = 0;
	_sel = -1;
	while (!_done && !_quit) {
		if (_sel == -1) {
			// a level begins
			_lv = &kLevels[_level];
			_W = _lv->w;
			_H = _lv->h;
			_count = _lv->count;
			_X0 = (320 - _W * kCellW) / 2;
			_Y0 = (200 - _H * kCellH) / 2;
			initLevel();
			showGoal();
			_refresh = _drag = _floating = false;
			_sel = _count;
		}
		InputEvent e = next(20);
		switch (e.type) {
		case InputEvent::Quit:
			_quit = true;
			break;
		case InputEvent::Move:
			_xPos = e.x;
			_yPos = e.y;
			d._mouseX = e.x;
			d._mouseY = e.y;
			poll();
			break;
		case InputEvent::Click:
			_xPos = e.x;
			_yPos = e.y;
			d._mouseX = e.x;
			d._mouseY = e.y;
			_buttons = true;
			poll();
			if (!_release) {
				_buttons = false;                        // (a click without a release: it is let go at once)
				poll();
			}
			break;
		case InputEvent::Release:
			_buttons = false;
			poll();
			break;
		case InputEvent::Key:
			key(e.key);
			break;
		default:
			poll();                                      // (time: the loop looks at the mouse again)
			break;
		}
		if (_refresh && _sel != -1)
			refresh();
		if (_sel == -1 && _done)
			break;
	}
	_sceneOn = false;
	if (_release)
		d._input->setReleaseEvents(false);
	d.fadeScreenOut();
	const intptr_t redraw[5] = {0x10, 0, 0, 0, 0};
	d.other("RoomItem_Draw", redraw, 5);
	return _result;
}

int Display::slidingBlocks() {
	SlidingBlocks p(*this);
	setCursor(Arrow);
	const int result = p.run();
	setCursor(Hourglass);                          // (sub_6C42D ends with the hourglass)
	return result;
}

} // namespace Xanth
