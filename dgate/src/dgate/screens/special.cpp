#include "dgate/screens/special.h"

#include "dgate/datafiles.h"

namespace DGate {

SpecialScreen::SpecialScreen(MainScreen &main) : _main(main), _screen(kWidth, kHeight), _open(false) {
}

SpecialScreen::~SpecialScreen() {
	_main._front = &_main._screen;
}

void SpecialScreen::open() {
	logic().callObject(vars().currentRoom, Phase::HideRoom);
	_main.stopAnimations();
	_main.unloadPictures();
	waitForRelease();
	_main.fadeOut();
	Picture backdrop;
	if (load(_main._layout.backdropPicture, backdrop))
		_screen.setBackdrop(backdrop);
	_screen.showFade(0);
	_main._front = &_screen;
	_main._pointer = MainScreen::kNormalPointer;
	_open = true;
}

void SpecialScreen::close() {
	if (!_open)
		return;
	_open = false;
	fadeOut();
	_main._screen.showFade(0);
	_main._front = &_main._screen;
	_main._unseenMove = true;
	if (leaving())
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
	event.x = smallX(event.x);
	event.y = smallY(event.y);
	return true;
}

void SpecialScreen::waitForInput() {
	const int pointer = _main._pointer;
	_main.waitForInput(0);
	_main._pointer = pointer;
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

int SpecialScreen::delay(const Picture &frame) {
	return 50 * frame.delayBase + (frame.delayRandom ? _main._random.next() % (50 * frame.delayRandom + 1) : 0);
}

const Legend::Font &SpecialScreen::font(int number) {
	const auto it = _fonts.find(number);
	if (it != _fonts.end())
		return it->second;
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

} // namespace DGate
