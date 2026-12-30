#include "dgate/screens/magic.h"

#include <algorithm>

namespace DGate {

/** Pictures of file 60. */
enum { kScreenPicture = 0x3C00, kFirstRune = 0x3C01, kListPicture = 0x3C22, kSpellFrames = 28 };
enum { kTooManySound = 2565, kCommandFont = 1, kTextFont = 13, kSelectedFont = 15, kListFont = 17, kListColor = 0x90, kPaper = 13 };
enum : uint32 { kListCancel = 0x81A44, kUnknownSpell = 0xF0200005, kSpellTexts = 0xF0200006, kHelpText = 0xF0200017 };

/** In the order of Logic::kSpells: the first frame of its animation, and its name, in the program or in the messages. */
static const int kAnimations[] = {0x3C23, 0x3C5B, 0x3C3F, 0x3C77, 0x3C93, 0x3CAF, 0x3D00, 0x3CCB, 0x3D1C, 0x3D54, 0x3D38, 0x3D70, 0x3D8C, 0x3DA8, 0x3DC4, 0x3DE0, -1};
static const uint32 kNames[] = {0x819BC, 0x819C5, 0x819CA, 0x819CF, 0xF0200000, 0xF0200001, 0x819DD, 0x819E2, 0x819E9, 0x819F8, 0x81A03, 0x81A08, 0xF0200002, 0x81A0F, 0x81A1C, 0x81A2C, 0x81A37};
/** Only these are in the list. */
enum { kListedSpells = 16 };

static const Box kButtons[] = {{136, 161, 181, 174}, {260, 72, 305, 85}, {260, 89, 305, 102}, {260, 106, 305, 119}, {260, 123, 305, 136}, {260, 140, 305, 153}, {260, 157, 305, 170}};
/** Where the runes are put, and all of that. */
static const Common::Point kPlaceOf[] = {Common::Point(146, 104), Common::Point(166, 96), Common::Point(146, 88), Common::Point(126, 96), Common::Point(126, 112)};
static const Box kPlaceBox = {126, 86, 193, 129};
/** The shape of a rune, from its corner. */
static const Common::Point kRuneCorners[] = {Common::Point(7, 0), Common::Point(18, 0), Common::Point(25, 7), Common::Point(18, 14), Common::Point(7, 14), Common::Point(0, 7)};

int MagicScreen::run() {
	open();
	Picture picture;
	if (!load(kScreenPicture, picture) || !load(kListPicture, _list, 1)) {
		close();
		return -1;
	}
	if (picture.hasPalette)
		_screen.applySmallPalette(picture.palette);
	memcpy(_colors, _screen.palette() + 16 * 3, sizeof(_colors));
	_colors[0] = _colors[1] = 63;          // after the list: the highlight as on the main screen
	_colors[2] = 0;
	memcpy(_listColors, _list.palette + 16 * 3, sizeof(_listColors));
	_screen.draw(picture, 0, 0);
	_under = _screen.grab(kPlaceBox);

	int x = 7, y = 5;
	for (int i = 0; i < (int)sizeof(vars().runesKnown); i++) {
		if (!vars().runesKnown[i])
			continue;
		Rune rune;
		rune.number = i + 1;
		load(kFirstRune + i, rune.picture);
		rune.picture.x = x;
		rune.picture.y = y;
		_screen.drawOver(rune.picture, 0, 0);
		_runes.push_back(rune);
		x += 28;
		if (x >= 314) {
			x = 7;
			y += 19;
		}
	}
	_verb = Verb::UseMagicOn;
	drawCommandLine();
	_marginFont = kListFont;
	fadeIn();

	int action = kNoAction;
	while (!leaving() && action != kCast && action != kCancel) {
		Event e;
		action = kNoAction;
		if (!next(e))
			continue;
		if (e.type == Event::kKey)
			action = keyAction(e.key);
		else if (e.type == Event::kPress) {
			for (int i = 0; i < ARRAYSIZE(kButtons); i++) {
				if (kButtons[i].contains(e.x, e.y))
					action = kCast + i;
			}
			const int rune = runeAt(e.x, e.y);
			if (rune >= 0)
				addRune(rune);
		}
		if (action == kCast && _placed.empty())
			action = kNoAction;
		if (action != kNoAction) {
			press(action);
			act(action);
		}
	}
	close();
	return action == kCast ? _spell : -1;
}

int MagicScreen::keyAction(int key) const {
	switch (key) {
	case kKeyEnter:
	case 'C':
	case 'c':
		return kCast;
	case 'S':
	case 's':
		return kSpells;
	case 'I':
	case 'i':
	case '?':
		return kIdentify;
	case 'U':
	case 'u':
		return kUndo;
	case 'R':
	case 'r':
		return kReset;
	case kKeyEscape:
		return kCancel;
	default:
		return kNoAction;
	}
}

/** Its label moves while the mouse button is down. */
void MagicScreen::press(int action) {
	const Box &b = kButtons[action - kCast], label = {b.x1 + 2, b.y1 + 2, b.x1 + 44, b.y1 + 12};
	const Picture picture = _screen.grab(label);
	_screen.draw(picture, 1, 1);
	waitUntil(time() + 150);
	waitForRelease();
	_screen.draw(picture, 0, 0);
}

void MagicScreen::act(int action) {
	setBusy(true);
	if (action == kHelp)
		_marginFont = kTextFont;
	switch (action) {
	case kSpells: {
		const int verb = chooseFromList();
		if (verb <= 0 || verb == _spell)
			break;
		hideSpell();
		removeRunes();
		_spell = verb;
		const int spell = logic().learnSpell(verb);
		placeSpell(spell, true);
		spellChanged();
		showSpell(spell);
		break;
	}
	case kIdentify: {
		const int spell = logic().learnSpell(_spell);
		showText(std::vector<std::string>(1, texts().message(spell >= 0 && spell < kListedSpells ? kSpellTexts + (uint32)spell : (uint32)kUnknownSpell)));
		break;
	}
	case kUndo:
		if (!_placed.empty()) {
			hideSpell();
			const int button = _placed.back();
			removeRune(true);
			_spell = findSpell();
			spellChanged();
			fly(button, false, true);
			showSpell(logic().learnSpell(_spell));
		}
		break;
	case kReset:
		if (!_placed.empty()) {
			removeRunes();
			_shownSpell = kNoSpell;
			_spell = 0;
			spellChanged();
		}
		break;
	case kHelp: {
		std::vector<std::string> pages;
		pages.push_back(texts().message(kHelpText));
		pages.push_back(texts().message(kHelpText + 1));
		showText(pages);
		break;
	}
	default:
		break;
	}
	setBusy(false);
}

void MagicScreen::spellChanged() {
	const int verb = _spell ? _spell : (int)Verb::UseMagicOn;
	if (verb != _verb) {
		_verb = verb;
		drawCommandLine();
	}
}

void MagicScreen::drawCommandLine() {
	const Legend::Font &f = font(kCommandFont);
	if (!_underCommand.empty())
		_screen.draw(_underCommand, 0, 0);
	_marginFont = kCommandFont;
	const int object = logic()._dobj, right = kWidth - 1;
	std::string line = logic().offer(_verb, object, 0).text;
	int width = Screen::textWidth(f, line, true) + 2;
	const bool two = width >= right;
	if (two) {
		line = logic().offer(_verb, 0, 0).text;
		width = Screen::textWidth(f, line, true) + 2;
	}
	const int y = kHeight - 1 - 2 * f.lineHeight() - 1;
	const Box rows = {0, y, right, kHeight - 1};
	_underCommand = _screen.grab(rows);
	_screen.drawText(f, (right - width) / 2, y, line, Screen::kLight, 0);
	if (two) {
		const std::string name = texts().displayName(object);
		_screen.drawText(f, (right - Screen::textWidth(f, name, true) - 2) / 2, y + f.lineHeight(), name, Screen::kLight, 0);
	}
}

// ---- runes

int MagicScreen::runeAt(int x, int y) const {
	for (size_t i = 0; i < _runes.size(); i++) {
		Region r;
		for (int k = 0; k < ARRAYSIZE(kRuneCorners); k++)
			r.corners.push_back(Common::Point((int16)(_runes[i].picture.x + kRuneCorners[k].x), (int16)(_runes[i].picture.y + kRuneCorners[k].y)));
		const Box box = {_runes[i].picture.x, _runes[i].picture.y, _runes[i].picture.x + 25, _runes[i].picture.y + 14};
		r.box = box;
		if (box.contains(x, y) && r.contains(x, y))
			return (int)i;
	}
	return -1;
}

void MagicScreen::addRune(int button) {
	if (_placed.size() >= kPlaces) {
		playSound(kTooManySound);
		return;
	}
	hideSpell();
	fly(button, true, false);
	placeRune(button);
	_spell = findSpell();
	const int spell = logic().learnSpell(_spell);
	spellChanged();
	showSpell(spell);
}

void MagicScreen::placeRune(int button) {
	const Common::Point &p = kPlaceOf[_placed.size()];
	Picture rune = _runes[(size_t)button].picture;
	rune.x = rune.y = 0;
	_screen.drawOver(rune, p.x, p.y);
	_placed.push_back(button);
}

void MagicScreen::removeRune(bool draw) {
	std::vector<int> left(_placed.begin(), _placed.end() - 1);
	_placed.clear();
	if (!draw)
		return;
	_screen.draw(_under, 0, 0);
	for (size_t i = 0; i < left.size(); i++)
		placeRune(left[i]);
}

void MagicScreen::removeRunes() {
	_placed.clear();
	_screen.draw(_under, 0, 0);
}

bool MagicScreen::fly(int button, bool toPlace, bool canInterrupt) {
	enum { kSteps = 14, kStepTime = 33 };
	Picture rune = _runes[(size_t)button].picture;
	const Common::Point home(rune.x, rune.y), place = kPlaceOf[_placed.size()];
	const Common::Point from = toPlace ? home : place, to = toPlace ? place : home;
	Picture under;
	bool whole = true;
	for (int i = 1; i <= kSteps && whole && !leaving(); i++) {
		if (canInterrupt && isInterrupted()) {
			forgetInput();
			whole = false;
			break;
		}
		const uint32 end = time() + kStepTime;
		if (!under.empty())
			_screen.draw(under, 0, 0);
		if (i < kSteps) {
			rune.x = from.x + (to.x - from.x) * i / kSteps;
			rune.y = from.y + (to.y - from.y) * i / kSteps;
			const Box box = {rune.x, rune.y, rune.x + rune.width - 1, rune.y + rune.height - 1};
			under = _screen.grab(box);
			_screen.drawOver(rune, 0, 0);
		} else
			under.clear();
		waitUntil(end);
	}
	if (!under.empty())
		_screen.draw(under, 0, 0);
	return whole;
}

int MagicScreen::findSpell() const {
	for (int i = 0; i < Logic::kSpellCount; i++) {
		const Logic::Spell &s = Logic::kSpells[i];
		bool same = s.runeCount == (int)_placed.size();
		for (int k = 0; k < s.runeCount && same; k++)
			same = _runes[(size_t)_placed[(size_t)k]].number == s.runes[k];
		if (same)
			return s.verb;
	}
	return 0;
}

// ---- spells

void MagicScreen::showSpell(int spell) {
	_shownSpell = spell;
	if (spell < 0 || kAnimations[spell] < 0)
		return;
	uint32 due = time();
	for (int i = 0; i < kSpellFrames && !leaving(); i++) {
		Picture frame;
		if (!load(kAnimations[spell] + i, frame, 1))
			frame.delayBase = 1;         // some have a frame without anything
		while (!leaving() && !isInterrupted() && (int32)(time() - due) < 0)
			pass();
		if (isInterrupted())
			return;
		_screen.draw(frame, 0, 0);
		due = time() + (uint32)delay(frame);
	}
}

void MagicScreen::hideSpell() {
	const int spell = _shownSpell;
	if (spell < 0)
		return;
	for (int i = kSpellFrames - 1; i >= 0 && kAnimations[spell] >= 0 && !leaving(); i--) {
		Picture frame;
		if (!load(kAnimations[spell] + i, frame, 1))
			frame.delayBase = 1;
		waitUntil(time() + (uint32)delay(frame));
		_screen.draw(frame, 0, 0);
	}
	removeRunes();
	placeSpell(spell, false);
	_shownSpell = kNoSpell;
}

void MagicScreen::placeSpell(int spell, bool fliesIn) {
	const Logic::Spell &s = Logic::kSpells[spell];
	for (int k = 0; k < s.runeCount; k++) {
		for (size_t i = 0; i < _runes.size(); i++) {
			if (_runes[i].number != s.runes[k])
				continue;
			fliesIn = fliesIn && fly((int)i, true, true);
			placeRune((int)i);
		}
	}
	waitForRelease();
}

// ---- windows

int MagicScreen::chooseFromList() {
	struct Line {
		std::string text;
		int verb;
		Box box;
	};
	std::vector<Line> lines;
	const Legend::Font &normal = font(kListFont), &selected = font(kSelectedFont);
	const int right = kWidth - 1, height = normal.lineHeight();
	int width = 0;
	for (int i = 0; i < kListedSpells; i++) {
		if (!vars().spellsKnown[i])
			continue;
		Line line;
		line.text = kNames[i] >> 28 ? texts().message(kNames[i]) : programText(kNames[i]);
		line.verb = Logic::kSpells[i].verb;
		width = std::max(width, normal.textWidth(line.text));
		lines.push_back(line);
	}
	if (lines.empty())
		return -1;
	Line cancel;
	cancel.text = programText(kListCancel);
	cancel.verb = -1;
	lines.push_back(cancel);

	const Box window = {_list.x, _list.y, _list.x + _list.width - 1, _list.y + _list.height - 1};
	const Picture under = _screen.grab(window);
	memcpy(_screen.palette() + 16 * 3, _listColors, sizeof(_listColors));
	_screen.showPalette();
	_screen.drawOver(_list, 0, 0);
	for (size_t i = 0; i < lines.size(); i++) {
		Line &line = lines[i];
		const bool last = i + 1 == lines.size();
		const int w = normal.textWidth(line.text), x = (right - (last ? w : width)) / 2, y = window.y1 + (last ? 145 : 10 + (int)i * height);
		const Box box = {x, y, x + w, y + height - 1};
		line.box = box;
		_screen.drawText(normal, x, y, line.text, kListColor);
	}
	setBusy(false);

	_marginFont = kListFont;
	int lit = -1, chosen = 0;
	while (!chosen && !leaving()) {
		Event e;
		if (!next(e))
			continue;
		const int x = e.type == Event::kKey ? mouseX() : e.x, y = e.type == Event::kKey ? mouseY() : e.y;
		int under2 = -1;
		for (size_t i = 0; i < lines.size(); i++) {
			if (lines[i].box.contains(x, y))
				under2 = (int)i;
		}
		if (e.type == Event::kMove && under2 != lit) {
			if (lit >= 0)
				_screen.drawText(normal, lines[(size_t)lit].box.x1, lines[(size_t)lit].box.y1, lines[(size_t)lit].text, kListColor);
			lit = under2;
			if (lit >= 0)
				_screen.drawText(selected, lines[(size_t)lit].box.x1, lines[(size_t)lit].box.y1, lines[(size_t)lit].text, kListColor);
		} else if (e.type == Event::kKey && e.key == kKeyEscape)
			chosen = -1;
		else if (e.type == Event::kPress || (e.type == Event::kKey && e.key == kKeyEnter)) {
			if (under2 >= 0)
				chosen = lines[(size_t)under2].verb;
			else if (!window.contains(x, y))
				chosen = -1;
		}
	}
	waitForRelease();
	setBusy(true);
	_screen.draw(under, 0, 0);
	memcpy(_screen.palette() + 16 * 3, _colors, sizeof(_colors));
	_screen.showPalette();
	return chosen;
}

void MagicScreen::showText(const std::vector<std::string> &pages) {
	const Box box = {12, 30, 308, 170}, second = {13, 31, 307, 169}, paper = {20, 37, 300, 163};
	const Picture under = _screen.grab(box);
	_screen.clear(box);
	_screen.bevel(box, Screen::kRaised);
	_screen.bevel(second, Screen::kRaised);
	for (size_t i = 0; i < pages.size() && !leaving(); i++) {
		_screen.fill(paper, kPaper);
		Legend::TextWindow &window = textWindow(paper, kTextFont, 0);
		window.setMargins(font(kTextFont).xCenter(), font(kTextFont).yCenter());
		window.setPen(font(_marginFont).xCenter(), font(_marginFont).yCenter());
		window.print(_screen.surface(), pages[i]);
		_screen.touch();
		waitForInput();
	}
	_marginFont = kListFont;
	_screen.draw(under, 0, 0);
}

} // namespace DGate
