#include "dgate/mainscreen.h"

#include <algorithm>

#include "dgate/datafiles.h"

namespace DGate {

/** Where the pointers are in the program: 16 words of the mask, then 16 of the image. */
static const uint32 kPointerAddresses[] = {0x9A074, 0x9A174, 0x9A0F4, 0x9A034, 0x9A134, 0x9A0B4, 0x98832, 0x98872};
static const Common::Point kPointingAt[] = {Common::Point(0, 0), Common::Point(0, 0), Common::Point(0, 0), Common::Point(0, 0), Common::Point(0, 0), Common::Point(0, 0), Common::Point(1, 4), Common::Point(11, 4)};

MainScreen::MainScreen(Host &host, const Common::GameFiles &files, GameState &state, Random &random, const ProgramText &program, const Layout &layout)
	: _host(host), _files(files), _state(state), _random(random), _program(program), _layout(layout), _logic(nullptr), _texts(nullptr),
	  _pictures(files, layout.width == 320), _screen(layout.width, layout.height) {
	_regions.setSmall(layout.width == 320);
	_front = &_screen;
	_mouseX = _mouseY = _buttons = 0;
	_unseenMove = _canUndo = false;
	_sound = SoundSettings{_host.canPlay(Host::kMusic), _host.canPlay(Host::kSounds), _host.canPlay(Host::kVoices), true, 100};
	_tune = -1;
	_shownParty = 0;
	_party = &_layout.party[0];
	reset();
}

void MainScreen::reset() {
	_pointer = kNormalPointer;
	_pointerHidden = 0;
	_shownPointer = nullptr;
	_request = kNothing;
	_unseenMove = true;                  // what is under the pointer now?
	_tutorial.active = false;
	_room.clear();
	_shownPicture = 0;
	_newRoomPicture = _paletteOnly = false;
	memset(_overlayDrawn, 0, sizeof(_overlayDrawn));
	_animations.clear();
	_animating = false;
	_dwarfEnd = _dwarfSet = 0;
	_galleySteamSlot = -1;
	_buffer.clear();
	_overlay = TextOverlay();
	_verb = _obj = _obj2 = 0;
	_input = Command{0, 0, 0};
	_useMagic = false;
	_rightVerb = _hoverVerb = _hoverObject = _litVerb = _litY = 0;
	_underCommand.clear();
	_objectVerbs.clear();
	_globalVerbsChanged = true;
	_verbsEnd = _objectVerbsEnd = 0;
	_commandPosted = false;
	_scroll = 0;
	_things.clear();
	_magicRegion = 0;
	_magicPicture = _layout.magicPicture;
	_compass = 0;
	_mapPlace = MapPlace{-1, 0, 0};
	_exitUp = _exitDown = false;
	_timeout = 0;
	_regular = 0;
	_voices.clear();
	_events.clear();
}

void MainScreen::resume() {
	_unseenMove = true;
	_request = kNothing;
	_pointer = kNormalPointer;
	_pointerHidden = 0;
	_canUndo = false;
	_buffer.clear();
	_events.clear();
	_commandPosted = false;
	if (_regions.hasWindow(Layout::kPictureWindow))
		resetCommand();
}

void MainScreen::showOnly(const std::string &text) {
	clearText();
	print(text);
}

bool MainScreen::load() {
	Common::Bytes data;
	if (!_files.load(dataFileName(_layout.textFont, "FNT"), data) || !_textFont.load(data) || !_files.load(dataFileName(_layout.menuFont, "FNT"), data) ||
			!_menuFont.load(data) || !_files.load(dataFileName(_layout.listFont, "FNT"), data) || !_listFont.load(data) ||
			!_files.load(dataFileName(_layout.helpFont, "FNT"), data) || !_helpFont.load(data))
		return false;
	Picture backdrop;
	if (!_pictures.load(_layout.backdropPicture, 0, backdrop) || !backdrop.hasPalette)
		return false;
	_screen.setBackdrop(backdrop);
	for (int i = 0; i < ARRAYSIZE(kPointerAddresses); i++) {
		const std::string bytes = _program.bytes(kPointerAddresses[i], 64);
		if (bytes.size() != 64)
			return false;
		_pointers[i].x = kPointingAt[i].x;
		_pointers[i].y = kPointingAt[i].y;
		for (int k = 0; k < 32; k++) {
			const uint16 row = (uint16)((byte)bytes[(size_t)(2 * k)] | (byte)bytes[(size_t)(2 * k + 1)] << 8);
			(k < 16 ? _pointers[i].mask[k] : _pointers[i].image[k - 16]) = row;
		}
	}
	return true;
}

const Pointer *MainScreen::pointer() const {
	return _pointerHidden > 0 ? nullptr : &_pointers[_pointer + (_front == &_screen && _layout.width == 640 ? 0 : 3)];      // three of them are for 320 x 200
}

// ---- time and input

void MainScreen::play() {
	_pointer = kNormalPointer;
	while (!leaving()) {
		if (!_logic->posted().empty()) {
			// a rule has begun a command that the player completes
			const Command c = _logic->posted().front();
			_logic->posted().pop_front();
			command(false, c.verb, c.dobj, c.iobj, 0, 0);
			_verb = c.verb;
			_obj = c.dobj;
			_obj2 = c.iobj;
		}
		if (_commandPosted) {
			_commandPosted = false;
			processCommand();
		} else if (!_voices.empty()) {
			speakAll();
			_pointer = kNormalPointer;
		} else if (!_events.empty()) {
			const Event e = _events.front();
			_events.pop_front();
			if (e.type == Event::kMove)
				_unseenMove = false;
			handleEvent(e);
		} else if (_unseenMove) {
			_unseenMove = false;
			handleEvent(Event(Event::kMove, _mouseX, _mouseY));
		} else {
			doRegular();
			pass(animationsWanted());
		}
	}
}

bool MainScreen::animationsWanted() {
	return !scene().noAnimations && !scene().roomHidden;
}

void MainScreen::pass(bool animations) {
	if (animations)
		updateAnimations(1);
	if (_tutorial.active)
		tutorialGoesOn();
	if (_front->takeChanged() || pointer() != _shownPointer) {
		_shownPointer = pointer();
		_host.show(*_front, _shownPointer);
	}
	Event e = _host.nextEvent();
	if (e.type == Event::kNone) {
		_host.sleep(10);
		return;
	}
	for (; e.type != Event::kNone; e = _host.nextEvent()) {
		if (e.type == Event::kQuit) {
			_request = kQuit;            // the window has been closed
			return;
		}
		if (_tutorial.active) {
			// the player can only end it
			if (e.type == Event::kKey && (e.key == kKeyEscape || e.key == 3)) {
				_tutorial.active = false;
				showHelpPage(_texts->message(0xF0020003));
				ask(kTutorialOver);
				return;
			}
			continue;
		}
		if (e.type != Event::kKey) {
			_mouseX = e.x;
			_mouseY = e.y;
		}
		if (e.type == Event::kPress)
			_buttons |= e.button;
		else if (e.type == Event::kRelease)
			_buttons &= ~e.button;
		if (e.type == Event::kMove && !_events.empty() && _events.back().type == Event::kMove)
			_events.back() = e;
		else
			_events.push_back(e);
	}
	_host.show(*_front, pointer());
}

bool MainScreen::inputWaiting() const {
	for (size_t i = 0; i < _events.size(); i++) {
		if (_events[i].type == Event::kKey || _events[i].type == Event::kPress)
			return true;
	}
	return false;
}

bool MainScreen::takeInput(Event &event) {
	while (!_events.empty()) {
		event = _events.front();
		_events.pop_front();
		if (event.type == Event::kKey || event.type == Event::kPress)
			return true;
		_unseenMove = _unseenMove || event.type == Event::kMove;
	}
	return false;
}

void MainScreen::forgetInput() {
	for (const Event &e : _events)
		_unseenMove = _unseenMove || e.type == Event::kMove;
	_events.clear();
}

void MainScreen::waitForRelease() {
	while (_buttons && !leaving())
		pass(false);
}

int MainScreen::waitForInput(int time) {
	_pointer = time ? kBusyPointer : kWaitPointer;
	const uint32 end = _host.time() + (uint32)time;
	Event e;
	while (!leaving() && (!time || (int32)(_host.time() - end) < 0) && !takeInput(e))
		pass(false);
	waitForRelease();
	return e.type == Event::kKey ? e.key : 0;
}

void MainScreen::animate(int time) {
	_pointer = time ? kBusyPointer : kWaitPointer;
	const uint32 end = _host.time() + (uint32)time;
	Event e;
	while (!leaving() && (!time || (int32)(_host.time() - end) < 0) && !takeInput(e))
		pass(animationsWanted());
	waitForRelease();
}

void MainScreen::fadeOut() {
	if (_screen.isBlack())
		return;
	for (int i = Screen::kFadeSteps; i >= 0 && !leaving(); i--) {
		_screen.showFade(i);
		_host.show(_screen, pointer());
		_host.sleep(14);
	}
	_screen.showFade(0);
}

void MainScreen::fadeIn() {
	for (int i = 0; i <= Screen::kFadeSteps && !leaving(); i++) {
		_screen.showFade(i);
		_host.show(_screen, pointer());
		_host.sleep(14);
	}
	_screen.showPalette();
}

void MainScreen::showPalette() {
	if (_screen.isBlack())
		fadeIn();
	else
		_screen.showPalette();
}

// ---- the whole screen

void MainScreen::drawPart(int picture, int x, int y, int frame) {
	Picture p;
	if (_pictures.load(picture, frame, p))
		_screen.draw(p, x, y);
}

void MainScreen::redraw(int what) {
	if (leaving())
		return;
	if (what == kEverything) {
		fadeOut();
		_room.clear();
		_regions.clear();
		_overlay = TextOverlay();
		_underCommand.clear();
		_compass = 0;
		_screen.clear(Screen::kWhole);
		if (scene().roomHidden)
			_mapPlace.room = -1;
		for (int i = 0; i < Layout::kWindowCount; i++)
			_regions.addWindow(i, window(i));
		const Box &text = window(Layout::kTextWindow);
		_textWindow.setup(text.x1, text.y1, text.x2, text.y2, &_textFont, Screen::kLight, Screen::kBoxColor);
		_textWindow.setMargins(_textFont.xCenter(), _textFont.yCenter());
		_screen.bevel(_layout.textFrame, Screen::kSunken);
		_screen.fill(_layout.textBox, Screen::kBoxColor);
		_screen.bevel(_layout.pictureFrame, Screen::kSunken);

		Box party = _layout.partyFrame, inventory = _layout.inventoryFrame;
		party.x2 = _party->partyRight + 1;
		inventory.x1 = _party->inventoryLeft - 1;
		_screen.bevel(party, Screen::kSunken);
		drawPart(_party->partyPicture, party.x1 + 1, party.y1 + 1);
		_screen.bevel(inventory, Screen::kSunken);
		drawPart(_party->inventoryPicture, inventory.x1 + 1, inventory.y1 + 1);
		_screen.bevel(_layout.arrowsFrame, Screen::kSunken);
		_regions.add(Layout::kArrowsWindow, Region(Region::kPlain, _layout.arrows[0]));
		_regions.add(Layout::kArrowsWindow, Region(Region::kPlain, _layout.arrows[1]));

		Picture compass;
		if (_pictures.load(_layout.compassPicture, 0, compass)) {
			_screen.drawOver(compass, _layout.compassX, _layout.compassY);      // (the VGA one has transparent corners)
			const Box box = {_layout.compassX, _layout.compassY, _layout.compassX + compass.width - 1, _layout.compassY + compass.height - 1};
			_regions.add(Layout::kWholeWindow, Region(Region::kCompass, box));
		}
		for (int i = 0; i < 4; i++)
			_regions.add(Layout::kWholeWindow, Region(Region::kAction, _layout.buttons[i]));
		drawMapButton();
	}
	if (what == kEverything || what == kRoom) {
		drawCompass(_logic->exitDirections());
		if (what == kEverything || _globalVerbsChanged) {
			_regions.remove(Layout::kWholeWindow, Layout::kGlobalVerbs);
			const Box box = {_layout.verbsX, _layout.verbsY, _layout.verbsRight, _verbsEnd - 1};
			_screen.clear(box);
			_verbsEnd = _objectVerbsEnd = drawVerbs(_globalVerbs, _layout.verbsY) + _menuFont.yCenter();
			_globalVerbsChanged = false;
		}
		if (_overlay.state == TextOverlay::kTextShown)
			scene().partyChanged = 1;
		else {
			drawParty(vars().partyCount, true);
			drawInventory();
			scene().partyChanged = 0;
		}
	}
	if (scene().roomHidden)
		drawMap();
	else {
		_room.clear();
		_shownPicture = 0;
		drawRoom();
		_logic->callObject(vars().currentRoom, Phase::Redrawn);
	}
}

void MainScreen::drawMapButton() {
	const Box &b = _layout.buttons[Layout::kMapButton - Layout::kWaitButton];
	drawPart(_layout.mapButtonPicture + (scene().roomHidden ? 1 : 0), b.x1, b.y1);
}

void MainScreen::drawCompass(uint32 directions) {
	for (int i = 0; i < 10; i++) {
		if ((directions ^ _compass) >> i & 1)
			drawPart(_layout.compassPicture + 1 + i, _layout.compassX, _layout.compassY, 1);
	}
	_compass = directions;
}

int MainScreen::drawVerbs(const std::vector<int> &verbs, int y) {
	const int top = y;
	for (size_t i = 0; i < verbs.size(); i++) {
		const std::string name = verbName(verbs[i]);
		_screen.drawText(_menuFont, _layout.verbsX + 1, y + 1, name, 0);
		_screen.drawText(_menuFont, _layout.verbsX, y, name, Screen::kLight);
		y += verbLine();
	}
	const Box box = {_layout.verbsX, top, _layout.verbsRight, y};
	_regions.add(Layout::kWholeWindow, Region(Region::kVerbs, box));
	return y;
}

void MainScreen::highlight(uint32 table) {
	_globalVerbsChanged = true;
	for (;; table += 4) {
		const std::string bytes = _program.bytes(table, 4);
		const int verb = bytes.size() == 4 ? (byte)bytes[0] : 0;
		if (!verb)
			break;
		_globalVerbs.push_back(verb);
	}
}

void MainScreen::clearHighlights() {
	_globalVerbsChanged = true;
	_globalVerbs.clear();
}

// ---- party and inventory

void MainScreen::drawParty(int count, bool always) {
	const bool changed = count != _shownParty;
	_party = &_layout.party[count <= 2 ? 0 : 1];
	_shownParty = vars().partyCount = count;
	if (!changed || !always || !_regions.hasWindow(Layout::kPartyWindow))
		return;
	const Box between = {_party->partyRight + 1, _layout.partyFrame.y1, _party->inventoryLeft - 1, _layout.partyFrame.y2};
	_screen.clear(between);
	Box party = _layout.partyFrame, inventory = _layout.inventoryFrame;
	party.x2 = _party->partyRight + 1;
	inventory.x1 = _party->inventoryLeft - 1;
	_screen.bevel(party, Screen::kSunken);
	drawPart(_party->partyPicture, party.x1 + 1, party.y1 + 1);
	_screen.bevel(inventory, Screen::kSunken);
	drawPart(_party->inventoryPicture, inventory.x1 + 1, inventory.y1 + 1);
	_scroll = 0;
}

namespace {
/** What the player carries, but not what he can't see. */
class Carried : public ObjectVisitor {
public:
	Carried(const World &world, std::vector<PartyMember> &out) : _w(world), _out(out) {}
	bool visit(int obj, int, int) override {
		if (obj != kPlayer) {
			const int icon = _w.icon(obj);
			_out.push_back(PartyMember{icon ? icon : pic(1, 0), obj});
		}
		return false;
	}

private:
	const World &_w;
	std::vector<PartyMember> &_out;
};
}

void MainScreen::drawInventory() {
	if (leaving() || !_regions.hasWindow(Layout::kPartyWindow))
		return;
	const bool canUseMagic = !vars().playingAsDog && !_state.eventPending(29);
	if (canUseMagic) {
		vars().partyList[0].picture = _useMagic ? _layout.magicPressedPicture : _layout.magicPicture;
		vars().partyList[0].object = _useMagic ? kPlayer : 0;
	}
	std::vector<PartyMember> party(vars().partyList, vars().partyList + 5);
	_regions.remove(Layout::kPartyWindow, 1);
	drawThings(party, 0, Layout::kPartyWindow, _layout.partyFrame.x1, _party->partyRight);
	if (_obj)
		highlightThing(Layout::kPartyWindow, _obj);
	_magicRegion = 0;
	if (canUseMagic && !_useMagic)
		_magicRegion = _regions.add(Layout::kPartyWindow, Region(Region::kVerbs, _layout.magicBox));

	World world(_state);
	_things.clear();
	Carried carried(world, _things);
	world.walk(kPlayer, true, carried);
	const int count = (int)_things.size();
	_regions.remove(Layout::kInventoryWindow, 1);
	if (count - _scroll >= 0 && count - _scroll < _party->slots / 2 + 1)
		_scroll = 0;
	drawThings(_things, (size_t)_scroll, Layout::kInventoryWindow, _party->inventoryLeft - 1, _layout.slotsRight);
	if (_obj)
		highlightThing(Layout::kInventoryWindow, _obj);
	drawPart(_layout.arrowPicture + (count <= _party->slots ? 1 : 0), _layout.arrows[0].x1, _layout.arrows[0].y1);
}

void MainScreen::drawThings(const std::vector<PartyMember> &things, size_t first, int window, int x1, int x2) {
	for (int y = _layout.slotsY; y <= _layout.slotsBottom - _layout.iconHeight; y += _layout.iconStepY) {
		// at least one in a row
		for (int x = x1 + _layout.slotsX;;) {
			const PartyMember thing = first < things.size() ? things[first] : PartyMember{0, 0};
			drawPart(thing.picture ? thing.picture : _layout.emptySlotPicture, x, y);
			if (thing.picture) {
				const Box box = {x, y, x + _layout.iconWidth - 1, y + _layout.iconHeight - 1};
				_regions.add(window, Region(Region::kIcon, box, thing.object));
			}
			first++;
			x += _layout.iconStepX;
			if (x > x2 - _layout.iconWidth)
				break;
		}
	}
}

void MainScreen::highlightThing(int window, int object) {
	for (int i = 1; const Region *r = _regions.get(window, i); i++) {
		if (r->type == Region::kIcon && r->id == object) {
			highlightRegion(window, i);
			return;
		}
	}
}

void MainScreen::highlightRegion(int window, int region) {
	if (const Region *r = _regions.get(window, region)) {
		const Box box = {r->box.x1, r->box.y1, r->box.x1 + _layout.iconWidth - 1, r->box.y1 + _layout.iconHeight - 1};
		_screen.recolor(box, Screen::kIconBackground, Screen::kHighlight);
	}
}

// ---- text

void MainScreen::print(const std::string &text) {
	for (size_t i = 0; i < text.size() && !leaving(); i++) {
		if (text[i] == '\v')
			flushText();
		else
			_buffer += text[i];
	}
}

void MainScreen::clearText() {
	const Box &w = window(Layout::kTextWindow);
	const Box box = {w.x1 + 1, w.y1 + _textFont.yCenter(), w.x2 - 1, w.y2 - _textFont.yCenter() - 1};
	_screen.fill(box, Screen::kBoxColor);
}

void MainScreen::flushText() {
	std::string text;
	text.swap(_buffer);
	if (!text.empty() && text[text.size() - 1] == '\n')
		text.resize(text.size() - 1);
	if (text.empty() || !_regions.hasWindow(Layout::kTextWindow))
		return;
	setOverlay(TextOverlay::kInventoryShown);
	setOverlay(TextOverlay::kNoOverlay);
	clearText();

	const Box &w = window(Layout::kTextWindow);
	const int half = _textFont.yCenter();
	int bottom = w.y1 + textHeight(_textFont, text, w.x2 - w.x1);
	_textWindow.setup(w.x1, w.y1, w.x2, w.y2, &_textFont, Screen::kLight, Screen::kBoxColor);
	_textWindow.clearPause();
	if (bottom > _layout.textBottom) {
		const bool tooLong = bottom > _layout.textLimit;
		if (tooLong) {
			for (bottom = bottom + half; bottom > _layout.textLimit;)
				bottom -= _textFont.lineHeight();
		}
		const Box under = {w.x1 - 2, w.y1, w.x2 + 2, _layout.height - 1};
		_overlay.under = _screen.grab(under);
		_screen.clear(under);
		const int t = _layout.longTextTop;
		const Box box = {w.x1, w.y1 + t, w.x2, bottom}, frame = {w.x1 - 1, w.y1 + t - 1, w.x2 + 1, bottom + 1};
		_screen.fill(box, Screen::kBoxColor);
		_screen.bevel(frame, Screen::kSunken);
		_textWindow.setBottom(tooLong ? bottom : bottom + _textFont.lineHeight());
		if (tooLong)
			_textWindow.setPause();
		_textWindow.print(_screen.surface(), text);
		_overlay.text = _screen.grab(under);
		_overlay.state = TextOverlay::kTextShown;
	} else
		_textWindow.print(_screen.surface(), text);
	_screen.touch();
}

/** Height of a text in a window with this width (x2 - x1), with half a line above it and none below. */
int MainScreen::textHeight(const Legend::Font &font, const std::string &text, int width) const {
	Legend::Surface none(1, 1);
	Legend::TextWindow w;
	w.setMargins(font.xCenter(), font.yCenter());
	w.setup(0, 0, width, 0x7000, &font, 0, -1);
	w.print(none, text);
	return w.penOffsetY() + font.lineHeight();
}

void MainScreen::setOverlay(int mode) {
	if (_overlay.state == TextOverlay::kNoOverlay || mode == _overlay.state)
		return;
	if (mode == TextOverlay::kNoOverlay) {
		_overlay = TextOverlay();
		return;
	}
	_screen.draw(mode == TextOverlay::kTextShown ? _overlay.text : _overlay.under, 0, 0);
	_overlay.state = mode;
}

void MainScreen::showWindow(const std::string &text) {
	const Box &d = _layout.dialog;
	const int height = std::min(textHeight(_textFont, text, d.x2 - d.x1), d.y2), top = (d.y1 - height) / 2 + _layout.boxShift;
	showTextBox({d.x1, top, d.x2, top + height}, text);
}

void MainScreen::showMapText(const std::string &text) {
	const int width = _layout.dialog.x2 - _layout.dialog.x1, height = textHeight(_textFont, text, width);
	const int left = (_layout.width - 1 - width) / 2, top = (_layout.height - 1 - height) / 2;
	showTextBox({left, top, left + width, top + height}, text);
}

/** box: of the text; the frame is around it. */
void MainScreen::showTextBox(const Box &box, const std::string &text) {
	const int mx = _layout.boxMarginX, my = _layout.boxMarginY;
	const Box outer = {box.x1 - mx, box.y1 - my, box.x2 + mx, box.y2 + my}, inner = {box.x1 - 1, box.y1 - 1, box.x2 + 1, box.y2 + 1};
	const Picture under = _screen.grab(outer);
	_screen.clear(outer);
	_screen.bevel(outer, Screen::kRaised);
	_screen.bevel(inner, Screen::kInset);
	_screen.fill(box, Screen::kBoxColor);
	Legend::TextWindow w;
	w.setMargins(_textFont.xCenter(), _textFont.yCenter());
	w.setup(box.x1, box.y1, box.x2, box.y2, &_textFont, Screen::kLight, Screen::kBoxColor);
	w.print(_screen.surface(), text);
	_screen.touch();
	const int hidden = _pointerHidden;
	_pointerHidden = 0;
	_pointer = kWaitPointer;
	while (!inputWaiting() && !leaving()) {
		doRegular();
		pass(false);
	}
	waitForInput(0);
	_pointerHidden = hidden;
	_pointer = kBusyPointer;
	_screen.draw(under, 0, 0);
}

// ---- sound

void MainScreen::speak(int voice) {
	_voices.push_back(voice);
}

void MainScreen::speakUntilRead(int voice) {
	if (!_sound.voices || inputWaiting() || !_host.playVoice(voice))
		return;
	while (_host.isVoicePlaying() && !inputWaiting() && !leaving())
		pass(false);
	_host.stopVoice();
	_unseenMove = true;                  // the pointer changes back, which counts as a movement
}

void MainScreen::speakAll() {
	while (!_voices.empty() && !leaving()) {
		const int voice = _voices.front();
		_voices.pop_front();
		_pointer = kBusyPointer;
		speakUntilRead(voice);
		forgetInput();
	}
	_voices.clear();
}

void MainScreen::doRegular() {
	if (_regular)
		_logic->goOn(_regular);
}

void MainScreen::playSound(int id, int how, uint32) {
	if (_sound.sounds)
		_host.playSound(id, how == 0);
}

enum { kFadedVolume = 63, kFadeStep = 2, kFadeStepTime = 25 };

void MainScreen::fadeInSound(int id) {
	playSound(id, 0, 0);
	for (int volume = 3; volume <= kFadedVolume && !leaving(); volume += kFadeStep) {
		setSoundVolume(id, volume);
		for (setTimeout(kFadeStepTime); !isTimeout() && !leaving();)
			pass(false);
	}
}

void MainScreen::fadeOutSound(int id) {
	if (!isSoundPlaying(id))
		return;
	for (int volume = kFadedVolume; volume > 0 && !leaving(); volume -= kFadeStep) {
		setSoundVolume(id, volume);
		for (setTimeout(kFadeStepTime); !isTimeout() && !leaving();)
			pass(false);
	}
	stopSound(id);
}

void MainScreen::playMusic(int tune, uint32) {
	_tune = tune;
	if (_sound.music)
		_host.playMusic(tune);
}

} // namespace DGate
