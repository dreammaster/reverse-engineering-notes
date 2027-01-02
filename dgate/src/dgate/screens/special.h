/* A screen of its own that takes the place of the main screen for a while: magic, books, puzzles, maps. Most of them are 320 x 200, as in the VGA version.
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
	enum { kWidth = 320, kHeight = 200, kMaxX = kWidth - 1, kMaxY = kHeight - 1 };

	bool isVga() const { return _vga; }

	/** large: 640 x 480, drawn on the main screen itself (in the VGA version 320 x 200 as all others). */
	explicit SpecialScreen(MainScreen &main, bool large = false);
	/** The main screen fades out, and what is drawn from now on on _screen is seen, black at first. */
	void open(bool leaveRoom = true);
	/** Back to the main screen, which is drawn anew. */
	void close(bool redraw = true);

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
	int mouseX() const { return placeX(_main._mouseX); }
	int mouseY() const { return placeY(_main._mouseY); }
	/** Moves the pointer, as if the player had done it. */
	void moveMouse(int x, int y);
	void showPointer(bool shown) { _main._pointerHidden += shown ? -1 : 1; }
	/** Of the mouse; those that are down now. */
	int buttonsDown() const { return _main._buttons; }
	uint32 time() { return _main._host.time(); }

	void fadeIn();
	void fadeOut();
	/** A film of 320 x 200, until the player interrupts it; frameTime: in ms, sound: starts with this frame. False if interrupted. */
	bool playFilm(const std::string &name, int frameTime, int soundFrame = -1, int sound = 0);
	bool load(int picture, Picture &out, int frame = 0) { return _large ? _main._pictures.load(picture, frame, out) : _main._pictures.loadSmall(picture, frame, out); }
	/** How long a frame of an animation is seen. */
	int delay(const Picture &frame);
	const Legend::Font &font(int number);
	Legend::TextWindow &textWindow(const Box &box, int fontNumber, int color);
	void playSound(int id) { _main.playSound(id, 1, 0); }

	/** Buttons have numbers from 1. */
	void addButton(int x, int y, int width, const std::string &label);
	/** 0 = none that can be clicked. */
	int buttonAt(int x, int y) const;
	const Box &buttonBox(int number) const { return _buttons[(size_t)number - 1].box; }
	/** It goes down until the mouse button is released. */
	void pressButton(int number);
	/** One that isn't can't be clicked; its key still works. */
	void enableButton(int number, bool enabled);
	/** A window with a paper that has a text; waits for the player. penFont: the font used last, the text starts at its margins. color: of the box, -1 = the backdrop. */
	void showText(const Box &box, const Box &paper, const std::string &text, int penFont, int color = -1, int paperFont = 13);

	Logic &logic() { return *_main._logic; }
	const Text &texts() const { return *_main._texts; }
	SavedVars &vars() { return _main.vars(); }
	SceneVars &scene() { return _main.scene(); }
	std::string programText(uint32 address) const { return _main.programText(address); }
	/** A pointer read from the program, as the address that programText() and the others take. */
	uint32 fromProgram(uint32 address) const { return _main._program.fromProgram(address); }

	std::string programBytes(uint32 address, int size) const;
	/** 32 bit numbers; empty if they aren't there. */
	std::vector<int> programNumbers(uint32 address, int count) const;

	MainScreen &_main;

private:
	struct Button {
		Box box;
		std::string label;
		bool enabled;
	};
	int placeX(int x) const { return _large || _vga ? x : x / 2; }
	int placeY(int y) const { return _large || _vga ? y : y * 5 / 12; }
	/** Drawn with the larger sizes of the 640 x 480 screen. */
	bool doubled() const { return _large && !_vga; }

	const bool _large;
	const bool _vga;                     // all screens are 320 x 200
	Screen _small;

protected:
	Screen &_screen;

private:
	std::vector<Button> _buttons;

	std::map<int, Legend::Font> _fonts;
	Legend::TextWindow _text;
	bool _open;
};

} // namespace DGate

#endif
