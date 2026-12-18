/* The pentominoes puzzle (sub_67E2A of the original, reached through Game::sub_312F7): twelve pieces of five squares each are to be fitted into a tray that is chosen
 * first (four trays of 60 squares and a square one of 64, or none to experiment). The pieces lie on a wooden table (picture 0x20); each is moved, turned and flipped with
 * the mouse or the keyboard, and the puzzle is solved when all twelve lie on squares of the tray.
 *
 * The board is the original's byte map of 22 x 16 cells of 14 x 12 pixels (stride 23): the low nibble of a cell is the number (1..12) of the piece that covers it, 0x10 marks a
 * square of the tray, 0x20 its border and 0x40 the cells under the Help and Done buttons. A piece is five rows of five bits (bit 0x10 is the left column), its number, whether it
 * lies on squares of the tray, and the cell of its top left corner (which may be outside the board: the pieces start there).
 *
 * The original draws with two routines of an overlay segment that the disassembly does not show as code (called as sub_421E0 and loc_4226A+1): `shade` (a rectangle in
 * the shadow colour on the tray, the wood darkened elsewhere) and `erase` (the colour of the tray, or the wood picture again). The routines here are written from the code
 * of the original as it draws and lifts a piece (sub_670A4, sub_676B6), so that the bevels and the shadows are the same.
 *
 * The original polls the mouse and the keyboard in one loop; here an event decides what happens. The buttons of the mouse are the ones of the event (key field of a Click:
 * 0 or 1 left, 2 right, 3 both); a frontend that only has the left one still has the keys (R/Z turn, L turns back, F/X flip left to right, V/Y flip top to bottom).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "legend/draw.h"
#include "xanth/display.h"

namespace Xanth {

using namespace Legend;

namespace {

const int kCols = 22, kRows = 16;               // the cells of the board (word_881D0, word_881D2)
const int kCellW = 14, kCellH = 12;             // and their size in pixels (word_881CC, word_881CE)
const int kStride = 23;                          // bytes per row of the board
const int kBoardSize = 17 * kStride;

// the colours of the puzzle (word_881BC ...: palette entries that the puzzle sets up)
enum {
	kPanel = 0x52,                               // the tray and the panels of the boxes
	kShadow = 0x53,                              // the shadow on the panel
	kBevelLight = 0x54,
	kBevelDark = 0x55,
	kPieceFill = 0x56,
	kPieceLight = 0x57,
	kPieceDark = 0x58,
	kFrameColor = 0xFE,                          // the frame of the selected tray
	kWoodDark = 0x11                             // the darkest wood
};

struct PieceInit {
	byte rows[5];
	byte id, placed;
	int8 x, y;
};

// the twelve pieces and where they lie at the start (seg145:0x20 of the original)
const PieceInit kInitial[12] = {
	{{0x04, 0x04, 0x04, 0x04, 0x04}, 1, 0, -1, 0},   // I
	{{0x00, 0x06, 0x04, 0x04, 0x04}, 2, 0, 1, 0},    // L
	{{0x00, 0x04, 0x06, 0x04, 0x04}, 3, 0, 4, -1},   // Y
	{{0x04, 0x04, 0x06, 0x02, 0x00}, 4, 0, 7, 0},    // N
	{{0x00, 0x00, 0x07, 0x04, 0x04}, 5, 0, 10, -2},  // T
	{{0x00, 0x06, 0x04, 0x0C, 0x00}, 6, 0, 15, -1},  // S
	{{0x00, 0x0E, 0x04, 0x04, 0x00}, 7, 0, 0, 12},   // T
	{{0x00, 0x06, 0x06, 0x04, 0x00}, 8, 0, 3, 12},   // P
	{{0x00, 0x06, 0x04, 0x06, 0x00}, 9, 0, 6, 12},   // C
	{{0x00, 0x08, 0x0C, 0x06, 0x00}, 10, 0, 10, 12}, // W
	{{0x00, 0x08, 0x0E, 0x04, 0x00}, 11, 0, 14, 12}, // F
	{{0x00, 0x04, 0x0E, 0x04, 0x00}, 12, 0, 18, 9}   // X
};

// the eight neighbours of a cell (seg145:0): the bit it has in the neighbour mask, and the step
const struct {
	int mask, dx, dy;
} kNeighbours[8] = {{0x01, 1, 0}, {0x02, 1, -1}, {0x04, 0, -1}, {0x08, -1, -1}, {0x10, -1, 0}, {0x20, -1, 1}, {0x40, 0, 1}, {0x80, 1, 1}};

// the trays: the size in squares (DS:0x3248, DS:0x3254); the last one (none) has no tray at all
const int kTrayW[6] = {10, 12, 15, 20, 8, 0};
const int kTrayH[6] = {6, 5, 4, 3, 8, 0};
// where the boxes of the trays are on the screen (the table that follows the code of sub_68F6D), for the mouse
const int kTrayBox[6][4] = {{3, 37, 86, 86}, {3, 85, 100, 128}, {3, 127, 121, 164}, {3, 163, 156, 194}, {161, 37, 230, 98}, {181, 134, 212, 149}};

struct Button {
	int x, y, w;
	const char *label;
};
const Button kHelpButton = {0x112, 0xA8, 0x28, "Help"};
const Button kDoneButton = {0x112, 0xB8, 0x28, "Done"};
const Button kOkButton = {0x6C, 0xB0, 0x30, "Ok"};
const int kButtonHeight = 11;

// the colours of the pieces' fill while the puzzle is solved (DS:0x3230) and normally (DS:0x3222)
const byte kPieceColors[9] = {0, 0, 0x2A, 0, 0, 0x3F, 0, 0, 0x1C};
const byte kSolvedColors[9] = {0x3B, 0x3B, 0, 0x3F, 0x3F, 0, 0x35, 0x35, 0};

/** The keys as the original's keyboard routine returns them: letters in capitals, the function and cursor keys as 0x100 plus their scan code. A frontend that gives the keys of
 *  the system's own numbering (virtual keys) has the ones the puzzle uses mapped. */
int normalizeKey(int k) {
	if (k >= 'a' && k <= 'z' && k != 0x70 && k != 0x71)
		k -= 32;
	switch (k) {
	case 0x70: return 0x13B;                     // F1
	case 0x71: return 0x13C;                     // F2
	case 0x25: return 0x14B;                     // left
	case 0x27: return 0x14D;                     // right
	case 0xBB: return '=';
	case 0xBD: return '-';
	case 0x6B: return '+';
	case 0x6D: return '-';
	default: return k;
	}
}

} // namespace

class PentominoPuzzle {
public:
	explicit PentominoPuzzle(Display &d) : _d(d), _scr(d._screen), _ms(d._ms), _bg(320 * 200, 0), _hasBackground(false), _trayW(0), _trayH(0), _held(-1), _last(-1), _dragging(false) {
		memset(_board, 0, sizeof(_board));
		memset(_bgPalette, 0, sizeof(_bgPalette));
		memset(_pieces, 0, sizeof(_pieces));
		_sceneX = _sceneY = 0;
		_sceneW = _sceneH = 0;
		_prevRow = _prevCol = 0;
	}

	/** Returns 1 if the puzzle was solved. */
	int run();

private:
	struct Piece {
		byte rows[5];
		byte id, placed;
		int8 x, y;
	};

	// ---- the picture and the primitives of the original's graphics routines
	bool loadBackground();
	void showBackground(int x1, int y1, int x2, int y2);
	void fill(int x1, int y1, int x2, int y2, int color) { fillArea(_scr, x1, y1, x2, y2, (byte)color); }
	void outline(int x1, int y1, int x2, int y2, int color);
	void line(int x1, int y1, int x2, int y2, int color);
	void shade(int x1, int y1, int x2, int y2, int onTray);
	void erase(int x1, int y1, int x2, int y2, int onTray);
	void setupPalette();
	void drawButton(const Button &b, bool pressed);
	void pressButton(const Button &b);
	bool inButton(const Button &b, int x, int y) const { return x >= b.x && x < b.x + b.w && y >= b.y && y <= b.y + kButtonHeight; }
	InputEvent nextEvent();
	void helpWindow(const std::string &text);

	// ---- the board and the pieces
	byte &cell(int i) {
		static byte none;
		if (i < 0 || i >= kBoardSize) {
			none = 0;
			return none;
		}
		return _board[i];
	}
	bool collides(const Piece &p);
	int outOfBounds(const Piece &p);
	void pushIn(Piece &p);
	void rotateRight(Piece &p);
	void rotateLeft(Piece &p);
	void flipHorizontal(Piece &p);
	void flipVertical(Piece &p);
	void drawPiece(Piece &p, bool place);
	void drawCell(Piece &p, int i, int col, int row, int left, int top, int right, int bottom, int mask, bool place);
	void liftPiece(Piece &p);
	void drawTray();
	void markButtons();
	void drawPieces();
	bool allPlaced() const;
	void flashSolved();

	// ---- the piece in hand: what is under it on the screen
	void saveScene();
	void restoreScene();
	void showHeld();

	// ---- the tray selection and the play
	void drawTrayBoxes();
	bool selectTray();
	void selectionHelp();
	void playHelp();
	/** 0: back to the selection of the tray; 1: solved; -1: the game is ending. */
	int play();
	void pickUp(int index, bool dragging);
	bool dropHeld();
	bool step(int key);
	void warpToHeld();

	Display &_d;
	Surface &_scr;
	MainScreen &_ms;
	std::vector<byte> _bg;                       // the wooden table, 320 x 200
	bool _hasBackground;
	byte _bgPalette[768];
	byte _board[kBoardSize];
	Piece _pieces[12];
	int _trayW, _trayH;                          // unk_8BD9C, unk_8BD9E: the size of the tray in squares (0: none)
	int _held;                                   // the piece in hand, -1 if none (the original's pointer)
	int _last;                                   // the piece that was in hand last (var_A)
	bool _dragging;                              // it follows the mouse (var_20)
	int _prevRow, _prevCol;                      // the cell the mouse was in when the piece was shown last (var_E, var_10)
	int _sceneX, _sceneY, _sceneW, _sceneH;      // the screen under the piece in hand (the original's `scene` image)
	std::vector<byte> _scene;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------- graphics

bool PentominoPuzzle::loadBackground() {
	PicImage img;
	if (!MainScreen::loadPicture(_d._files, 0x20, img))
		return false;
	for (int y = 0; y < img.height; y++)
		for (int x = 0; x < img.width; x++) {
			int px = img.x + x, py = img.y + y;
			if (px >= 0 && py >= 0 && px < 320 && py < 200)
				_bg[(size_t)py * 320 + px] = img.pixels[(size_t)y * img.width + x];
		}
	if (img.hasPalette)
		memcpy(_bgPalette, img.palette, sizeof(_bgPalette));
	else
		memcpy(_bgPalette, _scr.palette, sizeof(_bgPalette));
	_hasBackground = true;
	return true;
}

void PentominoPuzzle::showBackground(int x1, int y1, int x2, int y2) {
	if (x1 < 0)
		x1 = 0;
	if (y1 < 0)
		y1 = 0;
	if (x2 > 319)
		x2 = 319;
	if (y2 > 199)
		y2 = 199;
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			_scr.put(x, y, _bg[(size_t)y * 320 + x]);
}

void PentominoPuzzle::outline(int x1, int y1, int x2, int y2, int color) {
	line(x1, y1, x2, y1, color);
	line(x1, y2, x2, y2, color);
	line(x1, y1, x1, y2, color);
	line(x2, y1, x2, y2, color);
}

void PentominoPuzzle::line(int x1, int y1, int x2, int y2, int color) {
	// (Bresenham's line, both ends drawn; the puzzle only draws horizontal and vertical ones)
	int dx = abs(x2 - x1), dy = -abs(y2 - y1), sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, err = dx + dy;
	for (;;) {
		_scr.put(x1, y1, (byte)color);
		if (x1 == x2 && y1 == y2)
			break;
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x1 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y1 += sy;
		}
	}
}

void PentominoPuzzle::shade(int x1, int y1, int x2, int y2, int onTray) {
	if (onTray) {
		fill(x1, y1, x2, y2, kShadow);
		return;
	}
	for (int y = y1; y <= y2; y++)                     // (the wood gets darker by 4 steps of the ramp, not below its darkest)
		for (int x = x1; x <= x2; x++) {
			int p = _scr.get(x, y) - 4;
			_scr.put(x, y, (byte)(p < kWoodDark ? kWoodDark : p));
		}
}

void PentominoPuzzle::erase(int x1, int y1, int x2, int y2, int onTray) {
	if (onTray)
		fill(x1, y1, x2, y2, kPanel);
	else
		showBackground(x1, y1, x2, y2);
}

void PentominoPuzzle::setupPalette() {
	byte pal[768];
	memcpy(pal, _scr.palette, sizeof(pal));
	if (_hasBackground)
		memcpy(pal + 16 * 3, _bgPalette + 16 * 3, 16 * 3);       // the yellow and the wood
	static const byte kPanels[12] = {0x23, 0x23, 0x23, 0x1D, 0x1D, 0x1D, 0x34, 0x34, 0x34, 0x13, 0x13, 0x13};
	memcpy(pal + kPanel * 3, kPanels, sizeof(kPanels));
	memcpy(pal + kPieceFill * 3, kPieceColors, sizeof(kPieceColors));
	pal[kFrameColor * 3] = pal[kFrameColor * 3 + 1] = 0x3F;
	pal[kFrameColor * 3 + 2] = 0;
	for (int i = 0; i < 48; i++)                                   // LaterScreen__setDefaultPalette: a ramp of greys, and white at the end
		pal[i] = (byte)(((i / 3) * 63) / 15);
	pal[255 * 3] = pal[255 * 3 + 1] = pal[255 * 3 + 2] = 0x3F;
	_scr.setPalette(pal);
}

void PentominoPuzzle::drawButton(const Button &b, bool pressed) {
	const Font &font = _ms.font1();
	buttonFrame(_scr, b.x, b.y, b.x + b.w - 1, b.y + kButtonHeight, !pressed);
	font.drawText(_scr, b.x + (b.w - font.textWidth(b.label)) / 2 + (pressed ? 1 : 0), b.y + 2 + (pressed ? 1 : 0), b.label, 0);
}

void PentominoPuzzle::pressButton(const Button &b) {
	drawButton(b, true);
	_d.sleepMs(150);
	drawButton(b, false);
}

InputEvent PentominoPuzzle::nextEvent() {
	for (;;) {
		InputEvent e = _d._input->wait();
		if (e.type == InputEvent::Timeout)
			continue;
		if (e.type == InputEvent::Move || e.type == InputEvent::Click)
			_d.setMouse(e.x, e.y);
		if (e.type == InputEvent::Key)
			e.key = normalizeKey(e.key);
		return e;
	}
}

void PentominoPuzzle::helpWindow(const std::string &text) {
	// the same box for both helps (sub_67C1C, sub_68DA6): the table cleared, a framed text window and an Ok button
	const Font &font = _ms.font10();
	showBackground(0, 0, 319, 0xA3);
	showBackground(0, 0xA4, 0x109, 0xC7);
	outline(8, 0x1A, 0x100, 0xC1, 0);
	raisedBevel(_scr, 9, 0x1B, 0xFF, 0xC0);
	bevelFrame(_scr, 0x10, 0x22, 0xF8, 0xAB);
	TextWindow w;
	w.setup(0x11, 0x23, 0xF7, 0xAA, &font, 15, 0x17);
	fillArea(_scr, 0x11, 0x23, 0xF7, 0xAA, 0x17);        // (the window is cleared first: the page is one square, not the text's own lines)
	w.print(_scr, text);
	drawButton(kOkButton, false);
	for (;;) {
		InputEvent e = nextEvent();
		if (e.type == InputEvent::Quit || e.type == InputEvent::Key)
			break;
		if (e.type == InputEvent::Click && inButton(kOkButton, e.x, e.y))
			break;
	}
	pressButton(kOkButton);
	showBackground(0, 0x1A, 0x109, 0xC1);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the pieces

bool PentominoPuzzle::collides(const Piece &p) {
	int row = p.y;
	for (int i = 0; i < 5; i++, row++) {
		if (row < 0 || row >= kRows)
			continue;
		int col = p.x;
		for (int j = 0, mask = 0x10; j < 5; j++, col++, mask >>= 1)
			if (col >= 0 && col < kCols && (p.rows[i] & mask) && (cell(row * kStride + col) & 0x6F))
				return true;
	}
	return false;
}

int PentominoPuzzle::outOfBounds(const Piece &p) {
	// sub_66FB9: 4 above the board, 0x40 below, 0x10 left of it and 1 right of it (for any square of the piece)
	int flags = 0, row = p.y;
	for (int i = 0; i < 5; i++, row++) {
		int col = p.x;
		for (int j = 0, mask = 0x10; j < 5; j++, col++, mask >>= 1) {
			if (!(p.rows[i] & mask))
				continue;
			if (row < 0)
				flags |= 4;
			if (row >= kRows)
				flags |= 0x40;
			if (col < 0)
				flags |= 0x10;
			if (col >= kCols)
				flags |= 1;
		}
	}
	return flags;
}

void PentominoPuzzle::pushIn(Piece &p) {
	for (int flags = outOfBounds(p); flags; flags = outOfBounds(p)) {
		if (flags & 4)
			p.y++;
		else if (flags & 0x40)
			p.y--;
		else if (flags & 0x10)
			p.x++;
		else if (flags & 1)
			p.x--;
	}
}

void PentominoPuzzle::rotateRight(Piece &p) {
	byte out[5] = {0, 0, 0, 0, 0};
	for (int r = 0; r < 5; r++)
		for (int c = 0; c < 5; c++)
			if (p.rows[c] & (0x10 >> r))
				out[r] |= (byte)(1 << c);
	memcpy(p.rows, out, 5);
}

void PentominoPuzzle::rotateLeft(Piece &p) {
	byte out[5] = {0, 0, 0, 0, 0};
	for (int r = 0; r < 5; r++)
		for (int c = 0; c < 5; c++)
			if (p.rows[c] & (1 << r))
				out[r] |= (byte)(0x10 >> c);
	memcpy(p.rows, out, 5);
}

void PentominoPuzzle::flipHorizontal(Piece &p) {
	for (int r = 0; r < 5; r++) {
		byte out = 0;
		for (int c = 0; c < 5; c++)
			if (p.rows[r] & (1 << c))
				out |= (byte)(0x10 >> c);
		p.rows[r] = out;
	}
}

void PentominoPuzzle::flipVertical(Piece &p) {
	for (int r = 0; r < 2; r++) {
		byte t = p.rows[r];
		p.rows[r] = p.rows[4 - r];
		p.rows[4 - r] = t;
	}
}

void PentominoPuzzle::drawCell(Piece &p, int i, int col, int row, int left, int top, int right, int bottom, int mask, bool place) {
	// one square of a piece (the body of sub_670A4)
	const int idx = row * kStride + col;
	const byte here = cell(idx);
	const int onTray = here & 0x10;
	int nb = 0;                                       // var_18: which of the eight neighbours are squares of this piece
	const byte *r = p.rows;
	if (r[i] & (mask >> 1))
		nb |= 1;
	if (r[i] & (mask << 1))
		nb |= 0x10;
	if (i > 0) {
		if (r[i - 1] & mask)
			nb |= 4;
		if (r[i - 1] & (mask >> 1))
			nb |= 2;
		if (r[i - 1] & (mask << 1))
			nb |= 8;
	}
	if (i < 4) {
		if (r[i + 1] & mask)
			nb |= 0x40;
		if (r[i + 1] & (mask >> 1))
			nb |= 0x80;
		if (r[i + 1] & (mask << 1))
			nb |= 0x20;
	}

	if (place) {
		fill(left, top, right, bottom, kPieceFill);
	} else if (here & 0x0F) {
		// a piece in hand over another piece: a dotted pattern shows what is below
		const int color = onTray ? kPanel : kWoodDark;
		for (int y = 0; y < kCellH; y += 3)
			for (int x = 0; x < kCellW; x += 2)
				_scr.put(left + x, top + y, (byte)color);
	}

	// the lit edges at the left and the top, the dark ones at the bottom and the right, and the corners where a neighbour is missing diagonally
	if (!(nb & 0x10))
		line(left, bottom, left, top, kPieceLight);
	if (!(nb & 4))
		line(left, top, right, top, kPieceLight);
	if ((nb & 0x1C) == 0x14)
		_scr.put(left, top, kPieceLight);
	if (!(nb & 0x40))
		line(left, bottom, right, bottom, kPieceDark);
	if (!(nb & 1))
		line(right, bottom, right, top, kPieceDark);
	if ((nb & 0x70) == 0x50)
		_scr.put(left, bottom, kPieceDark);
	if ((nb & 0xC1) == 0x41)
		_scr.put(right, bottom, kPieceDark);
	if ((nb & 7) == 5)
		_scr.put(right, top, kPieceDark);
	if (!place)
		return;

	// the shadow the piece throws to the right and below it: which neighbouring squares of the board are occupied (the pieces already there, and on the tray its border)
	const int test = onTray ? 0x2F : 0x0F;
	int occupied = 0;                                   // var_16
	for (int k = 0; k < 8; k++) {
		const int cx = col + kNeighbours[k].dx, cy = row + kNeighbours[k].dy;
		if (cx < 0 || cx > kCols || cy < 0 || cy > kRows)
			continue;
		if (cell(cy * kStride + cx) & test)
			occupied |= kNeighbours[k].mask;
	}
	if ((occupied & 0x40) && (occupied & 1) && !((nb | occupied) & 0x80))
		shade(right + 1, bottom + 1, right + 3, bottom + 3, onTray);
	const int any = nb | occupied;                    // var_48
	if (!(any & 0x40)) {
		for (int k = 1; k < 4; k++) {
			if (onTray) {
				const int xs = (any & 0x30) ? left : left + k;
				const int xe = (any & 0x80) ? right : right + k;
				line(xs, bottom + k, xe, bottom + k, kShadow);
			} else {
				int xs;
				if (occupied & 0x10)
					xs = left + 3;
				else if (occupied & 0x20)
					xs = left + k - 1;
				else if (nb & 0x10)
					xs = left;
				else
					xs = left + k;
				const int xe = ((any & 0x80) || (nb & 1)) ? right : right + k;
				shade(xs, bottom + k, xe, bottom + k, 0);
			}
		}
	}
	if (!(any & 1)) {
		for (int k = 1; k < 4; k++) {
			if (onTray) {
				const int ys = (any & 6) ? top : top + k;
				const int ye = (any & 0x80) ? bottom : bottom + k;
				line(right + k, ys, right + k, ye, kShadow);
			} else {
				int ys;
				if ((occupied & 4) || (nb & 2))
					ys = top + 3;
				else if (occupied & 2)
					ys = top + k - 1;
				else if (nb & 4)
					ys = top;
				else
					ys = top + k;
				int ye;
				if ((nb & 0xC0) || (occupied & 0x80))
					ye = bottom;
				else if (occupied & 0x40)
					ye = bottom + k;
				else
					ye = bottom + k - 1;
				shade(right + k, ys, right + k, ye, 0);
			}
		}
	}
}

void PentominoPuzzle::drawPiece(Piece &p, bool place) {
	int row = p.y, top = row * kCellH, bottom = top + kCellH - 1;
	for (int i = 0; i < 5; i++, row++, top += kCellH, bottom += kCellH) {
		if (row < 0 || row >= kRows)
			continue;
		int col = p.x, left = col * kCellW, right = left + kCellW - 1, mask = 0x10;
		for (int j = 0; j < 5; j++, col++, left += kCellW, right += kCellW, mask >>= 1)
			if (col >= 0 && col < kCols && (p.rows[i] & mask))
				drawCell(p, i, col, row, left, top, right, bottom, mask, place);
	}
	if (!place)
		return;
	// the piece lies on the board now; it is in its place if every square of it is on the tray
	p.placed = 1;
	row = p.y;
	for (int i = 0; i < 5; i++, row++) {
		if (row < 0 || row >= kRows)
			continue;
		int col = p.x;
		for (int j = 0, mask = 0x10; j < 5; j++, col++, mask >>= 1) {
			if (col < 0 || col >= kCols || !(p.rows[i] & mask))
				continue;
			byte &c = cell(row * kStride + col);
			c |= (byte)(p.id & 0x0F);
			if (!(c & 0x10))
				p.placed = 0;
		}
	}
}

void PentominoPuzzle::liftPiece(Piece &p) {
	// sub_676B6: the piece leaves the board; what its squares covered is drawn again (the wood, or the tray), and so are the shadows of the pieces next to them
	int row = p.y;
	for (int i = 0; i < 5; i++, row++) {
		if (row < 0 || row >= kRows)
			continue;
		int col = p.x;
		for (int j = 0, mask = 0x10; j < 5; j++, col++, mask >>= 1)
			if (col >= 0 && col < kCols && (p.rows[i] & mask))
				cell(row * kStride + col) &= 0xF0;
	}
	row = p.y;
	int top = row * kCellH, bottom = top + kCellH - 1;
	for (int i = 0; i < 5; i++, row++, top += kCellH, bottom += kCellH) {
		if (row < 0 || row >= kRows)
			continue;
		const int rowOff = row * kStride;
		int col = p.x, left = col * kCellW, right = left + kCellW - 1;
		int mask = 0x10;
		for (int j = 0; j < 5; j++, col++, left += kCellW, right += kCellW, mask >>= 1) {
			if (col < 0 || col >= kCols || !(p.rows[i] & mask))
				continue;
			const int idx = rowOff + col;
			const int onTray = cell(idx) & 0x10;
			const int m = onTray ? 0x2F : 0x0F;
			erase(left, top, right, bottom, onTray);
			// the strip at the right of the square
			if (!(cell(idx + 1) & m)) {
				if (rowOff != 0 && (cell(idx - kStride) & m)) {
					erase(right + 1, top + 3, right + 3, bottom, onTray);
				} else if (rowOff != 0 && (cell(idx - kStride + 1) & 0x0F)) {
					erase(right + 1, top + 3, right + 3, bottom, onTray);
					for (int k = 0; k < 3; k++)
						erase(right + 1, top + k, right + k + 1, top + k, onTray);
				} else {
					erase(right + 1, top, right + 3, bottom, onTray);
				}
			}
			// the strip below it
			if (!(cell(idx + kStride) & m)) {
				if (col != 0 && (cell(idx - 1) & m)) {
					erase(left + 3, bottom + 1, right, bottom + 3, onTray);
				} else if (col != 0 && (cell(idx + kStride - 1) & 0x0F)) {
					erase(left + 3, bottom + 1, right, bottom + 3, onTray);
					for (int k = 0; k < 3; k++)
						erase(left + k, bottom + k + 1, left + 2, bottom + k + 1, onTray);
				} else {
					erase(left, bottom + 1, right, bottom + 3, onTray);
				}
			}
			// the corner
			if (!(cell(idx + kStride + 1) & m)) {
				const bool right1 = (cell(idx + 1) & 0x0F) != 0, below = (cell(idx + kStride) & 0x0F) != 0;
				if (!right1 && !below) {
					erase(right + 1, bottom + 1, right + 3, bottom + 3, onTray);
				} else if (!right1) {
					for (int k = 1; k < 4; k++)
						erase(right + k, bottom + k, right + 3, bottom + k, onTray);
				} else if (!below) {
					for (int k = 1; k < 4; k++)
						erase(right, bottom + k, right + k, bottom + k, onTray);
				}
			}
			// the shadows that fall on the square from the pieces above and at its left
			if (rowOff != 0 && col != 0 && (cell(idx - kStride - 1) & m) && !(cell(idx - kStride) & m) && !(cell(idx - 1) & m))
				shade(left, top, left + 2, top + 2, onTray);
			if (rowOff != 0 && (cell(idx - kStride) & m)) {
				if ((col != 0 && (cell(idx - kStride - 1) & m)) || (cell(idx - 1) & m)) {
					shade(left, top, right, top + 2, onTray);
				} else {
					for (int k = 0; k < 3; k++)
						shade(left + k, top + k, right, top + k, onTray);
				}
			}
			if (col != 0 && (cell(idx - 1) & m)) {
				if (rowOff != 0 && (cell(idx - kStride) & m))
					shade(left, top + 3, left + 2, bottom, onTray);
				else if (rowOff != 0 && (cell(idx - kStride - 1) & m))
					shade(left, top, left + 2, bottom, onTray);
				else
					for (int k = 0; k < 3; k++)
						shade(left + k, top + k, left + k, bottom, onTray);
			}
		}
	}
}

bool PentominoPuzzle::allPlaced() const {
	for (int i = 0; i < 12; i++)
		if (!_pieces[i].placed)
			return false;
	return true;
}

void PentominoPuzzle::drawPieces() {
	for (int i = 0; i < 12; i++)
		drawPiece(_pieces[i], true);
}

void PentominoPuzzle::drawTray() {
	// sub_68860: the board is emptied; a tray gets its border and squares, and is drawn as a panel with a bevel and a shadow
	memset(_board, 0, sizeof(_board));
	if (_trayW == 0 || _trayH == 0)
		return;
	if (_trayW >= kCols)
		_trayW = kCols - 1;
	if (_trayH >= kRows)
		_trayH = kRows - 1;
	const int top = (kRows - _trayH) / 2, leftCell = (kCols - _trayW) / 2;
	for (int c = -1; c <= _trayW; c++) {
		cell((top - 1) * kStride + leftCell + c) = 0x20;
		cell((top + _trayH) * kStride + leftCell + c) = 0x20;
	}
	for (int r = 0; r < _trayH; r++) {
		cell((top + r) * kStride + leftCell - 1) = 0x20;
		cell((top + r) * kStride + leftCell + _trayW) = 0x20;
		for (int c = 0; c < _trayW; c++)
			cell((top + r) * kStride + leftCell + c) = 0x10;
	}
	const int x1 = leftCell * kCellW, y1 = top * kCellH;
	const int x2 = x1 + _trayW * kCellW - 1, y2 = y1 + _trayH * kCellH - 1;
	fill(x1 - 4, y1 - 4, x2 + 4, y2 + 4, kPanel);
	line(x1 - 5, y2 + 5, x1 - 5, y1 - 5, kBevelLight);
	line(x1 - 5, y1 - 5, x2 + 5, y1 - 5, kBevelLight);
	line(x1, y2 + 1, x2 + 1, y2 + 1, kBevelLight);
	line(x2 + 1, y2 + 1, x2 + 1, y1, kBevelLight);
	line(x1 - 4, y2 + 5, x2 + 5, y2 + 5, kBevelDark);
	line(x2 + 5, y2 + 5, x2 + 5, y1 - 4, kBevelDark);
	line(x1 - 1, y2 + 1, x1 - 1, y1 - 1, kBevelDark);
	line(x1 - 1, y1 - 1, x2 + 1, y1 - 1, kBevelDark);
	fill(x1, y1, x2, y1 + 2, kShadow);
	fill(x1, y1 + 3, x1 + 2, y2, kShadow);
	for (int k = 0; k < 3; k++) {
		shade(x1 + k - 4, y2 + k + 6, x2 + 8, y2 + k + 6, 0);
		shade(x2 + k + 6, y1 + k - 4, x2 + k + 6, y2 + 5, 0);
	}
}

void PentominoPuzzle::markButtons() {
	// the cells under the buttons belong to no tray and no piece may lie on them
	for (int row = 0xA7 / kCellH; row < kRows; row++)
		for (int col = 0x111 / kCellW; col < kCols; col++)
			cell(row * kStride + col) |= 0x40;
}

void PentominoPuzzle::flashSolved() {
	// sub_66CC1: the blue of the pieces turns yellow and back eight times, then a second of rest
	for (int i = 0; i < 8; i++) {
		byte pal[768];
		memcpy(pal, _scr.palette, sizeof(pal));
		memcpy(pal + kPieceFill * 3, kSolvedColors, sizeof(kSolvedColors));
		_scr.setPalette(pal);
		_d.sleepMs(43);
		memcpy(pal + kPieceFill * 3, kPieceColors, sizeof(kPieceColors));
		_scr.setPalette(pal);
		_d.sleepMs(43);
	}
	_d.sleepMs(1000);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the piece in hand

void PentominoPuzzle::saveScene() {
	// Image_Create over the 5 x 5 squares around the piece, clipped to the screen
	const Piece &p = _pieces[_held];
	int x1 = p.x * kCellW, y1 = p.y * kCellH;
	x1 = x1 < 0 ? 0 : x1 > 319 ? 319 : x1;
	y1 = y1 < 0 ? 0 : y1 > 199 ? 199 : y1;
	int x2 = x1 + 5 * kCellW - 1, y2 = y1 + 5 * kCellH - 1;
	x2 = x2 > 319 ? 319 : x2;
	y2 = y2 > 199 ? 199 : y2;
	_sceneX = x1;
	_sceneY = y1;
	_sceneW = x2 - x1 + 1;
	_sceneH = y2 - y1 + 1;
	_scene.resize((size_t)_sceneW * _sceneH);
	for (int y = 0; y < _sceneH; y++)
		for (int x = 0; x < _sceneW; x++)
			_scene[(size_t)y * _sceneW + x] = _scr.get(_sceneX + x, _sceneY + y);
}

void PentominoPuzzle::restoreScene() {
	for (int y = 0; y < _sceneH; y++)
		for (int x = 0; x < _sceneW; x++)
			_scr.put(_sceneX + x, _sceneY + y, _scene[(size_t)y * _sceneW + x]);
}

void PentominoPuzzle::showHeld() {
	// the piece in hand is drawn where it is; what lies under it was saved first
	saveScene();
	drawPiece(_pieces[_held], false);
	_prevRow = _pieces[_held].y + 2;
	_prevCol = _pieces[_held].x + 2;
}

void PentominoPuzzle::warpToHeld() {
	const Piece &p = _pieces[_held];
	_d.setMouse((p.x + 2) * kCellW + kCellW / 2, (p.y + 2) * kCellH + kCellH / 2);
}

void PentominoPuzzle::pickUp(int index, bool dragging) {
	_last = index;
	_held = index;
	liftPiece(_pieces[_held]);
	_dragging = dragging;
	showHeld();
}

bool PentominoPuzzle::dropHeld() {
	// false (a beep in the original) if the piece would lie on another or on the border
	if (collides(_pieces[_held]))
		return false;
	drawPiece(_pieces[_held], true);
	_scene.clear();
	_held = -1;
	_dragging = false;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the tray selection

void PentominoPuzzle::drawTrayBoxes() {
	// sub_68B32: a panel with a bevel and a shadow for each tray, drawn as big as the tray is (7 x 6 pixels a square), and the word that stands for no tray
	int x = 10, y = 44;
	for (int n = 0; n < 5; n++) {
		if (n == 4) {
			x = 168;
			y = 44;
		}
		const int w = kTrayW[n] * 7, h = kTrayH[n] * 6;
		const int bottom = y + h, right = x + w;
		fill(x - 2, y - 2, right + 1, bottom + 1, kPanel);
		fill(x, y, right - 1, y + 1, kShadow);
		fill(x, y + 2, x + 1, bottom - 1, kShadow);
		line(x - 3, bottom + 2, x - 3, y - 3, kBevelLight);
		line(x - 3, y - 3, right + 2, y - 3, kBevelLight);
		line(x, bottom, right, bottom, kBevelLight);
		line(right, bottom, right, y, kBevelLight);
		line(x - 1, bottom, x - 1, y - 1, kBevelDark);
		line(x - 1, y - 1, right, y - 1, kBevelDark);
		line(x - 2, bottom + 2, right + 2, bottom + 2, kBevelDark);
		line(right + 2, bottom + 2, right + 2, y - 2, kBevelDark);
		shade(x - 2, bottom + 3, right + 3, bottom + 3, 0);
		shade(right + 3, y - 2, right + 3, bottom + 2, 0);
		shade(x - 1, bottom + 4, right + 4, bottom + 4, 0);
		shade(right + 4, y - 1, right + 4, bottom + 3, 0);
		y = bottom + 12;
	}
	const Font &font = _ms.font13();
	font.drawTextOutlined(_scr, font.xCenter() + 0xB6, font.yCenter() + 0x86, "NONE", kBevelLight, kBevelDark);
}

void PentominoPuzzle::selectionHelp() {
	helpWindow(_d._game->messages.string(0xF0430000));
	drawTrayBoxes();
}

bool PentominoPuzzle::selectTray() {
	// sub_68F6D: returns false if the puzzle is given up; otherwise the tray is drawn and the pieces are to be put on the table
	const Font &font = _ms.font13();
	drawButton(kHelpButton, false);
	drawButton(kDoneButton, false);
	{
		TextWindow w;
		w.setup(0, 0, 319, 199, &font, 15, -1);
		w.setOutline(0);
		w.print(_scr, _d._game->messages.string(0xF0430001));
	}
	drawTrayBoxes();
	int sel = 0, shown = -1;
	for (;;) {
		if (sel != shown) {
			if (shown >= 0) {
				const int *b = kTrayBox[shown];                 // the old frame is wiped from the table
				showBackground(b[0], b[1], b[2], b[1]);
				showBackground(b[0], b[1] + 1, b[0], b[3] - 1);
				showBackground(b[2], b[1] + 1, b[2], b[3] - 1);
				showBackground(b[0], b[3], b[2], b[3]);
			}
			const int *b = kTrayBox[sel];
			outline(b[0], b[1], b[2], b[3], kFrameColor);
			shown = sel;
			const int msg = sel <= 3 ? 2 : sel == 4 ? 3 : 4;
			showBackground(0, font.yCenter() + font.lineHeight(), 319, font.yCenter() + 2 * font.lineHeight());
			TextWindow w;
			w.setup(0, 0, 319, 199, &font, 15, -1);
			w.setOutline(0);
			w.newLine(_scr);
			w.print(_scr, _d._game->messages.string(0xF0430000 + msg));
			_d.setMouse((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		}
		InputEvent e = nextEvent();
		bool choose = false;
		if (e.type == InputEvent::Quit)
			return false;
		if (e.type == InputEvent::Key) {
			switch (e.key) {
			case 27:
			case 'D':
			case 0x13C:
				pressButton(kDoneButton);
				return false;
			case 13:
			case ' ':
				choose = true;
				break;
			case 'H':
			case 0x13B:
				pressButton(kHelpButton);
				selectionHelp();
				shown = -1;
				break;
			case 0x14B:
			case 0x14D:                                         // left and right jump between the columns
				sel = sel < 2 ? 4 : sel < 4 ? 5 : sel < 5 ? 0 : 2;
				break;
			case 9:
			case 0x150:
				sel++;
				break;
			case 0x10F:
			case 0x148:
				sel--;
				break;
			default:
				break;
			}
			sel = sel < 0 ? 5 : sel > 5 ? 0 : sel;
		} else if (e.type == InputEvent::Click || e.type == InputEvent::Move) {
			if (e.type == InputEvent::Click && (inButton(kHelpButton, e.x, e.y) || inButton(kDoneButton, e.x, e.y))) {
				if (inButton(kDoneButton, e.x, e.y)) {
					pressButton(kDoneButton);
					return false;
				}
				pressButton(kHelpButton);
				selectionHelp();
				shown = -1;
				continue;
			}
			for (int n = 0; n < 6; n++) {                       // (the mouse selects the box it is over, leaving a margin of three pixels)
				const int *b = kTrayBox[n];
				if (e.x > b[0] + 3 && e.x < b[2] - 3 && e.y > b[1] + 3 && e.y < b[3] - 3) {
					sel = n;
					break;
				}
			}
			choose = e.type == InputEvent::Click;
		}
		if (!choose)
			continue;
		_trayW = sel < 6 ? kTrayW[sel] : 0;
		_trayH = sel < 6 ? kTrayH[sel] : 0;
		if (_trayH > 6) {                                       // the square tray is wider than the others are high: two pieces start further to the left and below
			_pieces[2].x = (int8)(_pieces[2].x - 5);
			_pieces[2].y = (int8)(_pieces[2].y + 6);
			_pieces[3].x = (int8)(_pieces[3].x - 5);
			_pieces[3].y = (int8)(_pieces[3].y + 6);
		}
		showBackground(0, 0, 319, 199);
		drawTray();
		drawButton(kHelpButton, false);
		drawButton(kDoneButton, false);
		markButtons();
		return true;
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the play

void PentominoPuzzle::playHelp() {
	std::string text = _d._game->messages.string(0xF02A0000);
	const std::string what = _d._game->messages.string(_trayW ? 0xF02A0001 : 0xF02A0002);
	const size_t at = text.find("%s");
	if (at != std::string::npos)
		text.replace(at, 2, what);
	helpWindow(text);
	// the tray and the pieces are drawn again (the one in hand with them: it is taken up once more)
	drawTray();
	markButtons();
	drawPieces();
	if (_held >= 0) {
		liftPiece(_pieces[_held]);
		showHeld();
	}
}

bool PentominoPuzzle::step(int key) {
	// a cursor key moves the piece in hand by one square, as long as it stays on the board
	Piece &p = _pieces[_held];
	const int8 ox = p.x, oy = p.y;
	if (key == 0x148)
		p.y--;
	else if (key == 0x14B)
		p.x--;
	else if (key == 0x14D)
		p.x++;
	else
		p.y++;
	if (outOfBounds(p)) {
		p.x = ox;
		p.y = oy;
		return false;
	}
	restoreScene();
	return true;
}

int PentominoPuzzle::play() {
	_held = -1;
	_last = -1;
	_dragging = false;
	_scene.clear();
	drawPieces();
	bool redraw = false;
	for (;;) {
		if (redraw && _held >= 0) {
			saveScene();
			drawPiece(_pieces[_held], false);
			_prevRow = _pieces[_held].y + 2;
			_prevCol = _pieces[_held].x + 2;
		}
		redraw = false;
		InputEvent e = nextEvent();
		if (e.type == InputEvent::Quit)
			return -1;
		bool solved = false;
		if (e.type == InputEvent::Key) {
			const int k = e.key;
			if (k == 27 || k == 'D' || k == 0x13C) {
				return 0;
			} else if (k == 'H' || k == 0x13B) {
				playHelp();
			} else if (k == '+' || k == '=' || k == 9 || k == '-' || k == 8 || k == 0x10F) {
				// the next piece, or the one before (the piece in hand is put down first)
				if (_held >= 0) {
					if (collides(_pieces[_held]))
						continue;
					dropHeld();
					solved = allPlaced();
				}
				if (!solved) {
					if (k == '+' || k == '=' || k == 9)
						_last = _last < 0 || _last >= 11 ? 0 : _last + 1;
					else
						_last = _last < 0 ? 0 : _last == 0 ? 11 : _last - 1;
					_held = _last;
					liftPiece(_pieces[_held]);
					_dragging = false;
					redraw = true;
				}
			} else if (k == 0x14B || k == 0x14D || k == 0x148 || k == 0x150) {
				if (_held >= 0 && step(k)) {
					redraw = true;
					if (_dragging)
						warpToHeld();
				}
			} else if (k == 'F' || k == 'X' || k == 'V' || k == 'Y' || k == 'R' || k == 'Z' || k == 'L') {
				if (_held >= 0) {
					restoreScene();
					Piece &p = _pieces[_held];
					if (k == 'F' || k == 'X')
						flipHorizontal(p);
					else if (k == 'L')
						rotateLeft(p);
					else if (k == 'R' || k == 'Z')
						rotateRight(p);
					else
						flipVertical(p);
					if (outOfBounds(p)) {
						pushIn(p);
						redraw = true;
						if (_dragging)
							warpToHeld();
					} else {
						drawPiece(p, false);
					}
				}
			} else if (k == 13 || k == ' ') {
				if (_held >= 0) {
					if (!collides(_pieces[_held])) {
						dropHeld();
						solved = allPlaced();
					}
				} else if (_last >= 0 && _last < 12) {
					_held = _last;
					liftPiece(_pieces[_held]);
					redraw = true;
				}
			}
		} else if (e.type == InputEvent::Move || e.type == InputEvent::Click) {
			const int buttons = e.type == InputEvent::Click ? (e.key ? e.key : 1) : 0;
			const int cx = e.x / kCellW, cy = e.y / kCellH;
			if (_held >= 0 && _dragging) {
				int col = cx;
				if (_prevRow != cy || _prevCol != cx) {
					Piece &p = _pieces[_held];
					p.x = (int8)(cx - 2);
					p.y = (int8)(cy - 2);
					pushIn(p);
					col = p.x + 2;
					if (p.y + 2 != _prevRow || _prevCol != col) {
						restoreScene();
						redraw = true;
					}
				}
				if ((buttons & 3) == 1) {
					if (dropHeld())
						solved = allPlaced();
				} else if (buttons) {
					restoreScene();
					Piece &p = _pieces[_held];
					if ((buttons & 3) == 2)
						rotateRight(p);
					else
						flipHorizontal(p);
					if (outOfBounds(p)) {
						pushIn(p);
						warpToHeld();
					}
					redraw = true;
				}
			} else if (buttons) {
				if (inButton(kHelpButton, e.x, e.y) || inButton(kDoneButton, e.x, e.y)) {
					if (inButton(kHelpButton, e.x, e.y)) {
						pressButton(kHelpButton);
						playHelp();
					} else {
						pressButton(kDoneButton);
						return 0;
					}
				} else if (cell(cy * kStride + cx) & 0x0F) {
					const int index = (cell(cy * kStride + cx) & 0x0F) - 1;
					bool ok = true;
					if (_held >= 0) {                      // (a piece taken up with the keys is put down first)
						if (collides(_pieces[_held]))
							ok = false;
						else {
							dropHeld();
							solved = allPlaced();
						}
					}
					if (ok && !solved)
						pickUp(index, true);
				}
			}
		}
		if (solved) {
			flashSolved();
			return 1;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the whole puzzle

int PentominoPuzzle::run() {
	if (!_d._input)
		return 0;                                         // nobody to play it
	byte savedPalette[768];
	memcpy(savedPalette, _scr.palette, sizeof(savedPalette));
	_d._game->call_object_handler(_d._game->state.v.current_room, 0x18);
	_d.fadeScreenOut();
	_d._frameDrawn = false;                                // (the puzzle fills the screen: no name of an object under the pointer, as the main screen is left)
	_d._picNum = -1;
	_d._hover.clear();
	int solved = 0;
	if (loadBackground()) {
		for (;;) {
			for (int i = 0; i < 12; i++) {
				memcpy(_pieces[i].rows, kInitial[i].rows, 5);
				_pieces[i].id = kInitial[i].id;
				_pieces[i].placed = kInitial[i].placed;
				_pieces[i].x = kInitial[i].x;
				_pieces[i].y = kInitial[i].y;
			}
			setupPalette();
			showBackground(0, 0, 319, 199);
			if (!selectTray())
				break;
			const int result = play();
			if (result != 0) {
				solved = result == 1;
				break;
			}
		}
	}
	_d.fadeScreenOut();
	_scr.setPalette(savedPalette);
	const intptr_t redraw[5] = {0x10, 0, 0, 0, 0};
	_d.other("RoomItem_Draw", redraw, 5);
	return solved;
}

int Display::pentominoPuzzle() {
	PentominoPuzzle puzzle(*this);
	setCursor(Arrow);
	const int result = puzzle.run();
	setCursor(Hourglass);                          // (sub_67E2A ends with the hourglass)
	return result;
}

} // namespace Xanth
