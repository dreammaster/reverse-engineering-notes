#include "dgate/screens/pipe.h"

#include <algorithm>

namespace DGate {

enum { kBackPicture = 0x3E00, kLeftEnd = 0x3E01, kRightEnd = 0x3E02, kFirstShape = 0x3E03, kEndY = 95 };
enum { kPutDownSound = 2515, kBeepSound = 2565 };
enum : uint32 { kShapeTable = 0x97B40, kShapeSize = 0x8C, kPieceTable = 0x566E5, kPieceSize = 22, kData = 0x80000, kHelpText = 0x982E8 };
enum : uint32 { kExitLabel = 0x81A64, kHelpLabel = 0x81A69, kUndoLabel = 0x81A6E, kResetLabel = 0x81A73 };

int PipeScreen::run() {
	const bool wasWhole = vars().pipeFixed != 0;
	open();
	Picture picture;
	if (!readTables() || !load(kBackPicture, picture)) {
		close();
		return wasWhole;
	}
	_screen.applyPicturePalette(picture.palette);
	_screen.draw(picture, 0, 0);
	addButton(134, 184, 52, programText(kExitLabel));
	addButton(263, 184, 52, programText(kHelpLabel));
	addButton(263, 152, 52, programText(kUndoLabel));
	addButton(263, 168, 52, programText(kResetLabel));
	placeAll();
	_screen.showPalette();

	int action = kNoAction, x = mouseX(), y = mouseY();
	while (!leaving() && action != kExit) {
		Event e;
		const bool got = next(e);
		action = kNoAction;
		int click = 0;
		if (got && e.type == Event::kMove) {
			x = e.x;
			y = e.y;
			if (_moving)
				followMouse(x, y);
		} else if (got && e.type == Event::kPress) {
			x = e.x;
			y = e.y;
			click = buttonsDown() == (Event::kLeft | Event::kRight) ? 3 : e.button;
		} else if (got && e.type == Event::kKey) {
			switch (e.key < 256 ? toupper(e.key) : e.key) {
			case kKeyUp:
				click = _moving ? 3 : 0;
				break;
			case kKeyRight:
				click = _moving ? 2 : 0;
				break;
			case kKeyLeft:
				if (_moving && !_frames.empty())
					beep();
				else if (_moving)
					turn(true);
				break;
			case kKeyEnter:
				click = 1;
				break;
			case 'E':
			case kKeyEscape:
				action = kExit;
				break;
			case 'H':
			case '?':
				action = kHelp;
				break;
			case 'U':
				action = kUndo;
				break;
			case 'R':
				action = kReset;
				break;
			default:
				break;
			}
			if (_moving)
				action = kNoAction;
		}
		if (click && !_frames.empty())
			beep();
		else if (click && _moving) {
			if (click == 3)
				turnOver();
			else if (click == 2)
				turn(false);
			else if (putDown())
				action = kExit;
		} else if (click) {
			action = buttonAt(x, y);
			if (!action)
				pickUp(x, y);
		}
		animate();
		if (action != kNoAction) {
			pressButton(action);
			keepButton(action);
			act(action);
			forgetInput();
		}
	}
	const bool whole = wasWhole || isWhole();
	close();
	return whole;
}

bool PipeScreen::readTables() {
	for (int i = 0; i < kShapes; i++) {
		Shape &s = _shapes[i];
		const uint32 at = kShapeTable + kShapeSize * (uint32)i;
		const std::vector<int> size = programNumbers(at + 0x18, 2), more = programNumbers(at + 0x30, 23);
		const std::string cells = programBytes(at + 0x20, 16);
		if (!load(kFirstShape + i, s.picture, 1) || more.empty() || cells.empty())
			return false;
		s.baseX = s.picture.x;
		s.baseY = s.picture.y;
		s.picture.x = s.picture.y = 0;
		s.columns = size[0];
		s.rows = size[1];
		memcpy(s.cells, cells.data(), 16);
		for (int k = 0; k < more[0] && k < 8; k++)
			s.corners.push_back(Common::Point((int16)more[(size_t)(7 + 2 * k)], (int16)more[(size_t)(8 + 2 * k)]));
		s.flipFrames = more[3];
		s.flipCount = more[4];
		s.turnFrames = more[5];
		s.turnCount = more[6];
	}
	return true;
}

/** An end of the pipe that is always there. */
void PipeScreen::placeEnd(int number, int x) {
	Picture picture;
	if (!load(number, picture))
		return;
	_screen.drawOver(picture, x, kEndY + 1);
	for (int column = x / kPlaceWidth; column < (x + picture.width + 17) / kPlaceWidth; column++) {
		for (int row = kEndY / kPlaceHeight; row < (kEndY + picture.height + 14) / kPlaceHeight; row++)
			occupy(column, row, true);
	}
}

void PipeScreen::occupy(int column, int row, bool occupied) {
	if (column >= 1 && column <= kColumns && row >= 1 && row <= kRows)
		_occupied[row - 1][column - 1] = occupied;
}

bool PipeScreen::isOccupied(int column, int row) const {
	return column < 1 || column > kColumns || row < 1 || row > kRows || _occupied[row - 1][column - 1];
}

void PipeScreen::occupyShape(const Piece &piece, bool occupied) {
	const Shape &s = _shapes[piece.shapes[(size_t)piece.position]];
	for (int row = 0; row < s.rows; row++) {
		for (int column = 0; column < s.columns; column++) {
			if (s.cells[4 * row + column])
				occupy(piece.column + column, piece.row + row, occupied);
		}
	}
}

/** Every piece the player has goes where it is at the beginning. */
void PipeScreen::placeAll() {
	memset(_occupied, 0, sizeof(_occupied));
	for (int i = kExit; i <= kReset; i++) {
		const Box &b = buttonBox(i);
		occupy(b.x1 / kPlaceWidth, b.y1 / kPlaceHeight, true);
		occupy(b.x1 / kPlaceWidth + 1, b.y1 / kPlaceHeight, true);
	}
	if (_base.empty()) {
		placeEnd(kLeftEnd, 0);
		placeEnd(kRightEnd, 266);
		_base = _screen.grab({0, 0, kWidth - 1, kHeight - 1});
	} else {
		// after a reset the original lets pieces be put on the ends
		for (int column = 1; column <= 2; column++)
			occupy(column, kEndY / kPlaceHeight, false);
	}
	_changes.clear();
	const std::string table = programBytes(kPieceTable, kPieceSize * kPieces);
	auto number = [&table](size_t at) { return (int)(int16)((byte)table[at] | (byte)table[at + 1] << 8); };
	for (int i = 0; i < kPieces && !table.empty(); i++) {
		const size_t at = (size_t)i * kPieceSize;
		Piece &p = _pieces[i];
		p = Piece();
		p.position = number(at + 10);
		p.side = number(at + 14);
		p.shapes = programNumbers(fromProgram(kData + (uint32)(uint16)number(at + 18) + ((uint32)number(at + 20) << 16)), 8);
		if (p.shapes.empty() || !logic()._w.isIn(number(at + 8), kPlayer))
			continue;
		_piece = i;
		newShape(p.shapes[(size_t)p.position]);
		_x = number(at);
		_y = number(at + 4);
		place();
	}
	enableUndo(false);
	draw();
}

void PipeScreen::newShape(int which) {
	_shape = which;
	_width = shape().picture.width;
	_height = shape().picture.height;
}

void PipeScreen::keepButton(int number) {
	const Box &b = buttonBox(number);
	const Picture now = _screen.grab(b);
	for (int y = 0; y < now.height; y++)
		memcpy(&_base.pixels[(size_t)((b.y1 + y) * kWidth + b.x1)], &now.pixels[(size_t)(y * now.width)], (size_t)now.width);
}

void PipeScreen::enableUndo(bool enabled) {
	enableButton(kUndo, enabled);
	keepButton(kUndo);
}

void PipeScreen::draw() {
	_screen.draw(_base, 0, 0);
	for (int i = 0; i < kPieces; i++) {
		const Piece &p = _pieces[i];
		if (p.there && !(_moving && i == _piece))
			_screen.drawOver(_shapes[p.shapes[(size_t)p.position]].picture, p.column * kPlaceWidth, p.row * kPlaceHeight);
	}
	if (_moving)
		_screen.drawOver(_frames.empty() ? shape().picture : _frames[(size_t)_frame], _x, _y);
}

void PipeScreen::act(int action) {
	if (action == kHelp)
		showText({20, 20, 300, 185}, {24, 23, 296, 182}, programText(kHelpText), 13, Screen::kDark);
	else if (action == kReset && !_changes.empty())
		placeAll();
	else if (action == kUndo && !_changes.empty())
		undo();
}

void PipeScreen::undo() {
	const Change change = _changes.back();
	_changes.pop_back();
	occupyShape(_pieces[change.piece], false);
	_pieces[change.piece] = change.before;
	occupyShape(change.before, true);
	draw();
	if (_changes.empty())
		enableUndo(false);
}

// ---- moving a piece

void PipeScreen::pickUp(int x, int y) {
	for (int i = 0; i < kPieces; i++) {
		Piece &p = _pieces[i];
		if (!p.there)
			continue;
		Region r;
		for (const Common::Point &c : _shapes[p.shapes[(size_t)p.position]].corners)
			r.addCorner(c.x + p.column * kPlaceWidth, c.y + p.row * kPlaceHeight);
		if (!r.contains(x, y))
			continue;
		_piece = i;
		newShape(p.shapes[(size_t)p.position]);
		_x = p.column * kPlaceWidth;
		_y = p.row * kPlaceHeight;
		occupyShape(p, false);
		if (_changes.size() >= kUndoMax)
			_changes.erase(_changes.begin());
		_changes.push_back({i, p});
		_grabX = x - _x;
		_grabY = y - _y;
		_moving = true;
		showPointer(false);
		moveMouse(_x, _y);
		draw();
		return;
	}
}

bool PipeScreen::place() {
	Piece &p = _pieces[_piece];
	const int column = _x / kPlaceWidth, row = _y / kPlaceHeight;
	const Shape &s = shape();
	bool free = column >= 1 && row >= 1 && column + s.columns <= kColumns + 1 && row + s.rows <= kRows + 1;
	for (int i = 0; i < 16 && free; i++) {
		if (s.cells[i] && isOccupied(column + i % 4, row + i / 4))
			free = false;
	}
	if (!free) {
		beep();
		return false;
	}
	p.column = column;
	p.row = row;
	p.there = true;
	occupyShape(p, true);
	return true;
}

bool PipeScreen::putDown() {
	const int x = _x, y = _y;
	_x = std::min((_x + 9) / kPlaceWidth * kPlaceWidth, kMaxX - _width);
	_y = std::min((_y + 8) / kPlaceHeight * kPlaceHeight, kMaxY - _height);
	if (!place()) {
		_x = x;
		_y = y;
		return false;
	}
	_moving = false;
	const Piece &now = _pieces[_piece], &before = _changes.back().before;
	if (now.column == before.column && now.row == before.row && now.position == before.position)
		_changes.pop_back();
	else if (_changes.size() == 1)
		enableUndo(true);
	draw();
	moveMouse(_x + _grabX, _y + _grabY);
	showPointer(true);
	playSound(kPutDownSound);
	return isWhole();
}

void PipeScreen::followMouse(int x, int y) {
	x = std::min(x, kMaxX - _width);
	y = std::min(y, kMaxY - _height);
	if (x == _x && y == _y)
		return;
	_x = x;
	_y = y;
	draw();
}

void PipeScreen::turn(bool left) {
	Piece &p = _pieces[_piece];
	const int middleX = _width / 2, middleY = _height / 2, group = p.position / 4 * 4;
	bool forward = left == (p.side < 0);
	p.position = group + (p.position + (forward ? 1 : 3)) % 4;
	if (p.side != 1 && p.side != -1)
		forward = left;
	_width += shape().baseX;
	_height += shape().baseY;
	_oldShape = _shape;
	_shape = p.shapes[(size_t)p.position];
	// the frames of an animation are those of the later position
	const Shape &from = _shapes[forward ? _shape : _oldShape];
	if (from.turnFrames == -1) {
		newShape(_shape);
		if (_shape != _oldShape)
			draw();
		return;
	}
	const int grabX = _grabX;
	_grabX = (middleY - _grabY) * kPlaceWidth / kPlaceHeight + (_width - shape().baseX) / 2;
	_grabY = (grabX - middleX) * kPlaceHeight / kPlaceWidth + (_height - shape().baseY) / 2;
	_byFrames = false;
	startAnimation(from.turnFrames, from.turnCount, forward);
}

void PipeScreen::turnOver() {
	Piece &p = _pieces[_piece];
	p.position = (1 - p.position / 4) * 4 + p.position % 4;
	p.side = -p.side;
	_oldShape = _shape;
	const int next = p.shapes[(size_t)p.position];
	if (shape().flipFrames != -1) {
		_width += shape().baseX;
		_height += shape().baseY;
		_shape = next;
		_byFrames = _oldShape > 0 && _oldShape < 8;
		startAnimation(shape().flipFrames, shape().flipCount, false);
		_byFrames = _oldShape >= 0 && _oldShape < 8;
	} else {
		newShape(next);
		if (_shape != _oldShape)
			draw();
	}
	if (_shape / 4)
		_grabX = _width - _grabX - 1;
	else
		_grabY = _height - _grabY - 1;
}

/** _width and _height are the right and bottom edge of the old shape, where it is in the file. */
void PipeScreen::startAnimation(int firstFrame, int count, bool backwards) {
	const Shape &old = _shapes[_oldShape];
	_frames.assign((size_t)count, Picture());
	_originX = old.baseX;
	_originY = old.baseY;
	for (int i = 0; i < count; i++) {
		Picture &f = _frames[(size_t)i];
		load(firstFrame + i, f, 1);
		_width = std::max(_width, f.x + f.width);
		_height = std::max(_height, f.y + f.height);
		_originX = std::min(_originX, f.x);
		_originY = std::min(_originY, f.y);
	}
	_width -= _originX;
	_height -= _originY;
	for (Picture &f : _frames) {
		f.x -= _originX;
		f.y -= _originY;
	}
	_frame = backwards ? count - 1 : 0;
	_lastFrame = count - 1 - _frame;
	_step = backwards ? -1 : 1;
	_due = time();
	if (_byFrames) {
		_x -= _frames[(size_t)_frame].x;
		_y -= _frames[(size_t)_frame].y;
	} else {
		_x += _originX - old.baseX;
		_y += _originY - old.baseY;
	}
	_x = std::max(0, std::min(_x, kMaxX - _width));
	_y = std::max(0, std::min(_y, kMaxY - _height));
	moveMouse(_x, _y);
}

void PipeScreen::animate() {
	if (_frames.empty() || (int32)(time() - _due) < 0)
		return;
	_due = time() + (uint32)delay(_frames[(size_t)_frame]);
	draw();
	if (_frame != _lastFrame) {
		_frame += _step;
		return;
	}
	if (_byFrames) {
		_x += _frames[(size_t)_lastFrame].x;
		_y += _frames[(size_t)_lastFrame].y;
	} else {
		_x += shape().baseX - _originX;
		_y += shape().baseY - _originY;
	}
	_frames.clear();
	moveMouse(_x, _y);
	newShape(_shape);
	draw();
}

void PipeScreen::beep() {
	playSound(kBeepSound);
}

// ---- is it whole?

/** Follows the pipe from its left end to the right one. In a place each side that is closed has its bit. */
bool PipeScreen::isWhole() const {
	enum { kUp, kRight, kDown, kLeft, kDirections, kSides = 15, kSeen = 16 };
	enum { kStartColumn = 1, kEndColumn = 13, kEndRow = 5 };
	static const int kDx[] = {0, 1, 0, -1}, kDy[] = {-1, 0, 1, 0};
	byte places[kRows + 2][kColumns + 2] = {{0}};
	for (const Piece &p : _pieces) {
		if (!p.there)
			return false;
		const Shape &s = _shapes[p.shapes[(size_t)p.position]];
		for (int i = 0; i < 16; i++) {
			if (i / 4 < s.rows && i % 4 < s.columns)
				places[p.row - 1 + i / 4][p.column - 1 + i % 4] = s.cells[i];
		}
	}
	places[kEndRow][kStartColumn] = kSeen | 13;
	places[kEndRow][kEndColumn] = 7;
	struct Way {
		int column, row, from;
	} at = {kStartColumn, kEndRow, kLeft}, other = {-1, -1, 0};
	for (;;) {
		const int here = places[at.row][at.column] & kSides, from = at.from;
		bool moved = false;
		int back = 0;
		for (int i = 1; i < kDirections && !moved; i++) {
			const int to = (from + i) % kDirections;
			if (here & 1 << to)
				continue;
			back = (to + 2) % kDirections;
			if (here != kSides - (1 << to | 1 << from))
				other = at;              // there is a second way out
			const int column = at.column + kDx[to], row = at.row + kDy[to];
			if ((to == kUp && at.row <= 1) || (to == kDown && at.row >= 11) || (to == kLeft && at.column <= 1) || (to == kRight && at.column >= 15) || row >= kRows + 2 ||
					column >= kColumns + 2)
				continue;
			const byte there = places[row][column];
			if ((there & (1 << back | kSeen)) || !(there & kSides))
				continue;
			at.column = column;
			at.row = row;
			moved = true;
		}
		if (at.column == kEndColumn && at.row == kEndRow)
			return true;
		if (moved) {
			places[at.row][at.column] |= kSeen;
			at.from = back;
		} else {
			if (other.column == -1 || (other.column == at.column && other.row == at.row))
				return false;
			at = other;
			other.column = other.row = -1;
		}
	}
}

} // namespace DGate
