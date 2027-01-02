/* Conversations: the person at the left, what they say next to them, what the player can say below (original: play_scene? 0x2243A, 0x22318, 0x2242B). */
#include <algorithm>

#include "dgate/mainscreen.h"

namespace DGate {

using namespace Tables;

void MainScreen::conversationStarts(int picture) {
	if (leaving())
		return;
	waitForRelease();
	flushText();                         // it goes with the window
	fadeOut();
	_regions.clear();
	_overlay = TextOverlay();
	_underCommand.clear();
	_screen.clear(Screen::kWhole);
	_talk = decltype(_talk)();
	_talk.shown = true;
	Picture &p = _talk.portrait;
	if (!_pictures.load(picture, 0, p))
		return;
	p.x = _layout.portraitX;
	p.y = _layout.portraitY;
	_talk.box = Box{p.x, p.y, p.x + p.width - 1, p.y + p.height - 1};
	_talk.listTop = p.height + _layout.portraitGapY;
	const Box frame = {p.x - 1, p.y - 1, p.x + p.width, p.y + p.height};
	_screen.bevel(frame, Screen::kSunken);
	if (p.hasPalette)
		_screen.applyPersonPalette(p.palette);
	if (vars().playingAsDog)
		_screen.makeGray();
	drawPortrait();
	_screen.showPalette();
	for (int i = 0; i < kPortraitCount && !_talk.moves; i++) {
		if (kPortraits[i].picture == picture)
			_talk.moves = &kPortraits[i];
	}
	if (_talk.moves && _talk.moves->opening.count) {
		playSequence(_talk.moves->opening);
		keepPortrait();
	}
}

void MainScreen::conversationEnds() {
	closePortrait();
	stopAnimations();
	unloadPictures();
	_talk = decltype(_talk)();
	_screen.showFade(0);
	_screen.clear(Screen::kWhole);
	_pointer = kNormalPointer;
}

void MainScreen::closePortrait() {
	if (_talk.closed)
		return;
	_talk.closed = true;
	finishIdle();
	if (_talk.moves && _talk.moves->closing.count && !leaving()) {
		_pointer = kBusyPointer;
		playSequence(_talk.moves->closing);
	}
}

// ---- the person

void MainScreen::drawPortrait() {
	_screen.draw(_talk.portrait, 0, 0);
}

void MainScreen::keepPortrait() {
	if (!_talk.portrait.empty())
		_talk.portrait = _screen.grab(_talk.box);
}

void MainScreen::startSequence(const Sequence &sequence) {
	unloadPictures();
	loadAnimation(sequence.picture, sequence.count, 0, 0);
	startAnimations();
}

void MainScreen::playSequence(const Sequence &sequence) {
	startSequence(sequence);
	while (!leaving() && updateAnimations(0))
		pass(false);
	unloadPictures();
}

void MainScreen::scheduleIdle() {
	_talk.next = nullptr;
	if (_talk.moves && _talk.moves->idleCount) {
		_talk.due = _host.time() + 1000 + _random.next() % 5000;
		_talk.next = &_talk.moves->idle[_random.next() % _talk.moves->idleCount];
	}
}

/** Now and then somebody who waits blinks or moves. */
void MainScreen::idle() {
	if (!_talk.moving && _talk.next && (int32)(_host.time() - _talk.due) >= 0) {
		drawPortrait();
		startSequence(*_talk.next);
		_talk.moving = true;
	}
	if (_talk.moving && !updateAnimations(0)) {
		unloadPictures();
		_talk.moving = false;
		scheduleIdle();
	}
}

void MainScreen::finishIdle() {
	while (_talk.moving && !leaving() && updateAnimations(0))
		pass(false);
	unloadPictures();
	_talk.moving = false;
}

void MainScreen::changePortrait(int picture, int frame) {
	Picture p;
	if (!_pictures.load(picture, frame, p))
		return;
	p.x += _layout.portraitX;
	p.y += _layout.portraitY;
	_talk.portrait.add(p);
	drawPortrait();
}

void MainScreen::changePalette(int picture) {
	Picture p;
	if (_pictures.load(picture, 0, p) && p.hasPalette)
		_screen.applyPersonPalette(p.palette);
	_screen.showPalette();
}

// ---- what is said

/** Also with the voices switched off. */
bool MainScreen::hasVoice(int voice) { return _host.canPlay(Host::kVoices) && _host.hasVoice(voice); }

/** The box around a text; the frame lies outside of it, but for its upper line. */
void MainScreen::drawTalkBox(const Box &box) {
	const Box frame = {box.x1 - 1, box.y1, box.x2 + 1, box.y2 + 1}, inner = {box.x1, box.y1 + 1, box.x2, box.y2};
	_screen.bevel(frame, Screen::kSunken);
	_screen.fill(inner, Screen::kBoxColor);
}

/** What is between quotation marks is spoken, the rest is told. */
void MainScreen::drawSpeech(const Box &box, const std::string &text) {
	_textWindow.setup(box.x1, box.y1, box.x2, box.y2 + _textFont.lineHeight(), &_textFont, Screen::kSpeech, -1);
	_textWindow.clearPause();
	bool quoted = false;
	std::string part;
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] == '"') {
			if (quoted)
				part += '"';
			_textWindow.print(_screen.surface(), part);
			part.clear();
			quoted = !quoted;
			_textWindow.setColors(quoted ? Screen::kLight : Screen::kSpeech, -1);
			if (!quoted)
				continue;
		}
		part += text[i];
		if (text[i] == ' ') {
			_textWindow.print(_screen.surface(), part);
			part.clear();
		}
	}
	_textWindow.print(_screen.surface(), part);
	_screen.touch();
}

void MainScreen::conversationText(int number, const std::string &text, int voice, Following following) {
	if (leaving())
		return;
	const Box below = {0, _talk.listTop - 1, _layout.width - 1, _layout.height - 1};
	const Box beside = {_talk.portrait.width + _layout.portraitX + 2, _layout.portraitY, _layout.width - 1, _talk.listTop};
	_screen.clear(below);
	_screen.clear(beside);

	const int left = _talk.portrait.width + _layout.portraitGapX, right = _layout.width - 1 - _layout.portraitX;
	const int height = textHeight(_textFont, text, right - left);
	const int width = std::min(Screen::textWidth(_textFont, text, false) + _textFont.advance('M'), right - left);
	const int top = _layout.portraitY + std::max(0, (_talk.portrait.height - height) / 2);
	const Box box = {left, top, left + width, top + height};
	_talk.listTop = std::max(_talk.portrait.height + _layout.portraitGapY, box.y2 + _layout.answerGapY);
	drawTalkBox(box);
	drawSpeech(box, text);
	finishIdle();

	const Talking *talking = nullptr;
	if (voice >= 0 && _sound.voices && !inputWaiting() && _host.playVoice(voice)) {
		_pointerHidden++;
		if (_talk.moves && _talk.moves->talkCount) {
			drawPortrait();
			talking = &_talk.moves->talk[_random.next() % _talk.moves->talkCount];
			for (int i = 0; i < ARRAYSIZE(kStillTexts); i++) {
				if (kStillTexts[i] == number)
					talking = nullptr;
			}
		}
		const Picture before = _talk.portrait;
		if (talking && talking->before.count) {
			playSequence(talking->before);
			keepPortrait();
		}
		if (talking && talking->loop.count)
			startSequence(talking->loop);
		bool closed = false;
		while (_host.isVoicePlaying() && !inputWaiting() && !leaving()) {
			// the mouth is closed during a pause
			if (talking && closed != _host.isVoiceSilent()) {
				closed = !closed;
				if (closed) {
					stopAnimations();
					drawPortrait();
				} else
					startAnimations();
			}
			pass(talking != nullptr && !closed);
		}
		_host.stopVoice();
		forgetInput();
		waitForRelease();
		unloadPictures();
		if (talking) {
			if (talking->after.count)
				playSequence(talking->after);
			_talk.portrait = before;
			drawPortrait();
		}
		_pointerHidden--;
	}
	if (following == kMenu)
		return;
	if (following == Stage::kNothing)
		closePortrait();
	waitForInput(0);
	_pointer = kNormalPointer;
}

void MainScreen::speakLine(int voice) {
	if (!_sound.voices || !_sound.haplo || inputWaiting() || !_host.playVoice(voice))
		return;
	while (_host.isVoicePlaying() && !inputWaiting() && !leaving()) {
		idle();
		pass(false);
	}
	_host.stopVoice();
	forgetInput();
	waitForRelease();
}

// ---- what the player says

void MainScreen::drawLine(const std::string &line, const Box &box, int y, bool selected) {
	_textWindow.setup(box.x1, y - _textFont.yCenter(), box.x2, box.y2 + _textFont.lineHeight(), &_textFont, selected ? Screen::kHighlight : Screen::kLight, -1);
	_textWindow.print(_screen.surface(), line);
	_screen.touch();
}

int MainScreen::chooseLine(const std::vector<std::string> &lines, int selected) {
	if (leaving())
		return -1;
	const int count = (int)lines.size(), left = _layout.portraitX, most = _layout.width - 1 - 2 * _layout.portraitX, margin = _textFont.yCenter();
	std::vector<int> tops(1, _talk.listTop + margin);        // of each line, and the end of the last one
	int width = 0;
	for (int i = 0; i < count; i++) {
		width = std::max(width, std::min(Screen::textWidth(_textFont, lines[(size_t)i], false) + _textFont.advance('M'), most));
		tops.push_back(tops.back() + textHeight(_textFont, lines[(size_t)i], most) - margin);
	}
	const Box below = {0, _talk.listTop - 1, _layout.width - 1, _layout.height - 1};
	const Box box = {left, _talk.listTop, left + width, tops.back()};
	_screen.clear(below);
	drawTalkBox(box);
	for (int i = 0; i < count; i++)
		drawLine(lines[(size_t)i], box, tops[(size_t)i], i == selected);
	_pointer = kNormalPointer;
	scheduleIdle();

	bool chosen = false, moved = true;           // the line under the pointer is selected at once
	while (!chosen && !leaving()) {
		idle();
		int wanted = selected;
		if (_events.empty())
			pass(false);
		else {
			const Event e = _events.front();
			_events.pop_front();
			if (e.type == Event::kKey) {
				if (e.key == kKeyEnter)
					chosen = true;
				else if (e.key == kKeyUp && selected > 0)
					wanted--;
				else if (e.key == kKeyDown && selected < count - 1)
					wanted++;
			} else
				moved = true;
			chosen = chosen || e.type == Event::kPress;
		}
		if (moved && _mouseY >= tops[0] && _mouseY < tops.back()) {
			for (wanted = 0; _mouseY >= tops[(size_t)wanted + 1];)
				wanted++;
		}
		moved = false;
		if (wanted != selected) {
			drawLine(lines[(size_t)selected], box, tops[(size_t)selected], false);
			drawLine(lines[(size_t)wanted], box, tops[(size_t)wanted], true);
			selected = wanted;
		}
	}
	waitForRelease();
	return leaving() ? -1 : selected;
}

} // namespace DGate
