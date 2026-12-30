/* A screen of its own that takes the place of the main screen for a while: magic, books, puzzles, maps. All of them are 320 x 200, as in the VGA version.
 *
 * A subclass has run(), which calls open(), draws, loops until it is done or leaving(), and calls close(). */
#ifndef DGATE_SCREENS_SPECIAL_H
#define DGATE_SCREENS_SPECIAL_H

#include <map>

#include "dgate/mainscreen.h"

namespace DGate {

class SpecialScreen {
public:
	virtual ~SpecialScreen();

protected:
	enum { kWidth = 320, kHeight = 200 };

	explicit SpecialScreen(MainScreen &main);
	/** The main screen fades out, and what is drawn from now on on _screen is seen, black at first. */
	void open();
	/** Back to the main screen, which is drawn anew. */
	void close();

	bool leaving() const { return _main.leaving(); }
	/** Lets some time pass. */
	void pass() { _main.pass(false); }
	/** The same, at least until that time. */
	void waitUntil(uint32 time);
	/** The next thing the player has done, with a position on this screen; lets time pass if there isn't any. */
	bool next(Event &event);
	/** A key or button has been pressed that nothing has taken yet. */
	bool isInterrupted() const { return _main.inputWaiting(); }
	void forgetInput() { _main.forgetInput(); }
	void waitForRelease() { _main.waitForRelease(); }
	/** Waits for a key or a click. */
	void waitForInput();
	void setBusy(bool busy) { _main._pointer = busy ? MainScreen::kBusyPointer : MainScreen::kNormalPointer; }
	int mouseX() const { return smallX(_main._mouseX); }
	int mouseY() const { return smallY(_main._mouseY); }
	uint32 time() { return _main._host.time(); }

	void fadeIn();
	void fadeOut();
	bool load(int picture, Picture &out, int frame = 0) { return _main._pictures.loadSmall(picture, frame, out); }
	/** How long a frame of an animation is seen. */
	int delay(const Picture &frame);
	const Legend::Font &font(int number);
	Legend::TextWindow &textWindow(const Box &box, int fontNumber, int color);
	void playSound(int id) { _main.playSound(id, 1, 0); }

	Logic &logic() { return *_main._logic; }
	const Text &texts() const { return *_main._texts; }
	SavedVars &vars() { return _main.vars(); }
	std::string programText(uint32 address) const { return _main.programText(address); }

	MainScreen &_main;
	Screen _screen;

private:
	static int smallX(int x) { return x / 2; }
	static int smallY(int y) { return y * 5 / 12; }

	std::map<int, Legend::Font> _fonts;
	Legend::TextWindow _text;
	bool _open;
};

} // namespace DGate

#endif
