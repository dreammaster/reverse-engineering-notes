#include "dgate/screens/clock.h"

namespace DGate {

enum { kClockPicture = 0x4400, kFirstHand = 0x4401, kSecondHand = 0x4433 };
/** The signs are polygons of six points; the solution begins with something else. */
enum : uint32 { kSignCorners = 0x55983, kSolution = 0x9796C, kHelpText = 0x9797C };
enum : uint32 { kExitLabel = 0x81A4C, kHelpLabel = 0x81A51, kUndoLabel = 0x81A56, kResetLabel = 0x81A5B };
enum { kCorners = 6 };

int ClockScreen::run() {
	open();
	Picture picture;
	if (!load(kClockPicture, picture)) {
		close();
		return 0;
	}
	_screen.applyPicturePalette(picture.palette);
	_screen.draw(picture, 0, 0);
	if (isVga()) {
		addButton(134, 184, 52, programText(kExitLabel));
		addButton(263, 184, 52, programText(kHelpLabel));
		addButton(263, 152, 52, programText(kUndoLabel));
		addButton(263, 168, 52, programText(kResetLabel));
	} else {
		addButton(268, 440, 104, programText(kExitLabel));
		addButton(526, 440, 104, programText(kHelpLabel));
		addButton(526, 364, 104, programText(kUndoLabel));
		addButton(526, 402, 104, programText(kResetLabel));
	}
	for (int i = 0; i < kPositions; i++) {
		load(kFirstHand + i, _hands[0][i], 1);
		load(kSecondHand + i, _hands[1][i], 1);
	}
	_solution = programNumbers(kSolution, kTurns);
	const std::vector<int> corners = programNumbers(kSignCorners, kSigns * kCorners * 2);
	for (int i = 0; i < kSigns && !corners.empty(); i++) {
		Region r;
		for (int k = 0; k < kCorners; k++)
			r.addCorner(corners[(size_t)((i * kCorners + k) * 2)], corners[(size_t)((i * kCorners + k) * 2 + 1)]);
		_signs.push_back(r);
	}
	reset();
	_screen.showPalette();

	int action = kNoAction;
	while (!leaving() && action != kExit) {
		Event e;
		if (!next(e))
			continue;
		action = kNoAction;
		if (e.type == Event::kKey)
			action = keyAction(e.key);
		else if (e.type == Event::kPress) {
			action = buttonAt(e.x, e.y);
			// where two touch it is the one that was added last
			for (size_t i = _signs.size(); i-- > 0 && !action;) {
				if (_signs[i].contains(e.x, e.y))
					action = kFirstSign + (int)i;
			}
		}
		if (action == kNoAction)
			continue;
		if (action < kFirstSign)
			pressButton(action);
		forgetInput();
		if (action >= kFirstSign) {
			if (!turnTo(action - kFirstSign, _way))
				continue;
			otherWay();
			if (_sign != _solution[_turns.size()])
				_right = false;
			_turns.push_back(_sign);
			if (_turns.size() == kTurns) {
				action = kExit;
				pressButton(action);
			} else
				enableButton(kUndo, true);
		} else if (action == kHelp)
			showText(isVga() ? Box{28, 49, 270, 151} : Box{56, 117, 541, 362}, isVga() ? Box{36, 56, 262, 144} : Box{72, 133, 525, 346},
				programText(kHelpText), 1);
		else if (action == kReset) {
			if (_turns.size() > 1)
				reset();
			else
				_right = true;
		} else if (action == kUndo && _turns.size() > 1) {
			_turns.pop_back();
			turnTo(_turns.back(), _way);
			otherWay();
			_right = true;
			for (size_t i = 1; i < _turns.size(); i++)
				_right = _right && _turns[i] == _solution[i];
			if (_turns.size() == 1)
				enableButton(kUndo, false);
		}
	}
	close();
	return _right && _turns.size() == kTurns;
}

int ClockScreen::keyAction(int key) const {
	switch (key < 256 ? toupper(key) : key) {
	case 'E':
	case kKeyEnter:
	case kKeyEscape:
		return kExit;
	case 'H':
	case '?':
		return kHelp;
	case 'U':
		return kUndo;
	case 'R':
		return kReset;
	case 'M':
		return kFirstSign;
	case 'T':
		return kFirstSign + 1;
	case 'C':
		return kFirstSign + 2;
	case 'W':
		return kFirstSign + 3;
	case 'D':
		return kFirstSign + 4;
	default:
		return kNoAction;
	}
}

void ClockScreen::reset() {
	_right = true;
	_way = kClockwise;
	turnTo(0, kAtOnce);
	_turns.assign(1, 0);
	enableButton(kUndo, false);
}

bool ClockScreen::turnTo(int sign, Way way) {
	enum { kNoTurnSound = 2565 };
	if (sign == _sign) {
		playSound(kNoTurnSound);
		return false;
	}
	if (way == kAtOnce) {
		_sign = sign;
		drawHands(sign * kSteps);
		return true;
	}
	setBusy(true);
	uint32 due = time();
	while (_sign != sign && !leaving()) {
		const int from = _sign * kSteps;
		_sign = (_sign + (way == kClockwise ? 1 : kSigns - 1)) % kSigns;
		for (int i = 1; i <= kSteps && !leaving(); i++) {
			waitUntil(due);
			const int position = (from + (way == kClockwise ? i : kPositions - i)) % kPositions;
			drawHands(position);
			due = time() + (uint32)delay(_hands[0][position]);
		}
		if (_sign != sign)
			waitUntil(due = time() + 250);
	}
	setBusy(false);
	return true;
}

void ClockScreen::drawHands(int position) {
	const Picture &a = _hands[0][position], &b = _hands[1][position];
	_screen.draw(_under, 0, 0);
	const Box box = {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x + a.width, b.x + b.width) - 1, std::max(a.y + a.height, b.y + b.height) - 1};
	_under = _screen.grab(box);
	_screen.drawOver(a, 0, 0);
	_screen.drawOver(b, 0, 0);
}

} // namespace DGate
