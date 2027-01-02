#include "dgate/screens/special.h"

#include <algorithm>

#include "dgate/datafiles.h"
#include "legend/flic.h"

namespace DGate {

SpecialScreen::SpecialScreen(MainScreen &main, bool large) : _main(main), _large(large), _vga(main._layout.width == kWidth), _small(kWidth, kHeight), _screen(large ? main._screen : _small), _open(false) {
}

SpecialScreen::~SpecialScreen() {
	_main._front = &_main._screen;
}

void SpecialScreen::open(bool leaveRoom) {
	if (leaveRoom)
		logic().callObject(vars().currentRoom, Phase::HideRoom);
	_main.stopAnimations();
	_main.unloadPictures();
	waitForRelease();
	_main.fadeOut();
	Picture backdrop;
	if (!_large && load(_main._layout.backdropPicture, backdrop))
		_screen.setBackdrop(backdrop);
	_screen.showFade(0);
	_main._front = &_screen;
	_main._pointer = MainScreen::kNormalPointer;
	_open = true;
}

void SpecialScreen::close(bool redraw) {
	if (!_open)
		return;
	_open = false;
	fadeOut();
	_main._screen.showFade(0);
	_main._front = &_main._screen;
	if (!_large && !_vga)
		_main._host.movePointer(_main._mouseX = mouseX() * 2, _main._mouseY = mouseY() * 12 / 5);
	_main._unseenMove = true;
	if (leaving() || !redraw)
		return;
	_main.redraw(Stage::kEverything);
}

void SpecialScreen::waitUntil(uint32 end) {
	while (!leaving() && (int32)(time() - end) < 0)
		pass();
}

bool SpecialScreen::next(Event &event) {
	if (_main._events.empty()) {
		pass();
		return false;
	}
	event = _main._events.front();
	_main._events.pop_front();
	event.x = placeX(event.x);
	event.y = placeY(event.y);
	return true;
}

void SpecialScreen::waitForInput() {
	const int pointer = _main._pointer;
	_main.waitForInput(0);
	_main._pointer = pointer;
}

void SpecialScreen::moveMouse(int x, int y) {
	_main._mouseX = std::min(_large || _vga ? x : x * 2, _main._layout.width - 1);
	_main._mouseY = std::min(_large || _vga ? y : (y * 12 + 4) / 5, _main._layout.height - 1);
	_main._host.movePointer(_main._mouseX, _main._mouseY);
	_main._unseenMove = false;
}

void SpecialScreen::fadeIn() {
	for (int i = 0; i <= Screen::kFadeSteps && !leaving(); i++) {
		_screen.showFade(i);
		_main._host.show(_screen, _main.pointer());
		_main._host.sleep(14);
	}
	_screen.showPalette();
}

void SpecialScreen::fadeOut() {
	for (int i = Screen::kFadeSteps; i >= 0 && !leaving() && !_screen.isBlack(); i--) {
		_screen.showFade(i);
		_main._host.show(_screen, _main.pointer());
		_main._host.sleep(14);
	}
	_screen.showFade(0);
}

bool SpecialScreen::playFilm(const std::string &name, int frameTime, int soundFrame, int sound) {
	Common::Bytes data;
	Legend::FlicPlayer player;
	if (!_main._files.load(name, data) || !player.load(data) || player.width() != kWidth || player.height() != kHeight)
		return true;
	for (int frame = 1; !leaving(); frame++) {
		const uint32 end = time() + (uint32)frameTime;
		if (!player.nextFrame())
			break;
		memcpy(_screen.palette(), player.palette(), 768);
		memcpy(_screen.surface().pixels(), player.pixels(), kWidth * kHeight);
		_screen.showPalette();
		_screen.touch();
		if (frame == soundFrame)
			playSound(sound);
		do {
			if (isInterrupted())
				return false;
			pass();
		} while (!leaving() && (int32)(time() - end) < 0);
	}
	return true;
}

int SpecialScreen::delay(const Picture &frame) {
	return 50 * frame.delayBase + _main._random.next() % (50 * frame.delayRandom + 1);
}

const Legend::Font &SpecialScreen::font(int number) {
	const auto it = _fonts.find(number);
	if (it != _fonts.end())
		return it->second;
	if (_large && number == 1)
		return _main._menuFont;
	if (_large && number == 13)
		return _main._helpFont;
	Common::Bytes data;
	Legend::Font &f = _fonts[number];
	if (_main._files.load(dataFileName(number, "FNT"), data))
		f.load(data);
	return f;
}

Legend::TextWindow &SpecialScreen::textWindow(const Box &box, int fontNumber, int color) {
	_text.setup(box.x1, box.y1, box.x2, box.y2, &font(fontNumber), color, -1);
	return _text;
}

// ---- buttons and texts

enum { kButtonFont = 1, kPaper = 13, kDown = 4 };

void SpecialScreen::addButton(int x, int y, int width, const std::string &label) {
	const Button b = {{x, y, x + width - 1, y + (doubled() ? 26 : 11)}, label, true};
	_buttons.push_back(b);
	_screen.bevel(b.box, Screen::kButton);
	enableButton((int)_buttons.size(), true);
}

int SpecialScreen::buttonAt(int x, int y) const {
	for (size_t i = 0; i < _buttons.size(); i++) {
		if (_buttons[i].enabled && _buttons[i].box.contains(x, y))
			return (int)i + 1;
	}
	return 0;
}

void SpecialScreen::enableButton(int number, bool enabled) {
	enum { kDisabledColor = 13 };
	Button &b = _buttons[(size_t)number - 1];
	b.enabled = enabled;
	const Legend::Font &f = font(kButtonFont);
	if (enabled)
		_screen.drawText(f, b.box.x1 + (b.box.width() - Screen::textWidth(f, b.label, false)) / 2, b.box.y1 + 2, b.label, 0);
	else
		_screen.recolor(b.box, 0, kDisabledColor);
	_screen.touch();
}

void SpecialScreen::pressButton(int number) {
	const Box &box = _buttons[(size_t)number - 1].box;
	const Picture before = _screen.grab(box);
	const Box inside = {box.x1 + 1, box.y1 + 1, box.x2 - 2, box.y2 - 2};
	_screen.draw(_screen.grab(inside), 1, 1);
	_screen.frame(box, kDown);
	waitUntil(time() + 50);
	waitForRelease();
	_screen.draw(before, 0, 0);
	// The original doesn't draw the edge anew completely
	const Box corner = {box.x1, box.y2, box.x1, box.y2}, next = {box.x1 + 1, box.y2 - 1, box.x1 + 1, box.y2 - 1};
	_screen.fill(corner, kDown);
	if (doubled())
		_screen.fill(next, Screen::kPlain);
}

void SpecialScreen::showText(const Box &box, const Box &paper, const std::string &text, int penFont, int color, int paperFont) {
	const Box second = {box.x1 + 1, box.y1 + 1, box.x2 - 1, box.y2 - 1};
	const Picture under = _screen.grab(box);
	if (color < 0)
		_screen.clear(box);
	else
		_screen.fill(box, (byte)color);
	_screen.bevel(box, Screen::kRaised);
	_screen.bevel(second, Screen::kRaised);
	_screen.fill(paper, kPaper);
	Legend::TextWindow &window = textWindow(paper, paperFont, 0);
	window.setMargins(font(paperFont).xCenter(), font(paperFont).yCenter());
	window.setPen(font(penFont).xCenter(), font(penFont).yCenter());
	window.print(_screen.surface(), text);
	_screen.touch();
	waitForInput();
	_screen.draw(under, 0, 0);
}

std::string SpecialScreen::programBytes(uint32 address, int size) const {
	return _main._program.bytes(address, (uint32)size);
}

std::vector<int> SpecialScreen::programNumbers(uint32 address, int count) const {
	const std::string bytes = programBytes(address, count * 4);
	std::vector<int> out;
	for (size_t i = 0; i + 4 <= bytes.size(); i += 4)
		out.push_back((int)((uint32)(byte)bytes[i] | (uint32)(byte)bytes[i + 1] << 8 | (uint32)(byte)bytes[i + 2] << 16 | (uint32)(byte)bytes[i + 3] << 24));
	return out;
}

} // namespace DGate
