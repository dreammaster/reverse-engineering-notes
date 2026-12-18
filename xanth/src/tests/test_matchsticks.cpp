// The matchsticks puzzle (Game::sub_3130B = sub_69FF7 of the original): the first figure is solved with the mouse, the fourth with the keys; the buttons, the messages and the
// result (how many figures are solved) are checked. With XANTH_SHOTS=<folder> the screens are written there as ppm files (marks in the script).
// Environment: XANTH_DATA (game files; skipped without).
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

static int g_failures = 0;

static void fail(const char *what) {
	printf("FAIL: %s\n", what);
	g_failures++;
}

struct Script : Xanth::InputSource {
	struct Item {
		Xanth::InputEvent e;
		std::string shot;
	};
	std::deque<Item> items;
	Xanth::Display *display;
	std::string folder;
	int undoInk[2];                                   // the dark pixels of the Undo button at ms_first (nothing to undo: greyed out) and at ms_moved1 (the label as it is)

	Script() : display(NULL) { undoInk[0] = undoInk[1] = 0; }
	int ink() const {
		int n = 0;
		for (int y = 170; y <= 180; y++)
			for (int x = 269; x <= 309; x++)
				if (display->screen().get(x, y) < 8)
					n++;
		return n;
	}

	void add(Xanth::InputEvent::Type type, int x, int y, int key) {
		Item i;
		i.e.type = type;
		i.e.x = x;
		i.e.y = y;
		i.e.key = key;
		items.push_back(i);
	}
	void click(int x, int y) { add(Xanth::InputEvent::Click, x, y, 0); }
	void move(int x, int y) { add(Xanth::InputEvent::Move, x, y, 0); }
	void key(int k) { add(Xanth::InputEvent::Key, 0, 0, k); }
	void timeout() { add(Xanth::InputEvent::Timeout, 0, 0, 0); }
	void shot(const char *name) {
		Item i;
		i.shot = name;
		items.push_back(i);
	}
	Xanth::InputEvent next(Xanth::InputEvent::Type otherwise) {
		while (!items.empty() && !items.front().shot.empty()) {
			if (display && items.front().shot == "ms_first")
				undoInk[0] = ink();
			if (display && items.front().shot == "ms_moved1")
				undoInk[1] = ink();
			if (!folder.empty() && display)
				display->screen().savePpm(folder + "/" + items.front().shot + ".ppm");
			items.pop_front();
		}
		if (!items.empty()) {
			Xanth::InputEvent e = items.front().e;
			items.pop_front();
			return e;
		}
		Xanth::InputEvent e;
		e.type = otherwise;
		return e;
	}
	virtual Xanth::InputEvent wait() { return next(Xanth::InputEvent::Quit); }
	virtual Xanth::InputEvent wait(unsigned) { return next(Xanth::InputEvent::Timeout); }
};

// where to click on the match at (x, y) of the board (the figures are centred, see below)
static void clickMatch(Script &s, int x, int y) {
	if (y & 1)
		s.click(x * 34 + 5 + 1, (y / 2) * 29 + 10 + 16);
	else
		s.click(x * 34 + 5 + 4 + 10, (y / 2) * 29 + 10 + 1);
}

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_matchsticks: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_matchsticks: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_matchsticks: cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Xanth::Interface ui(game, display);
	ui.setSaveFiles(&gf);
	ui.start();
	Script input;
	input.display = &display;
	if (const char *f = getenv("XANTH_SHOTS"))
		input.folder = f;
	display.setInput(&input);

	const int kDone[2] = {290, 188}, kHelp[2] = {290, 124}, kPrev[2] = {290, 140}, kNext[2] = {290, 156}, kUndo[2] = {290, 172};
	const unsigned char *solved = &game.dseg8(0x327C);

	// 1. the first screen, and Done at once: nothing is solved
	input.shot("ms_first");
	input.click(kDone[0], kDone[1]);
	int result = game.sub_3130B(1);
	printf("test_matchsticks: nothing solved: result %d\n", result);
	if (result != 0)
		fail("the result is not 0 before anything is solved");

	// 2. the first figure (8 matches, 2 moves; centred it sits at x + 2, y + 4): the match at (2, 6) goes to (5, 7) and the one at (3, 7) to (4, 8)
	input.shot("ms_level1");
	clickMatch(input, 2, 6);
	input.shot("ms_held");
	clickMatch(input, 5, 7);
	input.shot("ms_moved1");
	clickMatch(input, 5, 7);                          // (it has been moved: it cannot be picked up again)
	input.shot("ms_again");
	clickMatch(input, 3, 7);
	clickMatch(input, 4, 8);
	input.shot("ms_done1");
	input.timeout();                                  // (the pause after the right answer)
	input.shot("ms_level2");
	input.key('d');
	result = game.sub_3130B(1);
	printf("test_matchsticks: the Undo label: %d dark pixels greyed out, %d once there is a move to undo\n", input.undoInk[0], input.undoInk[1]);
	if (input.undoInk[0] == 0 || input.undoInk[0] * 3 > input.undoInk[1] * 2)
		fail("the label of the Undo button is not greyed out (dithered) before a move is made");
	printf("test_matchsticks: first figure solved: result %d, flag %d\n", result, solved[0]);
	if (result != 1 || solved[0] != 1)
		fail("the first figure is not solved after the right moves");

	// 3. the next visit goes to the first figure not solved (the second one, 10 matches, 3 moves): Undo, Help, Next, Prev and a wrong answer
	input.shot("ms_visit2");
	input.key('h');
	input.shot("ms_help");
	input.click(130, 183);                            // (the Ok button of the help page)
	input.shot("ms_helped");
	input.key('u');                                   // (nothing to undo)
	input.key('n');
	input.shot("ms_next");
	input.key('p');
	input.key('p');                                   // (Prev from the first figure stays on it)
	input.shot("ms_prev");
	input.key('n');                                   // (the second figure again: its 10 matches stand at x + 1.., y + 4)
	input.shot("ms_back");
	input.key('d');
	result = game.sub_3130B(1);
	if (result != 1)
		fail("the result changed without a solution");

	// 4. the keys: the fourth figure (10 matches, 2 moves, centred at x + 2, y + 4): Tab picks the first match (2, 8); Up, Up, Right take it to (3, 6); Enter puts it down; Tab
	// eight times leads to the match at (5, 5), which goes to (4, 7); a click on the figure's own match shows "There's already a match there"
	input.key('n');
	input.key('n');
	input.key('n');
	input.shot("ms_level4");
	input.key(9);
	input.key(0x148);
	input.key(0x148);
	input.key(0x14D);
	input.shot("ms_keys");
	input.key(0x0D);
	input.shot("ms_keys1");
	input.key('u');                                   // (undo: the match is back where it was)
	input.shot("ms_undone");
	for (int i = 0; i < 10; i++)                      // (the selection stays at the match that was moved: ten matches, ten Tabs lead back to the first)
		input.key(9);
	input.key(0x148);
	input.key(0x148);
	input.key(0x14D);
	input.key(0x0D);
	for (int i = 0; i < 8; i++)
		input.key(9);
	input.shot("ms_tab");
	input.key(0x14B);
	input.key(0x150);
	input.key(0x150);
	input.shot("ms_keys2");
	input.key(0x0D);
	input.shot("ms_done4");
	input.timeout();
	input.key(27);
	result = game.sub_3130B(0);
	printf("test_matchsticks: fourth figure with the keys: result %d, flags %d %d %d %d\n", result, solved[0], solved[1], solved[2], solved[3]);
	if (result != 2 || solved[3] != 1)
		fail("the fourth figure is not solved with the keys");

	// 5. a wrong answer: the third figure (7 matches, 4 moves) with four matches moved to useless places; the figure comes back
	input.key('n');
	input.key('n');                                   // (the third figure)
	input.shot("ms_level3");
	input.key(9);
	input.key(0x0D);                                  // (a match put down where it was: no move)
	input.shot("ms_nomove");
	input.key(9);
	input.key(0x150);
	input.key(0x0D);
	input.key(9);
	input.key(0x148);
	input.key(0x0D);
	input.key(9);
	input.key(0x148);
	input.key(0x0D);
	input.shot("ms_three");
	input.key(9);
	input.key(0x148);
	input.key(0x0D);
	input.shot("ms_wrong");
	input.timeout();
	input.shot("ms_retry");
	input.key(27);
	result = game.sub_3130B(0);
	if (result != 2)
		fail("the result changed without a solution (2)");

	if (!input.items.empty() && input.items.front().shot.empty())
		fail("the script was not used up");
	printf("test_matchsticks: %s\n", g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
