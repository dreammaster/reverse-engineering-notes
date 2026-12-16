// The Help menu of the original: the button dialog, the pages of text, and the tutorials (recordings of a game that are replayed through the interface).
// Environment: XANTH_DATA (game files; skipped without).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

static int g_failures = 0;

static void fail(const char *what, const char *detail = "") {
	printf("FAIL: %s %s\n", what, detail);
	g_failures++;
}

/** Lets the time pass by itself; the events queued come first (what the player does). */
struct Script : Xanth::InputSource {
	std::deque<Xanth::InputEvent> events;
	unsigned waits = 0;
	void key(int k) {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Key;
		e.key = k;
		events.push_back(e);
	}
	void click(int x, int y) {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Click;
		e.x = x;
		e.y = y;
		events.push_back(e);
	}
	virtual Xanth::InputEvent wait() {
		waits++;
		if (!events.empty()) {
			Xanth::InputEvent e = events.front();
			events.pop_front();
			return e;
		}
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Quit;
		return e;
	}
	virtual Xanth::InputEvent wait(unsigned) {
		waits++;
		if (!events.empty()) {
			Xanth::InputEvent e = events.front();
			events.pop_front();
			return e;
		}
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		return e;
	}
};

/** Time passes while a dialog waits (as a frontend's clock does); what the screen shows is compared with the screen when the dialog first waited. */
struct Passing : Xanth::InputSource {
	Xanth::Display *display = nullptr;
	Legend::Surface first;
	bool changed = false, seen = false;
	int rounds = 0;
	virtual Xanth::InputEvent wait() {
		Xanth::InputEvent e;
		if (!seen) {
			first = display->screen();
			seen = true;
		} else if (memcmp(first.pixels(), display->screen().pixels(), 320 * 200))
			changed = true;
		if (++rounds > 12) {
			e.type = Xanth::InputEvent::Key;
			e.key = 27;
			return e;
		}
		display->advance(700);                           // (the rain of the first room moves every few hundred milliseconds)
		e.type = Xanth::InputEvent::Move;
		e.x = 5;
		e.y = 5;
		return e;
	}
};

/** Looks at the screen and the pointer when the dialog first waits for the player, then lets Escape end it. */
struct Looking : Xanth::InputSource {
	Xanth::Display *display = nullptr;
	Legend::Surface screen;
	Xanth::Display::Cursor cursor = Xanth::Display::Arrow;
	virtual Xanth::InputEvent wait() {
		screen = display->screen();
		cursor = display->cursor();
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Key;
		e.key = 27;
		return e;
	}
};

/** Mouse moves come back at once, as a frontend's do while the player moves the pointer; then the time passes by itself. */
struct Moving : Xanth::InputSource {
	Xanth::Display *display = nullptr;
	int moves = 0;
	unsigned first = 0, after = 0;
	virtual Xanth::InputEvent wait() {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Quit;
		return e;
	}
	virtual Xanth::InputEvent wait(unsigned) {
		Xanth::InputEvent e;
		if (moves == 0)
			first = display->now();
		if (++moves <= 50) {
			after = display->now();
			e.type = Xanth::InputEvent::Move;
			e.x = moves;
			e.y = 5;
		} else {
			e.type = Xanth::InputEvent::Timeout;
		}
		return e;
	}
};

/** A frontend that is busy with a mouse that is shaken: the clock goes on as it should, the audio device is given a third of what it needs. */
struct Starved : Xanth::InputSource {
	Xanth::Display *display = nullptr;
	unsigned pulled = 0;
	int waits = 0;
	virtual Xanth::InputEvent wait() {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Quit;
		return e;
	}
	virtual Xanth::InputEvent wait(unsigned) {
		int16_t pcm[294];
		display->advance(20);
		display->mixAudio(pcm, 294);
		pulled += 294;
		Xanth::InputEvent e;
		e.type = ++waits > 2000 ? Xanth::InputEvent::Quit : Xanth::InputEvent::Move;
		return e;
	}
};

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_help: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_help: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_help: cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Xanth::Interface ui(game, display);
	ui.setSaveFiles(&gf);
	ui.start();
	Script input;
	display.setInput(&input);

	// a page of text stays for 50 ms a character and 1.5 s, and changes the screen only while it is there
	{
		std::string page = messages.string(0xF0010008);
		size_t at = page.find(", ", page.find(", ", page.find(", ") + 2) + 2);        // (the text after the third comma and its blank)
		size_t length = page.size() - (at + 2);
		Legend::Surface before = display.screen(), during;
		unsigned t0 = display.now();
		display.helpPage(page);
		unsigned took = display.now() - t0;
		printf("test_help: a page of %u characters stayed %u ms\n", (unsigned)length, took);
		if (took != (length + 30) * 50)
			fail("the page does not stay for 50 ms a character and 1.5 s");
		if (memcmp(before.pixels(), display.screen().pixels(), 320 * 200) != 0)
			fail("the screen is not as before the page");
		// Escape ends it at once and is told
		input.key(27);
		t0 = display.now();
		if (display.helpPage(page) != 27)
			fail("Escape does not end the page");
		if (display.now() != t0)
			fail("the page did not end at once");
	}

	// the room behind a dialog stands still (the rain of the first room is not drawn over the menu)
	{
		Passing p;
		p.display = &display;
		display.setInput(&p);
		std::vector<std::string> labels(2, "Ok");
		display.buttonDialog("Quit?", labels);
		if (!p.seen || p.rounds < 12)
			fail("the dialog test did not run");
		if (p.changed)
			fail("the room is animated behind a dialog");
		Legend::Surface open = display.screen();
		p = Passing();
		p.display = &display;
		const std::vector<std::string> menu(3, "Item");
		display.popupMenu(menu);
		if (p.changed)
			fail("the room is animated behind the menu");
		bool moved = false;                              // (a loop of frames can come round to the same picture: look at every step)
		for (int i = 0; i < 20 && !moved; i++) {
			display.advance(130);
			moved = memcmp(open.pixels(), display.screen().pixels(), 320 * 200) != 0;
		}
		if (!moved)
			fail("the room is not animated again once the dialog has gone");
		display.setInput(&input);
	}

	// the room stands still whenever the game waits inside an action, not only behind dialogs: the letter of Pia is a picture shown until a click, and the rain is not drawn over it
	{
		ui.command(68, 36, 0);                           // take the envelope
		ui.command(44, 36, 0);                           // open it
		Passing p;
		p.display = &display;
		display.setInput(&p);
		ui.command(19, 37, 0);                           // look at the letter
		display.setInput(&input);
		if (!p.seen || p.rounds < 12)
			fail("the letter test did not run");
		if (p.changed)
			fail("the room is animated over the letter shown until a click");
	}

	// a sequence played by a handler (the lightning at the window of the first room) is drawn relative to the corner of the picture window, not of the screen
	{
		display.beginCommand();
		Legend::Surface before = display.screen();
		game.sub_29F77(0x21E, 1, 0);            // (the first frame of the lightning: a picture 44 x 42 at 14,4 of the window)
		int minX = 999, minY = 999, maxX = -1, maxY = -1;
		for (int y = 0; y < 200; y++)
			for (int x = 0; x < 320; x++)
				if (before.get(x, y) != display.screen().get(x, y)) {
					minX = x < minX ? x : minX;
					minY = y < minY ? y : minY;
					maxX = x > maxX ? x : maxX;
					maxY = y > maxY ? y : maxY;
				}
		if (maxX < 0)
			fail("the lightning frame draws nothing");
		else if (minX < 51 + 14 || minY < 4 + 4 || maxX >= 51 + 14 + 44 || maxY >= 4 + 4 + 42)
			fail("the lightning is not drawn relative to the picture window");
		game.sub_29F77(0x21E, 1, 0);            // (the delta is exclusive-ored: twice takes it away again)
	}

	// the speech bubble of a conversation holds the whole line: a text of two lines keeps its first (the bubble is as high as its text needs, it does not scroll)
	{
		display.conversationBegin(0x5A03);
		display.conversationLine("Hello there, Dug Smith, it is I, Ed, calling you about a computer game that I want to tell you all about.", false, 0xFFFF);
		int groups = 0;
		bool inText = false;
		for (int y = 4; y < 150; y++) {
			bool row = false;
			for (int x = 150; x < 319 && !row; x++)
				row = display.screen().get(x, y) == 15;
			if (row && !inText)
				groups++;
			inText = row;
		}
		if (groups != 2)
			fail("a line of the speech bubble is scrolled away (two lines of text are written)", std::to_string(groups).c_str());
		display.conversationEnd();
	}

	// a recording of the speech is not shortened by mouse moves: they take no time, the clock does (the line went on 20 ms for every move, so it stopped after its first sentence)
	{
		display.enableMusic(true);
		if (display.voiceAvailable()) {
			Moving moving;
			moving.display = &display;
			display.setInput(&moving);
			game.state.v.voice_on = 1;
			display.conversationBegin(0x5A03);
			display.conversationLine("Hey.", false, 3);
			display.conversationEnd();
			display.setInput(&input);
			if (moving.moves <= 50)
				fail("the recording did not wait for the time");
			if (moving.after != moving.first)
				fail("mouse moves make the time of a recording pass");
		}
		display.enableMusic(false);
	}

	// with an audio device the recording is over when the device has had all of it, however late that is (the clock ran on and cut it off: the speech stopped way before its end)
	{
		display.enableMusic(true);
		if (display.voiceAvailable()) {
			Starved starved;
			starved.display = &display;
			display.setInput(&starved);
			game.state.v.voice_on = 1;
			display.conversationBegin(0x5A03);
			display.conversationLine("Hey.", false, 3);
			display.conversationEnd();
			display.setInput(&input);
			if (starved.pulled < 80000)
				fail("the recording ended before the audio device had it all", std::to_string(starved.pulled).c_str());
		}
		display.enableMusic(false);
	}

	// what lies in the icebox is drawn while it is open and taken out of the picture when it is taken (the picture's callback says "open" and the object has to be inside as well)
	{
		game.go_to_room(64);
		ui.command(44, 73, 0);                           // open the icebox
		Legend::Surface open = display.screen();
		ui.command(68, 75, 0);                           // take the sandwich
		bool changed = false;
		for (int y = 60; y < 100 && !changed; y++)
			for (int x = 170; x < 225; x++)
				if (open.get(x, y) != display.screen().get(x, y))
					changed = true;
		if (!changed)
			fail("the sandwich is still in the picture of the icebox after it is taken");
	}

	// the F7 key switches the animations of the room off and on again
	{
		bool moved = false;
		Legend::Surface before = display.screen();
		ui.key(0x141);
		if (display.animations())
			fail("F7 does not switch the animations off");
		Legend::Surface off = display.screen();
		for (int i = 0; i < 20; i++)
			display.advance(130);
		if (memcmp(off.pixels(), display.screen().pixels(), 320 * 200) != 0)
			fail("the room is animated with the animations switched off");
		ui.key(0x141);
		if (!display.animations())
			fail("F7 does not switch the animations on again");
		off = display.screen();
		for (int i = 0; i < 20 && !moved; i++) {
			display.advance(130);
			moved = memcmp(off.pixels(), display.screen().pixels(), 320 * 200) != 0;
		}
		if (!moved)
			fail("the room is not animated after F7 switched the animations on");
		(void)before;
	}

	// Status/Score of the disc menu: the menu has gone when the score box comes, and the pointer is the tick while the box waits for a click
	{
		Legend::Surface room = display.screen();
		Looking look;
		look.display = &display;
		Script clicks;
		struct Chain : Xanth::InputSource {
			Script *menu;
			Looking *box;
			bool chosen = false;
			virtual Xanth::InputEvent wait() { return chosen ? box->wait() : (chosen = true, menu->wait()); }
		} chain;
		chain.menu = &clicks;
		chain.box = &look;
		clicks.click(160, 31 + 4 + 16 * 5 + 5);          // Status/Score
		display.setInput(&chain);
		ui.key(0x13C);
		display.setInput(&input);
		if (look.cursor != Xanth::Display::Tick)
			fail("the score box does not show the tick pointer");
		if (display.cursor() != Xanth::Display::Arrow)
			fail("the arrow pointer does not come back after the score box");
		bool menuLeft = false;
		for (int x = 120; x < 200 && !menuLeft; x++)
			for (int y = 80; y < 164; y++)                   // (below the score box)
				if (look.screen.get(x, y) != room.get(x, y))
					menuLeft = true;
		if (menuLeft)
			fail("the disc menu is still on the screen under the score box");
	}

	// the pointer follows the original: the tick while only the player can go on, the hourglass while the clock does, the hourglass in a turn and the arrow after it
	{
		Looking look;
		look.display = &display;
		display.setInput(&look);
		display.waitTicksOrClick(0);
		if (look.cursor != Xanth::Display::Tick)
			fail("a wait for a click does not show the tick");
		display.waitTicksOrClick(500);
		if (look.cursor != Xanth::Display::Hourglass)
			fail("a wait for the clock does not show the hourglass");
		display.setInput(&input);
		ui.command(80, 0, 0);                           // WAIT
		if (display.cursor() != Xanth::Display::Arrow)
			fail("the arrow does not come back after a turn");
	}

	// a note read in the first room: three lines, the last with a line break after it. The window grows over the inventory to hold all of them (the first line is not scrolled away),
	// and a click on it takes it away again, with the inventory back
	{
		display.beginCommand();
		display.printText("Ed 383\nPia 385\nWeather 936\n");
		if (!display.textGrown())
			fail("a text of three lines does not grow the window");
		bool thirdLine = false;                          // (something is drawn in the third row of the window: nothing has been scrolled up out of it)
		for (int y = 148; y < 155; y++)
			for (int x = 52; x < 100; x++)
				if (display.screen().get(x, y) != 23)
					thirdLine = true;
		if (!thirdLine)
			fail("the note has scrolled up in the window: its first line is lost");
		ui.click(200, 170);
		if (display.textGrown())
			fail("a click below the grown text does not close it");
	}

	// the button dialog: Escape = the last button, a click on a button = its number
	{
		std::vector<std::string> labels;
		for (int i = 0; i < 7; i++)
			labels.push_back("~Button " + std::to_string(i));
		input.key(27);
		if (display.buttonDialog("Help", labels) != 7)
			fail("Escape does not choose the last button");
		input.click(160, 32 + 18 + 16 * 3 + 5);
		if (display.buttonDialog("Help", labels) != 4)
			fail("a click on the fourth button does not choose it");
		input.click(5, 5);
		input.click(160, 32 + 18 + 5);
		if (display.buttonDialog("Help", labels) != 1)
			fail("a click beside the buttons ends the dialog");
	}

	// the help menu: the pages of "What is an adventure game?" go by with a key each (Escape on the first leaves the help), the last button leaves
	{
		input.click(160, 32 + 18 + 5);                   // What is an adventure game?
		input.key(13);
		input.key(13);
		input.click(160, 32 + 18 + 16 * 6 + 5);          // Ok. I've had enough help.
		unsigned left = (unsigned)input.events.size();
		ui.help();
		if (left == 0 || !input.events.empty())
			fail("the menu did not take what the player did");
	}

	// a tutorial plays through the interface (the game goes back to its start for it) and gives the player's game back
	if (gf.exists("XANTH_02.HLP")) {
		input.events.clear();
		Common::Bytes before, after;
		game.state.save(before);
		unsigned t0 = display.now();
		ui.tutorial("XANTH_02.HLP");
		unsigned took = display.now() - t0;
		game.state.save(after);
		printf("test_help: the movement tutorial took %u ms\n", took);
		if (took < 5000 || took > 120000)
			fail("the tutorial takes an unexpected time");
		if (before != after)
			fail("the game of the player is not back after the tutorial");

		// Escape ends it: "Help aborted..." and the game is back
		input.events.clear();
		input.key(27);
		t0 = display.now();
		ui.tutorial("XANTH_02.HLP");
		unsigned aborted = display.now() - t0;
		printf("test_help: the aborted tutorial took %u ms\n", aborted);
		game.state.save(after);
		if (aborted >= took / 2)
			fail("Escape does not end the tutorial");
		if (before != after)
			fail("the game is not back after an aborted tutorial");
	}

	// the keys: H is the help, F5 and F6 are the Save and Restore dialogs
	{
		input.events.clear();
		input.key(27);
		ui.key('h');
		if (!input.events.empty())
			fail("H does not open the help menu");
		Common::Bytes kept, now;
		gf.setSaveFolder(".");
		remove("XANTH000.SAV");
		input.key('T');
		input.key('e');
		input.key('s');
		input.key('t');
		input.key(13);
		ui.key(0x13F);                                // (F5: the Save dialog, a name and Enter)
		game.state.save(kept);
		game.state.v.score = 77;
		input.key(13);
		ui.key(0x140);                                // (F6: the Restore dialog, the only game listed and Enter)
		game.state.save(now);
		if (kept != now)
			fail("F6 does not bring back the game saved with F5");
		if (!gf.exists("XANTH000.SAV") && !gf.loadSaved("XANTH000.SAV", kept))
			fail("F5 does not write XANTH000.SAV");
		remove("XANTH000.SAV");
	}
	printf("test_help: %s\n", g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
