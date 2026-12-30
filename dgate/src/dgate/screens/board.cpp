#include "dgate/screens/board.h"

namespace DGate {

enum { kBoardPicture = 0x4000, kArrowPicture = 0x4001, kTurnSound = 2519 };
enum { kWidthOfArrow = 45, kHeightOfArrow = 38, kUpright = 1, kCornerCount = 8 };
/** After this many tries there is a button for hints; the first is a text, the others turn an arrow each. */
enum { kTriesForHint = 5, kHints = 14 };
enum : uint32 { kCorners = 0x5A9E1, kPlaces = 0x988D8, kStart = 0x988B4, kSolution = 0x98C49, kHelpText = 0x98920, kHintText = 0x98B17 };
enum : uint32 { kUndoLabel = 0x81BA4, kResetLabel = 0x81BA9, kHelpLabel = 0x81BAF, kExitLabel = 0x81BB4, kHintLabel = 0x81BB9 };

int BoardScreen::run() {
	open();
	Picture picture;
	_places = programNumbers(kPlaces, 2 * kArrows);
	_start = programNumbers(kStart, kArrows);
	if (!load(kBoardPicture, picture) || _places.empty() || _start.empty()) {
		close();
		return 0;
	}
	_screen.applySmallPalette(picture.palette);
	_screen.draw(picture, 0, 0);
	addButton(263, 136, 52, programText(kUndoLabel));
	addButton(263, 152, 52, programText(kResetLabel));
	addButton(263, 168, 52, programText(kHelpLabel));
	addButton(263, 184, 52, programText(kExitLabel));
	if (scene().boardTries >= kTriesForHint) {
		addHint();
		scene().boardHints = 1;
	}
	for (int i = 0; i < 4 * kSteps; i++)
		load(kArrowPicture + i, _pictures[i], 1);
	const std::vector<int> corners = programNumbers(kCorners, 2 * kCornerCount);
	for (int i = 0; i < kArrows; i++) {
		const int x = _places[(size_t)(2 * i)], y = _places[(size_t)(2 * i + 1)];
		_under[i] = _screen.grab({x, y, x + kWidthOfArrow - 1, y + kHeightOfArrow - 1});
		for (size_t k = 0; k + 1 < corners.size(); k += 2)
			_regions[i].addCorner(x + corners[k], y + corners[k + 1]);
	}
	reset();
	_touched = false;
	_screen.showPalette();

	int action = kNoAction;
	while (!leaving() && action != kExit) {
		Event e;
		if (!next(e))
			continue;
		action = kNoAction;
		int x = e.x, y = e.y;
		if (e.type == Event::kKey) {
			switch (e.key < 256 ? toupper(e.key) : e.key) {
			case 'U':
				action = kUndo;
				break;
			case 'R':
				action = kReset;
				break;
			case '?':
				action = kHelp;
				break;
			case 'H':
				action = _hintThere ? kHint : kNoAction;
				break;
			case kKeyEscape:
				action = kExit;
				break;
			case kKeyEnter:
				x = mouseX();
				y = mouseY();
				break;
			default:
				continue;
			}
		}
		if ((e.type == Event::kKey && e.key == kKeyEnter) || e.type == Event::kPress) {
			action = buttonAt(x, y);
			for (int i = 0; i < kArrows && !action; i++) {
				if (_regions[i].contains(x, y))
					action = kFirstArrow + i;
			}
		}
		if (action >= kFirstArrow) {
			_touched = true;
			action = turn(action - kFirstArrow) ? kExit : kNoAction;
			_solved = action == kExit;
		}
		if (action == kNoAction)
			continue;
		pressButton(action);
		forgetInput();
		if (action == kHelp)
			showText({32, 36, 288, 164}, {40, 43, 280, 157}, programText(kHelpText), 13);
		else if (action == kHint) {
			hint();
			if (_solved)
				action = kExit;
		} else if (action == kUndo && !_turned.empty()) {
			_touched = true;
			const int last = _turned.back();
			_turned.pop_back();
			turn(last, true);
			if (_turned.empty())
				enableButton(kUndo, false);
		} else if (action == kReset) {
			_touched = true;
			if (!_turned.empty())
				scene().boardTries++;
			if (scene().boardTries == kTriesForHint && !_hintThere)
				addHint();
			reset();
		}
	}
	close();
	if (!_solved)
		scene().boardTries++;
	return _solved;
}

void BoardScreen::addHint() {
	addButton(263, 120, 52, programText(kHintLabel));
	_hintThere = true;
}

void BoardScreen::reset() {
	for (int i = 0; i < kArrows; i++) {
		_arrows[i] = _start[(size_t)i];
		drawArrow(i, 0);
	}
	_turned.clear();
	enableButton(kUndo, false);
}

bool BoardScreen::turn(int n, bool back) {
	const int column = n % kSize, row = n / kSize;
	const int neighbours[] = {n, column < kSize - 1 ? n + 1 : -1, column > 0 ? n - 1 : -1, row > 0 ? n - kSize : -1, row < kSize - 1 ? n + kSize : -1};
	if (!back) {
		if (_turned.size() >= kUndoMax)
			_turned.erase(_turned.begin());
		_turned.push_back(n);
		if (_turned.size() == 1 && !_hinting)
			enableButton(kUndo, true);
		playSound(kTurnSound);
	}
	uint32 due = time();
	for (int step = back ? kSteps : 1; step <= kSteps && !leaving(); step++) {
		waitUntil(due);
		for (int i : neighbours) {
			if (i < 0)
				continue;
			if (step == kSteps)
				_arrows[i] = (_arrows[i] + (back ? 3 : 1)) % 4;
			drawArrow(i, step % kSteps);
		}
		due = time() + (uint32)delay(_pictures[0]);
	}
	return isSolved();
}

void BoardScreen::drawArrow(int n, int step) {
	_screen.draw(_under[n], 0, 0);
	_screen.drawOver(_pictures[_arrows[n] * kSteps + step], _places[(size_t)(2 * n)], _places[(size_t)(2 * n + 1)]);
}

bool BoardScreen::isSolved() const {
	for (int a : _arrows) {
		if (a != kUpright)
			return false;
	}
	return true;
}

/** From the second on, the arrows are turned in the order of the solution, one more with each hint. */
void BoardScreen::hint() {
	int32 &hints = scene().boardHints;
	if (hints == 0) {
		showText({32, 36, 288, 164}, {40, 43, 280, 157}, programText(kHintText), 1);
		hints++;
		return;
	}
	const std::vector<int> solution = programNumbers(kSolution, kHints);
	if (hints >= kHints || solution.empty())
		return;
	_hinting = true;
	if (!_turned.empty() || _touched) {
		_touched = false;
		reset();
		for (int i = 1; i <= hints; i++)
			turn(solution[(size_t)i]);
	} else
		turn(solution[(size_t)hints]);
	_hinting = false;
	if (++hints == kHints) {
		enableButton(kHint, false);
		_solved = true;
	}
}

} // namespace DGate
