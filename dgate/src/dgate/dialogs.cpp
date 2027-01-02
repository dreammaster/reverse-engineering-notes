/* Boxes over the main screen: options, help, the score, quitting, the end of the game, undo (original: 0x130B9, 0x199A0 - 0x1A1C0, 0x1B742 - 0x1C040,
 * 0x1E082); and for now what milestones 6 and 7 will show instead. */
#include "dgate/mainscreen.h"
#include "dgate/screens/board.h"
#include "dgate/screens/book.h"
#include "dgate/screens/clock.h"
#include "dgate/screens/focus.h"
#include "dgate/screens/cutscene.h"
#include "dgate/screens/flight.h"
#include "dgate/screens/landing.h"
#include "dgate/screens/magic.h"
#include "dgate/screens/pipe.h"
#include "dgate/screens/video.h"

#include <algorithm>
#include <cstdlib>

namespace DGate {

/** Texts in the program. */
enum : uint32 {
	kYes = 0x80455, kNo = 0x80459, kStartOver = 0x809A9, kRestoreIt = 0x809B4, kUndoIt = 0x809BC, kQuitIt = 0x809C1, kHelpTitle = 0x809CE,
	kOptionHelp = 0x80C58, kOptionSave = 0x80C5D, kOptionRestore = 0x80C62, kOptionRestart = 0x80C6A, kOptionSound = 0x80C72, kOptionScore = 0x80C7E,
	kOptionQuit = 0x80C8B, kOptionCancel = 0x80C90, kRestartQuestion = 0x80C98, kToggleOn = 0x80CA1, kToggleOff = 0x80CA4,
	kMusicButton = 0x80CA8, kSoundButton = 0x80CAE, kVoiceButton = 0x80CB4, kHaploButton = 0x80CBA, kOkButton = 0x80CC0, kCancelButton = 0x8001B,
	kScoreText = 0x80CC3, kQuitQuestion = 0x8110C, kClickText = 0x809C6,
	kHelpAdventure = 0x84792, kHelpTutorial = 0x847AE, kHelpKeys = 0x847C0, kHelpHints = 0x847D4, kHelpEnough = 0x847E3
};
/** Messages. */
enum : uint32 {
	kCantUndo = 0xF0010001, kFirstHelpPage = 0xF0020008, kFirstKeysPage = 0xF002000A, kFirstHintsPage = 0xF002000E, kLastHelpPage = 0xF0020013,
	kGameOver = 0xF0040020
};

// ---- a box with buttons

Picture MainScreen::openBox(const Box &box) {
	const Picture under = _screen.grab(box);
	const Box inner = {box.x1 + 1, box.y1 + 1, box.x2 - 1, box.y2 - 1};
	_screen.clear(box);
	_screen.bevel(box, Screen::kRaised);
	_screen.bevel(inner, Screen::kRaised);
	_screen.touch();
	return under;
}

void MainScreen::drawButton(const Box &box, const std::string &label) {
	const bool left = !label.empty() && label[0] == '~';
	const std::string text = left ? label.substr(1) : label;
	_screen.bevel(box, Screen::kButton);
	const int x = left ? box.x1 + _menuFont.advance('M') : box.x1 + (box.width() - Screen::textWidth(_menuFont, text, false)) / 2;
	_screen.drawText(_menuFont, x, box.y1 + (box.height() - _menuFont.lineHeight()) / 2 + _layout.buttonTextDrop, text, 0);
	_screen.touch();
}

void MainScreen::pressButton(const Box &box) {
	enum { kDownColor = 4 };
	const Picture before = _screen.grab(box);
	_screen.draw(before, 1, 1, box);
	_screen.frame(box, kDownColor);
	if (_layout.width == 320) {
		// the light edge, which has moved inwards, is gone
		_screen.fill({box.x1 + 1, box.y1 + 1, box.x2 - 1, box.y1 + 1}, Screen::kPlain);
		_screen.fill({box.x1 + 1, box.y1 + 1, box.x1 + 1, box.y2 - 1}, Screen::kPlain);
	}
	_screen.touch();
	const uint32 end = _host.time() + 50;
	while ((_buttons || (int32)(_host.time() - end) < 0) && !leaving())
		pass(false);
	_screen.draw(before, 0, 0);
	// The original doesn't draw the edge anew completely
	const Box corner = {box.x1, box.y2, box.x1, box.y2}, next = {box.x1 + 1, box.y2 - 1, box.x1 + 1, box.y2 - 1};
	_screen.fill(corner, kDownColor);
	_screen.fill(next, Screen::kPlain);
}

int MainScreen::choose(const std::string &title, const std::vector<std::string> &labels) {
	std::vector<std::string> buttons(labels);
	const Layout::ChoiceBox &c = _layout.choice;
	int width = c.minWidth;
	for (size_t i = 0; i < buttons.size(); i++) {
		if (!buttons[i].empty() && buttons[i][0] >= 'a' && buttons[i][0] <= 'z')
			buttons[i][0] -= 32;
		width = std::max(width, Screen::textWidth(_menuFont, buttons[i], false) + c.labelPad);
	}
	const int titleWidth = title.empty() ? 0 : Screen::textWidth(_menuFont, title, true), count = (int)buttons.size(), step = _layout.buttonStep;
	const int boxWidth = std::max(width, titleWidth) + c.boxPad, boxHeight = (titleWidth ? c.titleHeight : c.height) + step * count;
	const int x = (_layout.width - boxWidth) / 2, y = (c.centerHeight - boxHeight) / 2;
	const Box box = {x, y, x + boxWidth, y + boxHeight};
	const Picture under = openBox(box);
	if (titleWidth)
		_screen.drawText(_menuFont, x + (boxWidth - titleWidth) / 2, y + 4, title, Screen::kLight, 0);
	std::vector<Box> places;
	for (int i = 0; i < count; i++) {
		const int left = x + (boxWidth - width) / 2, top = y + (titleWidth ? c.titleTop : c.top) + step * i;
		const Box place = {left, top, left + width - 1, top + _layout.buttonHeight - 1};
		places.push_back(place);
		drawButton(place, buttons[(size_t)i]);
	}
	const int oldPointer = _pointer;
	_pointer = kNormalPointer;
	int chosen = 0;
	while (!chosen && !leaving()) {
		Event e;
		if (!takeInput(e)) {
			pass(false);
			continue;
		}
		for (int i = 0; i < count && !chosen; i++) {
			if (e.type == Event::kPress ? places[(size_t)i].contains(e.x, e.y) : e.key < 256 && toupper(e.key) == (byte)buttons[(size_t)i][0])
				chosen = i + 1;
		}
		if (e.type == Event::kKey && e.key == kKeyEscape)
			chosen = count;
	}
	if (chosen)
		pressButton(places[(size_t)chosen - 1]);
	_pointer = oldPointer;
	_screen.draw(under, 0, 0);
	return chosen;
}

bool MainScreen::confirm(const std::string &question) {
	return choose(question, {programText(kYes), programText(kNo)}) == 1;
}

// ---- options

void MainScreen::askToQuit() {
	if (confirm(programText(kQuitQuestion)))
		ask(kQuit);
}

void MainScreen::options() {
	switch (choose("", {programText(kOptionHelp), programText(kOptionSave), programText(kOptionRestore), programText(kOptionRestart), programText(kOptionSound),
			programText(kOptionScore), programText(kOptionQuit), programText(kOptionCancel)})) {
	case 1:
		help();
		break;
	case 2:
		save();
		break;
	case 3:
		restore();
		break;
	case 4:
		if (confirm(programText(kRestartQuestion)))
			ask(kRestart);
		break;
	case 5:
		soundOptions();
		break;
	case 6:
		showScore();
		break;
	case 7:
		askToQuit();
		break;
	default:
		break;
	}
}

void MainScreen::showScore() {
	const Box &box = _layout.scoreWindow;
	const Picture under = openBox(box);
	Legend::TextWindow w;
	w.setMargins(_textFont.xCenter(), _textFont.yCenter());
	w.setup(box.x1, box.y1, box.x2, box.y2, &_textFont, Screen::kLight, -1);
	w.print(_screen.surface(), _texts->fill(programText(kScoreText), {TextArg(vars().score)}));
	waitForInput(0);
	_pointer = kNormalPointer;
	_screen.draw(under, 0, 0);
}

/** 0 .. 10 */
static int volumeSteps(int volume) {
	return (volume * 10 + 64) / 127;
}

void MainScreen::drawVolume() {
	const Layout::OptionsWindow &o = _layout.options;
	const int steps = volumeSteps(_sound.volume), middle = o.volume.x1 + 1 + steps * o.volumeStep;
	const Box on = {o.volume.x1 + 1, o.volume.y1 + 2, middle, o.volume.y2 - 2}, off = {middle + (_layout.width == 320 ? 1 : 0), on.y1, o.volume.x2 - 1, on.y2};
	_screen.fill(on, _sound.music && steps > 1 ? 0x42 : 0x2D);
	_screen.fill(off, 0);
	_screen.touch();
}

void MainScreen::drawToggle(int which, bool on) {
	const Layout::OptionsWindow &o = _layout.options;
	const int y = o.buttons[which].y1;
	drawPart(o.togglePicture + (on ? 0 : 1), o.toggleX, y);
	const Box box = {o.toggleTextX, y + 1, o.toggleRight, y + 1 + _menuFont.lineHeight()};
	_screen.clear(box);
	_screen.drawText(_menuFont, o.toggleTextX, y + 1, programText(on ? kToggleOn : kToggleOff), Screen::kLight, 0);
	_screen.touch();
}

void MainScreen::useSoundSettings() {
	_host.setMusicVolume(_sound.volume);
	_host.playMusic(_sound.music ? _tune : -1);
	if (!_sound.sounds)
		_host.stopSound(-1);
	if (!_sound.voices)
		_host.stopVoice();
}

void MainScreen::soundOptions() {
	enum { kMusicToggle, kSoundToggle, kVoiceToggle, kHaploToggle, kOk, kCancel, kButtons, kNoButton = -1 };
	static const char kKeys[] = "MSVHOC";
	const Layout::OptionsWindow &o = _layout.options;
	const std::string labels[kButtons] = {programText(kMusicButton), programText(kSoundButton), programText(kVoiceButton), programText(kHaploButton),
		programText(kOkButton), programText(kCancelButton)};
	const SoundSettings before = _sound;
	const Picture under = openBox(o.window);
	for (int i = 0; i < kButtons; i++)
		drawButton(o.buttons[i], labels[i]);
	const Box &v = o.volume;
	const Box outer = {v.x1 - 2, v.y1 - 2, v.x2 + 2, v.y2 + 2}, inner = {v.x1 - 1, v.y1 - 1, v.x2 + 1, v.y2 + 1}, inside = {v.x1 + 1, v.y1 + 1, v.x2 - 1, v.y2 - 1};
	_screen.bevel(outer, Screen::kInset);
	_screen.bevel(inner, Screen::kInset);
	_screen.frame(v, Screen::kLight);
	_screen.fill(inside, 0);
	for (int i = 1; i <= 10; i++) {
		const int x = v.x1 + 1 + i * o.volumeStep;
		_screen.line(x, inside.y1, x, inside.y1, Screen::kLight);
		_screen.line(x, inside.y2, x, inside.y2, Screen::kLight);
	}
	drawVolume();
	drawToggle(kMusicToggle, _sound.music);
	drawToggle(kSoundToggle, _sound.sounds);
	drawToggle(kVoiceToggle, _sound.voices);
	drawToggle(kHaploToggle, _sound.voices && _sound.haplo);
	_pointer = kNormalPointer;
	int button = kNoButton;
	while (button != kOk && button != kCancel && !leaving()) {
		Event e;
		if (!takeInput(e)) {
			pass(false);
			continue;
		}
		button = kNoButton;
		int steps = volumeSteps(_sound.volume);
		if (e.type == Event::kKey) {
			for (int i = 0; i < kButtons; i++) {
				if (e.key < 256 && toupper(e.key) == kKeys[i])
					button = i;
			}
			if (e.key == kKeyEnter)
				button = kOk;
			else if (e.key == kKeyEscape)
				button = kCancel;
			else if (e.key == kKeyLeft)
				steps = steps > 1 ? steps - 1 : steps;
			else if (e.key == kKeyRight)
				steps = std::min(10, steps + 1);
		} else {
			for (int i = 0; i < kButtons; i++) {
				if (o.buttons[i].contains(e.x, e.y))
					button = i;
			}
			if (v.contains(e.x, e.y) && e.x >= v.x1 + 6)
				steps = std::min(10, (e.x - v.x1 - 6) / o.volumeStep + 1);
		}
		if (steps != volumeSteps(_sound.volume)) {
			_sound.volume = steps * 127 / 10;
			_host.setMusicVolume(_sound.volume);
			drawVolume();
		}
		if (button == kNoButton)
			continue;
		pressButton(o.buttons[button]);
		switch (button) {
		case kMusicToggle:
			_sound.music = !_sound.music && _host.canPlay(Host::kMusic);
			drawVolume();
			drawToggle(kMusicToggle, _sound.music);
			break;
		case kSoundToggle:
			_sound.sounds = !_sound.sounds && _host.canPlay(Host::kSounds);
			drawToggle(kSoundToggle, _sound.sounds);
			break;
		case kVoiceToggle:
		case kHaploToggle:
			if (!_host.canPlay(Host::kVoices))
				break;
			if (button == kVoiceToggle)
				_sound.voices = !_sound.voices;
			else if (!_sound.voices)
				_sound.voices = _sound.haplo = true;
			else
				_sound.haplo = !_sound.haplo;
			drawToggle(kVoiceToggle, _sound.voices);
			drawToggle(kHaploToggle, _sound.voices && _sound.haplo);
			break;
		default:
			break;
		}
		if (button <= kSoundToggle || button == kVoiceToggle)
			useSoundSettings();
	}
	if (button == kCancel) {
		_sound = before;
		useSoundSettings();
	}
	_screen.draw(under, 0, 0);
}

// ---- help

void MainScreen::showHelpPage(const std::string &page) {
	int numbers[3];
	size_t at = 0;
	for (int i = 0; i < 3; i++) {
		numbers[i] = atoi(page.c_str() + at);
		at = page.find(',', at);
		if (at == std::string::npos)
			return;
		at++;
	}
	if (inputWaiting())
		return;
	const std::string text = page.substr(std::min(page.size(), at + 1));
	// The numbers are for 320 x 200
	int x1 = _pictures.toScreenX(numbers[0]), y1 = _pictures.toScreenY(numbers[1]), width = _pictures.toScreenX(numbers[2]);
	width = std::min(width, Screen::textWidth(_helpFont, text, false) + 2 * _helpFont.xCenter());
	const int height = textHeight(_helpFont, text, width) + 1, right = _layout.width - 1, bottom = _layout.height - 1;
	if (x1 <= 0)
		x1 = x1 ? right + x1 - width : (right - width) / 2;
	if (y1 <= 0)
		y1 = y1 ? bottom + y1 - height : (bottom - height) / 2;
	const Box box = {x1, y1, x1 + width, y1 + height}, outer = {x1 - 2, y1 - 2, box.x2 + 2, box.y2 + 2}, inner = {x1 - 1, y1 - 1, box.x2 + 1, box.y2 + 1};
	const Picture under = _screen.grab(outer);
	_screen.fill(outer, Screen::kPlain);
	_screen.bevel(outer, Screen::kButton);
	_screen.bevel(inner, Screen::kButton);
	Legend::TextWindow w;
	w.setMargins(_helpFont.xCenter(), _helpFont.yCenter());
	w.setup(box.x1, box.y1, box.x2, box.y2 + _helpFont.lineHeight(), &_helpFont, 0, -1);
	w.print(_screen.surface(), text);
	_screen.touch();
	const uint32 end = _host.time() + 1500 + 50 * (uint32)text.size();
	Event e;
	while (!leaving() && (int32)(_host.time() - end) < 0 && !takeInput(e))
		pass(false);
	waitForRelease();
	if (e.type == Event::kKey && e.key == kKeyEscape)
		_events.push_front(e);               // it ends what follows, too
	_screen.draw(under, 0, 0);
}

void MainScreen::help() {
	enum { kAdventure = 1, kTutorialGame, kKeys, kHints, kEnough };
	for (int chosen = 0; chosen != kEnough && !leaving();) {
		chosen = choose(programText(kHelpTitle), {programText(kHelpAdventure), programText(kHelpTutorial), programText(kHelpKeys), programText(kHelpHints),
			programText(kHelpEnough)});
		uint32 first = 0, end = 0;
		if (chosen == kAdventure) {
			first = kFirstHelpPage;
			end = kFirstKeysPage;
		} else if (chosen == kKeys) {
			first = kFirstKeysPage;
			end = kFirstHintsPage;
		} else if (chosen == kHints) {
			first = kFirstHintsPage;
			end = kLastHelpPage + 1;
		} else if (chosen == kTutorialGame)
			ask(kTutorial);
		for (uint32 page = first; page < end && !leaving(); page++)
			showHelpPage(_texts->message(page));
	}
}

// ---- the tutorial: lines of "milliseconds what x y button"; after a line with a text the text itself follows

void MainScreen::startTutorial() {
	Common::Bytes data;
	if (!_files.load("DGATE000.HLP", data) || data.empty()) {
		ask(kTutorialOver);
		return;
	}
	_canUndo = false;
	_tutorial.script.assign((const char *)&data[0], data.size());
	_tutorial.next = 0;
	_tutorial.last = _host.time();
	_tutorial.now = _tutorial.due = 0;
	_tutorial.active = true;
}

void MainScreen::tutorialGoesOn() {
	enum { kMouse = 2, kClicked = 4, kMoved = 8, kText = 0x4000, kEnd = 0x8000 };
	const uint32 passed = _host.time() - _tutorial.last;
	_tutorial.last += passed;
	_tutorial.now += passed > 250 ? 50 : passed;
	if ((int32)(_tutorial.now - _tutorial.due) <= 0 || !_events.empty())
		return;
	const std::string &script = _tutorial.script;
	auto line = [&]() {
		const size_t end = std::min(script.find('\n', _tutorial.next), script.size());
		std::string text = script.substr(_tutorial.next, end - _tutorial.next);
		_tutorial.next = std::min(end + 1, script.size());
		while (!text.empty() && (text[text.size() - 1] == '\r' || text[text.size() - 1] == ' '))
			text.resize(text.size() - 1);
		return text;
	};
	const std::string text = line();
	char *p = nullptr;
	const uint32 wait = (uint32)strtoul(text.c_str(), &p, 10), what = text.empty() ? (uint32)kEnd : (uint32)strtoul(p, &p, 16);
	const int x = (int)strtol(p, &p, 10), y = (int)strtol(p, &p, 10);
	_tutorial.due = _tutorial.now + wait;
	if (what & (kMouse | kClicked | kMoved)) {
		_mouseX = x;
		_mouseY = y;
		_host.movePointer(x, y);
		_screen.touch();
		_events.push_back(Event(Event::kMove, x, y));
		if (what & kClicked) {
			const std::string click = programText(kClickText);
			const int width = Screen::textWidth(_textFont, click, true), height = _textFont.lineHeight();
			const int left = x + width + 10 < _layout.width - 1 ? x + 5 : x - width - 2;
			const int top = y < 6 ? y + 2 : y + height < _layout.height - 1 ? y - 4 : y - height;
			const Box box = {left, top, left + width, top + height};
			const Picture under = _screen.grab(box);
			_screen.drawText(_textFont, left, top, click, Screen::kLight, 0);
			_host.show(_screen, pointer());
			_host.sleep(350);
			_screen.draw(under, 0, 0);
			_events.push_back(Event(Event::kPress, x, y, Event::kLeft));
			_events.push_back(Event(Event::kRelease, x, y, Event::kLeft));
		}
	} else if (what == kText) {
		const std::string page = line();
		// What the player does counts again while there is a text
		const Tutorial kept = _tutorial;
		_tutorial.active = false;
		showHelpPage(page);
		if (!_events.empty() && _events.front().type == Event::kKey) {
			_events.clear();
			ask(kTutorialOver);
		} else {
			_tutorial = kept;
			_tutorial.last = _host.time();
		}
	} else if (what == kEnd) {
		_tutorial.active = false;
		ask(kTutorialOver);
	}
}

// ---- undo, the end

void MainScreen::turnStarts() {
	_beforeTurn = _state;
	_canUndo = true;
}

void MainScreen::undo() {
	if (_canUndo) {
		_wanted = _beforeTurn;
		ask(kUndo);
	} else
		print(_texts->message(kCantUndo));
}

void MainScreen::gameOver() {
	_host.stopSound(-1);
	while (!leaving()) {
		switch (choose(_texts->message(kGameOver), {programText(kStartOver), programText(kRestoreIt), programText(kUndoIt), programText(kQuitIt)})) {
		case 1:
			ask(kRestart);
			break;
		case 2:
			restore();
			break;
		case 3:
			undo();
			break;
		default:
			VideoScreen(*this).showCredits(true);
			ask(kQuit);
			break;
		}
	}
}

// Special screens
int MainScreen::readBook(int book, int page) { return BookScreen(*this).run(book, page); }
int MainScreen::chooseSpell() { return MagicScreen(*this).run(); }
int MainScreen::choosePlace(int realm, uint32 how, int start) { return LandingScreen(*this).run(realm, (int)how, start); }
void MainScreen::playCutscene(uint32 parts, int count, uint32 sounds) { CutsceneScreen(*this).run(parts, count, sounds); }
int MainScreen::pipePuzzle() { return PipeScreen(*this).run(); }
int MainScreen::clockPuzzle() { return ClockScreen(*this).run(); }
int MainScreen::boardPuzzle() { return BoardScreen(*this).run(); }
int MainScreen::focusPuzzle(int place) { return FocusScreen(*this).run(place); }
void MainScreen::shipLeaves(int realm) { FlightScreen(*this).run(realm); }
void MainScreen::nexusVideo() { VideoScreen(*this).playFlight(); }
void MainScreen::playIntro() { VideoScreen(*this).playIntro(); }
/** Whether the gate to the Labyrinth is open. */
int MainScreen::gatewayVideo() { return vars().cityWardDispelled || World(_state).hasAttr(Obj::LabyrinthGate, kAttrOpen); }
void MainScreen::ending() { VideoScreen(*this).playEnding(); }

} // namespace DGate
