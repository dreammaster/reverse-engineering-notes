/* What single parts of the game need more than once. */
#include "dgate/logic/logic.h"

namespace DGate {

// ---- Drevlin

bool Logic::isPipe(int obj) {
	for (int i = 0; i < kPipeCount; i++) {
		if (kPipes[i] == obj)
			return true;
	}
	return false;
}

// ---- Hand Hall: the prints open a way when they are touched in the order of the continent seen in the window

void Logic::pressHand(int hand) {
	static const int kPrints[5][5] = {{119, 120, 121, 0, 0}, {122, 123, 124, 125, 129}, {122, 125, 126, 124, 0}, {122, 127, 0, 0, 0}, {128, 125, 124, 0, 0}};
	static const int kLengths[5] = {3, 5, 4, 2, 3};
	static const int kFirstHand = 119, kHandCount = 11;
	static const int kPictures[kHandCount] = {0x608, 0x60A, 0x606, 0x60C, 0x60E, 0x612, 0x610, 0x614, 0x616, 0x618, 0x61A};
	static const int kDrawn[kHandCount] = {0x618, 0x606, 0x608, 0x60A, 0x60C, 0x60E, 0x610, 0x612, 0x614, 0x616, 0x61A};

	if (_v.handHallWallOpen) {
		print(msg(15, 176));
		return;
	}
	_stage.waitForRelease();
	if (hand >= kFirstHand && hand < kFirstHand + kHandCount)
		_stage.showPictures(-1, kPictures[hand - kFirstHand], 2);
	print(msg(15, 177), name(kThe | kCapital | kVerb, hand, text(0x81448 /* slide */)));
	if (!_v.windowContinent)
		return;
	const int *prints = kPrints[_v.windowContinent - 1];
	if (hand == prints[_v.handprintStep]) {
		if (++_v.handprintStep != kLengths[_v.windowContinent - 1])
			return;
		for (int i = 0; i < kHandCount; i++)
			_stage.drawPicture(kDrawn[i], 1);
		_v.handHallWallOpen = 1;
		_w.setDefaultVerb(Obj::Object117, Verb::GoThru);
		print(msg(15, 178));
		_stage.showPictures(-1, pic(55, 132), 12);
		_v.handprintStep = 0;
		addScore(25, true, false);
	} else
		_v.handprintStep = hand == prints[0] ? 1 : 0;
}

// ---- City: the lockpick. Three moves in the right order open a lock; after a wrong one it is noticed only at the end.

bool Logic::movePick(int lock, int32 &step, const int *moves) {
	_w.removeVerb(Obj::Lockpick, _verb);
	switch (_verb) {
	case Verb::Push:
	case Verb::Shake:
		print(msg(16, 209));
		_stage.playSound(2539, 1, 0);
		break;
	case Verb::Turn:
	case Verb::Tilt:
		print(msg(16, 207));
		_stage.playSound(2541, 1, 0);
		break;
	case Verb::Twist:
		print(msg(16, 205));
		_stage.playSound(2540, 1, 0);
		break;
	default:
		print(msg(16, 211));
		_stage.playSound(2538, 1, 0);
		break;
	}
	step++;
	if (!_w.hasAttr(lock, kAttrOwn)) {
		if (moves[step] == _verb)
			return step >= 3;
		_w.setAttr(lock, kAttrOwn);
		if (_verb != Verb::Twist)            // never right, and noticed at once
			return false;
	}
	if (step >= 3) {
		print(msg(16, 206));
		_w.clearVerbs(Obj::Lockpick);
		take(Obj::Lockpick);
		step = 0;
		_w.clearAttr(lock, kAttrOwn);
	}
	return false;
}

// ---- Necropolis: the bottles for the dog

bool Logic::isBottle(int obj) {
	return obj >= Obj::Bottle387 && obj <= Obj::Bottle392;
}

bool Logic::haveAnyBottle() const {
	for (int i = Obj::Bottle387; i <= Obj::Bottle392; i++) {
		if (_w.isIn(i, kPlayer))
			return true;
	}
	return false;
}

int Logic::takeBottle() {
	if (!_v.playingAsDog)
		return 0;
	if (haveAnyBottle())
		print(msg(24, 204));
	else {
		take(_dobj);
		print(msg(24, 205));
	}
	_w.addVerb(_dobj, Verb::Drop);
	return 1;
}

// ---- Path: whom the double hits

void Logic::printBottleOwner(int obj) {
	if (obj == Obj::Double)
		print(text(0x817CC /* you */));
	else if (obj == kPlayer)
		print(text(0x817D1 /* himself */));
	else if (_w.isIn(obj, kPlayer))
		print(text(0x817DA /* his own%s */), name(kName, obj));
	else
		print(name(kThe, obj));
}

// ---- Catacombs

int Logic::scentDirection() const {
	static const struct {
		int row, column, direction;
	} kCells[] = {{1, 4, kNorth}, {2, 4, kNorth}, {3, 4, kNorth}, {4, 4, kWest}, {4, 3, kSouth}, {3, 3, kWest}, {3, 2, kNorth}, {4, 2, kNorth}, {5, 2, kNorth},
			{6, 2, kWest}, {6, 1, kNorth}, {7, 1, kNorth}, {8, 1, kNorth}};
	for (size_t i = 0; i < sizeof(kCells) / sizeof(kCells[0]); i++) {
		if (kCells[i].row == _v.mazeRow && kCells[i].column == _v.mazeColumn)
			return kCells[i].direction;
	}
	return 0;
}

bool Logic::scentHere(int &direction) const {
	direction = 0;
	if (_v.currentRoom == Obj::Catacombs)
		direction = scentDirection();
	return direction || _v.currentRoom == Obj::OutsideCatacombs || _v.currentRoom == Obj::ColossusRoom;
}

void Logic::printWay(int direction) {
	for (int i = 0; i < 4; i++) {
		if (kMazeWays[i].direction == direction)
			print(text(0x81956 /* %s. */), text(kMazeWays[i].name));
	}
}

} // namespace DGate
