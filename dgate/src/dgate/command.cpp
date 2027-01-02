/* The mouse and the keys: how a command is put together from a verb and one or two things. */
#include "dgate/mainscreen.h"

#include <algorithm>

namespace DGate {

/** What F7 says. */
enum : uint32 { kAnimationSwitched = 0x80442, kDis = 0x8043B, kEn = 0x8043F };

void MainScreen::handleEvent(const Event &event) {
	switch (event.type) {
	case Event::kMove:
	case Event::kRelease:
		pointerMoved();
		break;
	case Event::kPress:
		clicked(event.button);
		break;
	case Event::kKey:
		keyPressed(event.key);
		break;
	default:
		break;
	}
}

/** A click or key ends the use of the space below the picture for a long text. */
void MainScreen::showInventoryAgain(bool forGood) {
	setOverlay(TextOverlay::kInventoryShown);
	if (forGood)
		setOverlay(TextOverlay::kNoOverlay);
	if (!scene().partyChanged)
		return;
	drawParty(vars().partyCount, true);
	drawInventory();
	if (!forGood && _overlay.state == TextOverlay::kInventoryShown) {
		const Box box = {_overlay.under.x, _overlay.under.y, _overlay.under.x + _overlay.under.width - 1, _overlay.under.y + _overlay.under.height - 1};
		_overlay.under = _screen.grab(box);
	}
	scene().partyChanged = 0;
}

void MainScreen::pointerMoved() {
	int x = _mouseX, y = _mouseY;
	const Box &inventory = window(Layout::kPartyWindow);
	if (x >= inventory.x1 && y >= inventory.y1)
		showInventoryAgain(false);
	else
		setOverlay(TextOverlay::kTextShown);

	const RegionMap::Hit hit = _regions.find(x, y);
	int verb = 0, object = 0;
	if (hit.what && hit.what->type == Region::kVerbs)
		verb = hit.window == Layout::kPartyWindow ? Verb::UseMagicOn : verbAt(hit.region, y);
	else if (hit.what && (hit.what->type == Region::kObject || hit.what->type == Region::kIcon) && (hit.region || _verb || _obj))
		object = hit.what->id;             // the room itself only for a command that has been started
	if (object != _hoverObject)
		command(false, _verb, _obj, _obj2, 0, object);
	if (!_verb && verb != _hoverVerb) {
		highlightVerb(verb, y);
		if (_obj)
			command(false, _verb, _obj, _obj2, verb, 0);
	}
	_hoverVerb = verb;
	_hoverObject = object;
}

void MainScreen::clicked(int button) {
	showInventoryAgain(true);
	int x = _mouseX, y = _mouseY;
	const bool right = (button & Event::kRight) != 0;
	const RegionMap::Hit hit = _regions.find(x, y);
	if (!hit.what)
		return;
	Region::Type type = hit.what->type;
	const int id = hit.what->id;
	if (right) {
		if (!hit.window && type == Region::kPlain)
			_rightVerb = 0;
		else if (type != Region::kVerbs && !_rightVerb)
			type = Region::Type(0);
	}

	bool chosen = false;
	switch (type) {
	case Region::kVerbs: {
		int verb = hit.window == Layout::kPartyWindow ? (int)Verb::UseMagicOn : verbAt(hit.region, y);
		if (right) {
			if (verb == Verb::Look)
				verb = Verb::LookAt;
			if (y < _verbsEnd) {
				// from the list that is always there: from now on the right button does this
				_rightVerb = verb;
				break;
			}
		}
		chosen = verb != 0;
		if (verb == _verb)
			verb = 0;
		else
			highlightVerb(verb, y);
		_verb = verb;
		command(true, verb, _obj, _obj2, 0, 0);
		chosen = verb != 0;
		break;
	}
	case Region::kObject:
	case Region::kIcon: {
		if (type == Region::kIcon)
			highlightRegion(hit.window, hit.region);
		if (!_verb && right)
			_verb = _rightVerb;
		const bool runs = command(true, _verb, _obj, _obj2, 0, id);
		if (!runs) {
			clearObjectVerbs();
			_objectVerbs = World(_state).verbMenu(_obj ? _obj : id);
			_objectVerbsEnd = drawVerbs(_objectVerbs, _verbsEnd);
		}
		if (!_obj || id == _obj) {
			_obj = id;
			if (!runs)
				command(false, _verb, id, _obj2, 0, id);
		} else
			_obj2 = id;
		if (runs) {
			if (right) {
				// so that the player sees what will be done
				const uint32 end = _host.time() + 500;
				while ((int32)(_host.time() - end) < 0 && !leaving())
					pass(false);
			}
			highlightVerb(0, 0);
			_hoverVerb = _hoverObject = 0;
		}
		chosen = id != 0;
		break;
	}
	case Region::kPlain:
		if (hit.window == Layout::kPictureWindow && scene().roomHidden == 1)
			go(clickMap(x, y));
		else if (hit.window == Layout::kArrowsWindow && hit.region && (int)_things.size() > _party->slots) {
			scrollInventory(hit.region - 1);
			chosen = true;
		}
		break;
	case Region::kCompass:
		go(clickCompass(x, y));
		break;
	case Region::kAction:
		pressAction(hit.region);
		doAction(hit.region);
		break;
	default:
		break;
	}

	while (_buttons && !leaving())
		pass(animationsWanted());
	if (!chosen && !_commandPosted && (_verb || _obj || _obj2))
		resetCommand();
}

void MainScreen::scrollInventory(int direction) {
	const Box &b = _layout.arrows[0];
	drawPart(_layout.arrowPressed[direction], b.x1, b.y1, 1);
	waitForRelease();
	drawPart(_layout.arrowPressed[direction], b.x1, b.y1, 1);
	if (direction == 0)
		_scroll = std::max(0, _scroll - _party->slots / 2);
	else if (_scroll + _party->slots < (int)_things.size())
		_scroll += _party->slots / 2;
	drawInventory();
}

void MainScreen::go(int direction) {
	if (direction <= 0)
		return;
	resetCommand();
	_input = Command{Verb::Go, direction, 0};
	_commandPosted = true;
}

int MainScreen::clickCompass(int x, int y) {
	for (int i = 0; i < 10; i++) {
		Picture arrow;
		if (!(_compass >> i & 1) || !_pictures.load(_layout.compassPicture + 1 + i, 1, arrow))
			continue;
		const Box box = {_layout.compassX + arrow.x, _layout.compassY + arrow.y, _layout.compassX + arrow.x + arrow.width - 1,
				_layout.compassY + arrow.y + arrow.height - 1};
		if (!box.contains(x, y))
			continue;
		const int pressed = _layout.compassPicture + 11 + i;
		drawPart(pressed, _layout.compassX, _layout.compassY, 1);
		waitForRelease();
		drawPart(pressed, _layout.compassX, _layout.compassY, 1);
		return i + 1;
	}
	return 0;
}

void MainScreen::keyPressed(int key) {
	static const struct { int key, direction; } kDirections[] = {{kKeyUp, Logic::kNorth}, {kKeyPageUp, Logic::kNortheast}, {kKeyRight, Logic::kEast},
		{kKeyPageDown, Logic::kSoutheast}, {kKeyDown, Logic::kSouth}, {kKeyEnd, Logic::kSouthwest}, {kKeyLeft, Logic::kWest}, {kKeyHome, Logic::kNorthwest},
		{kKeyInsert, Logic::kUp}, {kKeyDelete, Logic::kDown}};
	static const struct { int key, verb; } kVerbKeys[] = {{'C', Verb::Close}, {'G', Verb::Give}, {'L', Verb::Look}, {'O', Verb::Open}, {'P', Verb::Put},
		{'T', Verb::Take}};

	showInventoryAgain(true);
	if (key >= 'a' && key <= 'z')
		key -= 32;
	for (int i = 0; i < ARRAYSIZE(kDirections); i++) {
		if (kDirections[i].key == key) {
			go(kDirections[i].direction);
			return;
		}
	}
	for (int i = 0; i < ARRAYSIZE(kVerbKeys); i++) {
		if (kVerbKeys[i].key == key) {
			verbKey(kVerbKeys[i].verb);
			return;
		}
	}
	switch (key) {
	case kKeyF1:
	case kKeyF1 + 1:
	case kKeyF1 + 2:
	case kKeyF1 + 3:
		resetCommand();
		doAction(Layout::kWaitButton + key - kKeyF1);
		break;
	case 'Z':
		resetCommand();
		doAction(Layout::kWaitButton);
		break;
	case 'U':
		resetCommand();
		doAction(Layout::kUndoButton);
		break;
	case 'Q':
	case kKeyEscape:
	case 3:
		resetCommand();
		askToQuit();
		break;
	case 'S':
	case kKeyF5:
		resetCommand();
		save();
		break;
	case 'R':
	case kKeyF5 + 1:
		resetCommand();
		restore();
		break;
	case 'H':
	case '?':
	case '/':
		resetCommand();
		help();
		break;
	case kKeyF5 + 2:
		scene().noAnimations = !scene().noAnimations;
		print(_texts->fill(programText(kAnimationSwitched), {programText(scene().noAnimations ? kDis : kEn)}));
		break;
	default:
		break;
	}
}

/** A key for a verb: it goes with what is under the pointer. */
void MainScreen::verbKey(int verb) {
	highlightVerb(0, 0);
	_verb = verb;
	const RegionMap::Hit hit = _regions.find(_mouseX, _mouseY);
	if (hit.what && (hit.what->type == Region::kObject || hit.what->type == Region::kIcon)) {
		if (!_obj)
			_obj = hit.what->id;
		else if (hit.what->id != _obj)
			_obj2 = hit.what->id;
	}
	command(true, _verb, _obj, _obj2, 0, 0);
}

void MainScreen::pressAction(int button) {
	const Box &b = _layout.buttons[button - Layout::kWaitButton];
	const Box box = {b.x1, b.y1, b.x1 + _layout.pressedWidth - 1, b.y1 + _layout.pressedHeight - 1};
	const Picture before = _screen.grab(box);
	const bool map = button == Layout::kMapButton;
	drawPart(_layout.pressedPictures[button - Layout::kWaitButton] + (map && !scene().roomHidden ? 1 : 0), b.x1, b.y1);
	const uint32 end = _host.time() + 150;
	while ((_buttons || (int32)(_host.time() - end) < 0) && !leaving())
		pass(false);
	if (!map)
		_screen.draw(before, 0, 0);
}

void MainScreen::doAction(int button) {
	switch (button) {
	case Layout::kWaitButton:
		command(true, Verb::Wait, 0, 0, 0, 0);
		waitForInput(500);
		break;
	case Layout::kOptionsButton:
		options();
		break;
	case Layout::kMapButton:
		showMap(!scene().roomHidden);
		drawMapButton();
		break;
	case Layout::kUndoButton:
		undo();
		break;
	default:
		break;
	}
	_pointer = kNormalPointer;
}

void MainScreen::showMap(bool on) {
	if ((scene().roomHidden != 0) == on)
		return;
	_shownPicture = 0;
	_room.clear();
	if (on)
		_mapPlace.room = -1;
	scene().roomHidden = on;
	_paletteOnly = false;
	redraw(kRoom);
}

// ---- the command that is being put together

void MainScreen::resetCommand() {
	_verb = _obj = _obj2 = 0;
	restoreCommandLine();
	_useMagic = false;
	highlightVerb(0, 0);
	clearObjectVerbs();
	drawInventory();
}

void MainScreen::restoreCommandLine() {
	_screen.draw(_underCommand, 0, 0);
	_underCommand.clear();
}

void MainScreen::showCommand(int run, int verb, int obj, int obj2, int verb2, int obj3) {
	if (_regions.hasWindow(Layout::kPictureWindow))
		command(run != 0, verb, obj, obj2, verb2, obj3);
}

bool MainScreen::command(bool run, int verb, int obj, int obj2, int verb2, int obj3) {
	if (leaving())
		return false;
	const bool haveVerb = verb != 0;
	if (!verb)
		verb = verb2;
	Logic::Offer offer;
	if (verb || (obj && obj3)) {
		if (obj3) {
			if (!obj)
				obj = obj3;
			else if (!obj2 && obj3 != obj)
				obj2 = obj3;
		}
		offer = _logic->offer(verb, obj, obj2);
		_input = offer.command;
		if (offer.useMagic && !_useMagic) {
			_useMagic = true;
			scene().partyChanged = 1;
		}
		shorten(offer);
	} else {
		if (!obj)
			obj = obj3;
		// without anything the verb of the last line stays lit, as in the original
		if (obj) {
			offer.text = _texts->displayName(obj);
			_input.verb = 0;
		}
	}
	const bool runs = run && offer.state != Logic::Offer::kNo;
	if (runs)
		_commandPosted = true;
	if (!haveVerb && !verb2)
		highlightVerb(_input.verb, _input.verb ? verbY(_input.verb, obj) : 0);

	// The line
	restoreCommandLine();
	std::string line = offer.text;
	int width;
	while ((width = Screen::textWidth(_menuFont, line, true) + 2) >= _layout.commandWidth) {
		size_t end = line.size();
		while (end > 0 && line[end == line.size() ? end - 1 : end] != ' ')
			end--;
		line = line.substr(0, end) + _program.string(0x80014 /* ... */);
		if (!end)
			break;
	}
	const int x = (_layout.commandCenter2 - width) / 2, y = _layout.commandBottom - _menuFont.lineHeight() - 1;
	const Box box = {x, y, x + width, y + _menuFont.lineHeight() + 2};
	_underCommand = _screen.grab(box);
	_screen.drawText(_menuFont, x, y, line, offer.state == Logic::Offer::kUnusual ? Screen::kDark : Screen::kLight, 0);
	return runs;
}

/** Leaves out the first words of the names if the line would be too long. */
void MainScreen::shorten(Logic::Offer &offer) const {
	size_t *const places[2][2] = {{&offer.name, &offer.nameEnd}, {&offer.name2, &offer.name2End}};
	for (int i = 0; i < 2; i++) {
		const size_t start = *places[i][0], end = *places[i][1];
		if (end <= start || Screen::textWidth(_menuFont, offer.text, true) + 2 <= _layout.commandWidth)
			continue;
		const size_t space = offer.text.rfind(' ', end - 1);
		if (space == std::string::npos || space <= start)
			continue;
		const size_t gone = space + 1 - start;
		offer.text.erase(start, gone);
		if (i == 0) {
			offer.name2 -= gone;
			offer.name2End -= gone;
		}
	}
}

int MainScreen::verbY(int verb, int obj) {
	for (size_t i = 0; i < _globalVerbs.size(); i++) {
		if (_globalVerbs[i] == verb)
			return _layout.verbsY + (int)i * verbLine();
	}
	const std::vector<int> verbs = World(_state).verbMenu(obj);
	for (size_t i = 0; i < verbs.size(); i++) {
		if (verbs[i] == verb)
			return _verbsEnd + (int)i * verbLine();
	}
	return 0;
}

int MainScreen::verbAt(int region, int &y) {
	const Region *r = _regions.get(Layout::kWholeWindow, region);
	const std::vector<int> &verbs = region == Layout::kGlobalVerbs ? _globalVerbs : _objectVerbs;
	const int row = (y - r->box.y1) / verbLine();
	y = r->box.y1 + row * verbLine();
	return row >= 0 && row < (int)verbs.size() ? verbs[(size_t)row] : 0;
}

void MainScreen::highlightVerb(int verb, int y) {
	if (verb == _litVerb)
		return;
	if (_litVerb == Verb::UseMagicOn) {
		if (const Region *r = _regions.get(Layout::kPartyWindow, _magicRegion)) {
			if (_magicRegion > 0) {
				const Box box = {r->box.x1, r->box.y1, r->box.x1 + _layout.iconWidth - 1, r->box.y1 + _layout.iconHeight - 1};
				_screen.recolor(box, Screen::kHighlight, Screen::kIconBackground);
			}
		}
	} else if (_litVerb && _litY > 0)
		_screen.drawText(_menuFont, _layout.verbsX, _litY, verbName(_litVerb), Screen::kLight);
	if (verb == Verb::UseMagicOn)
		highlightRegion(Layout::kPartyWindow, _magicRegion > 0 ? _magicRegion : -1);
	else if (verb && y > 0)
		_screen.drawText(_menuFont, _layout.verbsX, y, verbName(verb), Screen::kHighlight);
	_litVerb = verb;
	_litY = y;
}

void MainScreen::clearObjectVerbs() {
	const Box box = {_layout.verbsX, _verbsEnd, _layout.verbsRight, _objectVerbsEnd};
	_screen.clear(box);
	_regions.remove(Layout::kWholeWindow, Layout::kObjectVerbs);
}

void MainScreen::processCommand() {
	_pointer = kBusyPointer;
	const Command input = _input;
	resetCommand();
	clearText();
	_logic->command(input.verb, input.dobj, input.iobj);
	speakAll();
	_pointer = kNormalPointer;
	if (leaving())
		return;
	if (input.verb == Verb::UseMagicOn && _input.verb == Verb::Transfer)
		command(false, Verb::Transfer, input.iobj, 0, 0, 0);
	if (_overlay.state == TextOverlay::kTextShown) {
		// the long text stays until the player wants something else
		waitForRelease();
		const Box &party = window(Layout::kPartyWindow);
		while (!leaving() && !inputWaiting() && _mouseX >= party.x1 && _mouseY >= party.y1) {
			doRegular();
			pass(animationsWanted());
		}
		waitForRelease();
		// a click has done its work with that, a key hasn't
		for (size_t i = _events.size(); i-- > 0;) {
			if (_events[i].type == Event::kPress)
				_events.erase(_events.begin() + (int)i);
		}
	}
}

} // namespace DGate
