/* The room: its picture with what lies over it, and what moves in it. */
#include "dgate/mainscreen.h"

#include <algorithm>

#include "dgate/datafiles.h"

namespace DGate {

// ---- the picture

void MainScreen::loadRegions(int picture, int window, RegionMap &out) const {
	Common::Bytes data;
	Legend::RgnFile regions;
	if (_files.load(dataFileName(picture >> 8, "RGN"), data) && regions.load(data) && (size_t)(picture & 255) < regions.size())
		out.setPicture(window, regions.scene((size_t)(picture & 255)));
}

void MainScreen::drawRoom() {
	if (scene().roomHidden || leaving() || !_regions.hasWindow(Layout::kPictureWindow))
		return;
	_pointer = kBusyPointer;
	const Box &w = window(Layout::kPictureWindow);
	const int picture = _logic->roomPicture(vars().currentRoom);
	_newRoomPicture = false;
	if (picture != -1) {
		_regions.addWindow(Layout::kPictureWindow, w);
		loadRegions(picture, Layout::kPictureWindow, _regions);
	}
	if (picture != _shownPicture || _room.empty()) {
		_shownPicture = picture;
		_logic->setShownPicture(picture);
		_newRoomPicture = true;
		if (picture == -1) {
			_room.clear();
			_screen.fill(w, Screen::kBoxColor);
			_paletteOnly = true;
		} else {
			if (_pictures.load(picture, 0, _room) && _room.hasPalette)
				_screen.applyPalette(_room.palette);
			_paletteOnly = false;
		}
	} else if (_screen.isBlack() && _room.hasPalette)
		_screen.applyPalette(_room.palette);

	if (_logic->callObject(vars().currentRoom, Phase::DrawRoom))
		_paletteOnly = false;
	_screen.keepInterfaceColors();
	if (vars().playingAsDog)
		_screen.makeGray();
	if (!_paletteOnly) {
		_paletteOnly = true;
		stopAnimations();
		_screen.draw(_room, w.x1, w.y1, w);
		showPalette();
		startAnimations();
	} else
		showPalette();
	_pointer = kNormalPointer;
}

int MainScreen::drawOverlays(uint32 table, int count) {
	const Logic::Overlay *overlays = Logic::overlays(table);
	int changed = 0;
	if (!overlays)
		return 0;
	if (_newRoomPicture)
		memset(_overlayDrawn, 0, sizeof(_overlayDrawn));
	count = std::min<int>(count, kMaxOverlays);
	Picture p;
	for (int i = 0; i < count; i++) {
		if (!_overlayDrawn[i] || _logic->overlayVisible(overlays[i]))
			continue;
		changed = 1;
		if (_pictures.load(overlays[i].picture, 1, p) && p.invert) {
			if (!_room.empty())
				_room.add(p);
			_overlayDrawn[i] = false;
		} else {
			// what was below it is gone: start again
			_pictures.load(_shownPicture, 0, _room);
			memset(_overlayDrawn, 0, sizeof(_overlayDrawn));
			break;
		}
	}
	for (int i = 0; i < count; i++) {
		if (_overlayDrawn[i] || !_logic->overlayVisible(overlays[i]))
			continue;
		if (!_room.empty() && _pictures.load(overlays[i].picture, 1, p))
			_room.add(p);
		_overlayDrawn[i] = true;
		changed = 1;
	}
	return changed;
}

void MainScreen::hideOverlays(uint32 table, int count) {
	const Logic::Overlay *overlays = Logic::overlays(table);
	for (int i = 0; overlays && i < count; i++) {
		if (_logic->overlayVisible(overlays[i]))
			continue;
		if (overlays[i].picture)
			_regions.disableRegion(Layout::kPictureWindow, overlays[i].picture);
		else
			_regions.disableObject(Layout::kPictureWindow, overlays[i].object);
	}
}

void MainScreen::drawPicture(int picture, int frame) {
	Picture p;
	if (leaving() || !_pictures.load(picture, frame, p))
		return;
	const Box &w = window(Layout::kPictureWindow);
	_screen.draw(p, w.x1, w.y1, w);
	if (p.hasPalette) {
		_screen.applyPalette(p.palette);
		showPalette();
	}
}

void MainScreen::fullScreenPicture(int picture) {
	Picture p;
	if (leaving() || !_pictures.load(picture, 0, p))
		return;
	fadeOut();
	_screen.fill(Screen::kWhole, 0);
	_screen.draw(p, 0, 0);
	if (p.hasPalette)
		_screen.applyPalette(p.palette);
	fadeIn();
}

// ---- pictures that are shown one after the other

uint32 MainScreen::frameTime(const Picture &frame) {
	return (uint32)(50 * frame.delayBase + _random.next() % (50 * frame.delayRandom + 1));
}

void MainScreen::showRoomFrame(const Picture &frame) {
	const Box &w = _talk.shown ? _talk.box : window(Layout::kPictureWindow);
	_screen.draw(frame, w.x1, w.y1, w);
}

void MainScreen::showPictures(int background, int picture, int count) {
	if (background >= 0)
		fullScreenPicture(background);
	uint32 due = 0;
	for (int i = 0; i < count && !leaving(); i++) {
		Picture p;
		if (!_pictures.load(picture + i, 1, p))
			break;
		if (!i)
			due = _host.time();
		while ((int32)(_host.time() - due) < 0 && !inputWaiting() && !leaving())
			pass(false);
		if (inputWaiting() || leaving())
			break;
		if (p.hasPalette) {
			_screen.applyPalette(p.palette);
			showPalette();
		}
		showRoomFrame(p);
		due = _host.time() + frameTime(p);
	}
}

void MainScreen::showFrame(int picture, int count, int backwards) {
	std::vector<Picture> frames;
	loadFrames(picture, count, frames);
	const int n = (int)frames.size();
	for (int i = 0; i < n && !leaving(); i++) {
		const Picture &p = frames[(size_t)(backwards ? n - 1 - i : i)];
		const uint32 due = _host.time() + frameTime(p);
		if (!backwards)
			showRoomFrame(p);
		while ((int32)(_host.time() - due) < 0 && !leaving())
			pass(false);
		if (backwards)
			showRoomFrame(p);
	}
}

bool MainScreen::loadFrames(int picture, int count, std::vector<Picture> &out) {
	out.resize((size_t)count);
	for (int i = 0; i < count; i++) {
		if (!_pictures.load(picture + i, 1, out[(size_t)i])) {
			out.resize((size_t)i);
			return false;
		}
	}
	return true;
}

// ---- animations

int MainScreen::loadAnimation(int picture, int count, int direction, int startTime) {
	if (_animations.size() >= kMaxAnimations)
		return -1;
	Animation a;
	if (!loadFrames(picture, count, a.frames) || !count)
		return -1;
	a.direction = direction;
	a.next = direction < 0 ? count - 1 : 0;
	a.due = (uint32)startTime + (_animating ? _host.time() : 0);
	a.active = _animating;
	_animations.push_back(a);
	return (int)_animations.size() - 1;
}

void MainScreen::setAnimationCallback(int slot, uint32 function) {
	if (slot >= 0 && slot < (int)_animations.size())
		_animations[(size_t)slot].callback = function;
}

void MainScreen::removeAnimation(int slot) {
	if (slot >= 0 && slot < (int)_animations.size())
		_animations.erase(_animations.begin() + slot);
	if (_animations.empty())
		_animating = false;
}

void MainScreen::unloadPictures() {
	_animations.clear();
	_animating = false;
}

void MainScreen::startAnimation(int slot) {
	if (slot >= 0 && slot < (int)_animations.size()) {
		_animations[(size_t)slot].due = _host.time();
		_animations[(size_t)slot].active = true;
	}
}

void MainScreen::pauseAnimation(int slot) {
	if (slot >= 0 && slot < (int)_animations.size())
		_animations[(size_t)slot].active = false;
}

void MainScreen::startAnimations() {
	if (_animations.empty())
		return;
	_animating = true;
	for (size_t i = 0; i < _animations.size(); i++) {
		Animation &a = _animations[i];
		a.next = a.direction < 0 ? (int)a.frames.size() - 1 : 0;
		a.due += _host.time();
		a.active = true;
	}
}

void MainScreen::stopAnimations() {
	_animating = false;
	for (size_t i = 0; i < _animations.size(); i++) {
		Animation &a = _animations[i];
		if (a.direction)
			a.direction = 1;
		a.due = 0;
		a.active = false;
	}
}

/** loop: again when they are over. False if all are over, or nothing moves. */
bool MainScreen::updateAnimations(int loop) {
	if (!_animating || _animations.empty())
		return false;
	bool over = false;
	const size_t count = _animations.size();
	for (size_t i = 0; i < count && i < _animations.size(); i++) {
		Animation &a = _animations[i];
		if (!a.active || a.next < 0 || (int32)(_host.time() - a.due) < 0)
			continue;
		const int shown = a.next, last = (int)a.frames.size() - 1;
		const bool invert = a.frames[(size_t)shown].invert;
		const int timed = shown > 0 && a.direction < 0 && invert ? shown - 1 : shown;
		a.due = _host.time() + frameTime(a.frames[(size_t)timed]);
		showRoomFrame(a.frames[(size_t)shown]);
		if (a.direction) {
			a.next += a.direction;
			if (a.next < 0 || a.next > last) {
				if (loop == 1) {
					a.direction = -a.direction;
					a.next += (invert ? 1 : 2) * a.direction;
				} else
					a.next = -1;
			}
		} else if (++a.next > last)
			a.next = loop == 1 ? 0 : -1;
		if (a.next < 0) {
			over = true;
			for (size_t k = 0; k < _animations.size(); k++)
				over = over && _animations[k].next < 0;
		}
		if (a.callback)
			animationCallback(a.callback, shown, (int)i);
	}
	return !over;
}

void MainScreen::animateUntilInput(int times) {
	startAnimations();
	while (!leaving() && !inputWaiting() && updateAnimations(times))
		pass(false);
	stopAnimations();
}

void MainScreen::animateUntil(uint8 &flag) {
	while (!flag && !leaving()) {
		// something is wrong if nothing moves: don't wait for ever
		if (!_animating) {
			flag = 1;
			break;
		}
		pass(true);
	}
}

// ---- what happens during animations

/** Boxes of Limbeck in his study, four ints each. */
static const uint32 kStudyBoxes = 0x939D3;

void MainScreen::moveRoomRegion(int region, const Tables::SmallBox *box) {
	const Box &w = window(Layout::kPictureWindow);
	const Box to = {_pictures.toScreenX(box->x1) + w.x1, _pictures.toScreenY(box->y1) + w.y1, _pictures.toScreenX(box->x2) + w.x1,
			_pictures.toScreenY(box->y2) + w.y1};
	_regions.move(Layout::kPictureWindow, region, to);
}

void MainScreen::drawWorker(int frame) {
	if (frame < 0 || frame >= 58)
		return;
	if (World(_state).isIn(Obj::Bucket, Obj::DeadWorker))
		moveRoomRegion(10, &Tables::kWorkerBoxes[frame]);
	moveRoomRegion(9, &Tables::kSnakeBoxes[frame]);
}

/** Valve Room: the valve is turned. If the pipe is broken, the steam stops for a while. */
int MainScreen::valvePuzzle() {
	enum { kTurning = 2510 };
	SceneVars &x = scene();
	_pointer = kBusyPointer;
	if (!x.roomHidden)
		animateUntil(x.pipeJustFixed);
	else
		x.pipeJustFixed = 1;
	waitForRelease();
	if (!vars().pipeFixed) {
		removeAnimation(x.valveSlot);
		x.valveSlot = -1;
		if (!x.roomHidden && x.steamSlot == -1)
			replaceAnimation(x.steamSlot, pic(50, 138), 37, 0, 0, 0x2946C);
		else
			x.valveTurned = 1;
	}
	playSound(kTurning, 3, 0);
	showPictures(-1, pic(50, 92), 34);
	if (!x.roomHidden)
		animateUntil(x.valveTurned);
	else {
		removeAnimation(x.steamSlot);
		x.steamSlot = -1;
		x.valveTurned = 1;
	}
	_pointer = kNormalPointer;
	return 0;
}

void MainScreen::nextFrame010() {
	const Tables::StudyStep *steps = Tables::kStudySteps[_dwarfSet];
	SceneVars &x = scene();
	if (steps[x.limbeckFrame].frame == -1) {
		x.limbeckWait = 0;
		return;
	}
	const Box &w = window(Layout::kPictureWindow);
	// where he is, on the screen: the two programs have different numbers, so they are read from the one that is running
	const std::string table = _program.bytes(kStudyBoxes + 16 * (uint32)steps[x.limbeckFrame].box, 16);
	if (table.size() != 16)
		return;
	const auto at = [&table](size_t i) { return (int)((byte)table[i] | (byte)table[i + 1] << 8); };
	const Box to = {at(0) + w.x1, at(4) + w.y1, at(8) + w.x1, at(12) + w.y1};
	_regions.move(Layout::kPictureWindow, 6, to);
	x.limbeckWait = steps[(x.limbeckFrame + 1) % 3].frame;
}

/** Limbeck's Study: what he does next is chosen by chance. */
void MainScreen::animateDwarf() {
	SceneVars &x = scene();
	int picture, count;
	if (World(_state).isIn(Obj::Parchment15, Obj::Desk12) && _random.next(3) == 0) {
		const bool first = _random.next(2) != 0;
		picture = first ? pic(50, 20) : pic(50, 71);
		count = first ? 17 : 21;
		_dwarfSet = first ? 0 : 1;
	} else {
		const int which = _random.next(8);
		picture = Tables::kStudyAnimations[which].picture;
		count = Tables::kStudyAnimations[which].count;
		_dwarfSet = which + 2;
	}
	x.limbeckSlot = loadAnimation(picture, count, 0, 0);
	setAnimationCallback(x.limbeckSlot, 0x28002);
	_dwarfEnd = count - 1;
	x.limbeckFrame = 0;
	nextFrame010();
	x.limbeckWait = 0;
}

void MainScreen::replaceAnimation(int32 &slot, int picture, int count, int direction, int startTime, uint32 callback) {
	slot = loadAnimation(picture, count, direction, startTime);
	setAnimationCallback(slot, callback);
}

/** Control Room: a dwarf has done his work once. Now and then another one takes his place. */
void MainScreen::figurineDone(int which, int frame) {
	static const uint8 kChances[] = {25, 13, 13, 13, 9, 19, 5, 11, 9, 19, 25, 21, 11};
	SceneVars &x = scene();
	const int now = x.figurineAnimation[which];
	if (now < 0 || now >= ARRAYSIZE(kChances) || frame != kDwarfAnimations[now].count - 1 || _random.next(kChances[now]) != 0)
		return;
	x.figurineUsed[now] = 0;
	const int slot = x.figurineSlot[which];
	removeAnimation(slot);
	for (int i = 0; i < 2; i++) {
		if (x.figurineSlot[i] > slot)
			x.figurineSlot[i]--;
	}
	int next;
	do
		next = _random.next(ARRAYSIZE(kChances));
	while (x.figurineUsed[next]);
	x.figurineUsed[next] = 1;
	x.figurineAnimation[which] = next;
	replaceAnimation(x.figurineSlot[which], kDwarfAnimations[next].picture, kDwarfAnimations[next].count, 0, 0, kDwarfAnimations[next].callback);
}

/** The functions that the original calls after each frame, by their addresses there. */
void MainScreen::animationCallback(uint32 function, int frame, int slot) {
	enum { kSteam = 2547, kPlazaCrowd = 2512, kTavern = 2528, kGalleyPot = 2520, kDwarfHammer = 2521, kGate = 2549, kFountain = 2559, kValve = 2511 };
	SceneVars &x = scene();
	switch (function) {
	case 0x2A303:
	case 0x2A2DD:
		if ((function == 0x2A303 || frame == 10) && !isSoundPlaying(kSteam))
			playSound(kSteam, 0, 0);
		break;
	case 0x38DC1:
		if (!isSoundPlaying(kTavern))
			playSound(kTavern, 0, 0);
		break;
	case 0x3218F:
		if (frame == 0)
			playSound(kPlazaCrowd, 1, 0);
		break;
	case 0x3E6E9:
		if (frame == 4)
			playSound(kFountain, 1, 0);
		break;
	case 0x35B14:
		x.plazaRobberyDone = frame == 93;
		break;
	case 0x29460:
		x.pipeJustFixed = frame == 11;
		break;
	case 0x2946C:
		if (frame == 10)
			playSound(kValve, 1, 0);
		x.valveTurned = frame == 36;
		if (x.valveTurned) {
			removeAnimation(x.steamSlot);
			x.steamSlot = -1;
			if (!vars().pipeFixed)
				replaceAnimation(x.valveSlot, pic(50, 126), 12, 0, 0, 0x29460);
		}
		break;
	case 0x510E7:
		if ((frame == 2 && (vars().cityWardDispelled || World(_state).hasAttr(Obj::LabyrinthGate, kAttrOpen))) || (frame == 29 && !vars().cityWardDispelled))
			playSound(kGate, 1, 0);
		break;
	case 0x32134:
		// the street rat runs away
		if (x.plazaSlot >= 0 && x.plazaSlot < (int)_animations.size()) {
			const Picture &p = _animations[(size_t)x.plazaSlot].frames[(size_t)frame];
			const Box &w = window(Layout::kPictureWindow);
			const Box to = {p.x + w.x1, p.y + w.y1, p.x + p.width + w.x1, p.y + p.height + w.y1};
			_regions.move(Layout::kPictureWindow, 8, to);
		}
		x.plazaRoundDone = frame == 29;
		break;
	case 0x3F71A:
		drawWorker(frame);
		break;
	case 0x28002:
		if (frame == _dwarfEnd) {
			removeAnimation(x.limbeckSlot);
			animateDwarf();
			_animating = true;
		} else if (frame == x.limbeckWait) {
			nextFrame010();
			x.limbeckFrame = (x.limbeckFrame + 1) % 3;
		} else if (_dwarfSet == 9) {
			if (frame == 30 || frame == 57)
				playSound(kDwarfHammer, 1, 0);
			else if (frame == 70)
				stopSound(kDwarfHammer);
		}
		break;
	case 0x2B384:
		if (frame == 2)
			playSound(kGalleyPot, 1, 0);
		else if (frame == 17) {
			removeAnimation(x.galleySlot);
			replaceAnimation(_galleySteamSlot, pic(50, 238), 6, 0, 500, 0x2B32A);
		}
		break;
	case 0x2B32A:
		if (frame == 5 && _random.next(2) == 0) {
			removeAnimation(_galleySteamSlot);
			replaceAnimation(x.galleySlot, pic(51, 103), 18, 0, 1500, 0x2B384);
		}
		break;
	case 0x515D4: {
		// Xar: 0 he waits, 1 he turns away ...; after each movement chance decides about the next one
		struct Movement { int state, picture, count, direction; };
		static const Movement kMovements[] = {{0, 0x39B1, 3, 1}, {1, 0x39B4, 4, 1}, {2, 0x39B8, 4, 0}, {3, 0x39BC, 16, 1}, {4, 0x39CC, 2, 1}};
		int next = -1;
		if (frame == 3 && x.xarFrame == 1)
			next = 4;
		else if (frame == 1 && x.xarFrame == 4)
			next = 0;
		else if (frame == 2 && x.xarFrame == 0)
			next = _random.next(3) == 0 ? 3 : 2;
		else if (frame == 3 && x.xarFrame == 2) {
			if (_random.next(3) == 0)
				next = 3;
		} else if (frame == 15 && x.xarFrame == 3)
			next = _random.next(3) == 0 ? 1 : 2;
		if (next >= 0) {
			const Movement &m = kMovements[next];
			x.xarFrame = next;
			removeAnimation(x.xarSlot);
			replaceAnimation(x.xarSlot, m.picture, m.count, m.direction, 0, 0x515D4);
			startAnimations();
		}
		break;
	}
	default:
		for (int i = 0; i < 2; i++) {
			if (x.figurineSlot[i] == slot) {
				figurineDone(i, frame);
				break;
			}
		}
		break;
	}
}

} // namespace DGate
