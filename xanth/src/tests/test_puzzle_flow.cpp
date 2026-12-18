// The three puzzles as the game starts them: the player holds the object and uses it (verb 0x2F), the puzzle runs on its own screen, the player leaves it (Escape, or the
// input ending) and the room's picture is back as it was, with the game's own closing line.
// Environment: XANTH_DATA (game files; skipped without).
#include <cstdio>
#include <cstdlib>
#include <deque>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

static int g_failures = 0;

static void fail(const char *what) {
	printf("FAIL: %s\n", what);
	g_failures++;
}

/** Escape comes now and then (whatever the puzzle asks first - a text to dismiss, a help page - takes the first ones); at the end the input is over. */
struct Script : Xanth::InputSource {
	int waits;
	Xanth::Display *display;
	int hoverInk;                                         // pixels of the name under the pointer that the last wait could show (the fading out before the puzzle may still show it)
	Script() : waits(0), display(NULL), hoverInk(-1) {}
	Xanth::InputEvent next(Xanth::InputEvent::Type otherwise) {
		waits++;
		if (display) {
			Legend::Surface shown;
			display->render(shown);
			hoverInk = 0;
			for (int y = 110; y <= 126; y++)
				for (int x = 51; x <= 314; x++)
					if (shown.get(x, y) != display->screen().get(x, y) && !(x >= display->mouseX() && x < display->mouseX() + 16 && y >= display->mouseY() && y < display->mouseY() + 16))
						hoverInk++;
		}
		Xanth::InputEvent e;
		if (waits > 20000) {
			e.type = Xanth::InputEvent::Quit;
		} else if (waits % 40 == 0) {
			e.type = Xanth::InputEvent::Key;
			e.key = 0x1B;
		} else {
			e.type = otherwise;
		}
		return e;
	}
	virtual Xanth::InputEvent wait() { return next(Xanth::InputEvent::Quit); }
	virtual Xanth::InputEvent wait(unsigned) { return next(Xanth::InputEvent::Timeout); }
};

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_puzzle_flow: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_puzzle_flow: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_puzzle_flow: cannot load the interface pictures and fonts\n");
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
	input.display = &display;

	static const struct {
		int object;
		const char *name;
	} kPuzzles[] = {{289, "pentominoes"}, {290, "sliding blocks"}, {291, "matchsticks"}};
	for (size_t k = 0; k < sizeof(kPuzzles) / sizeof(kPuzzles[0]); k++) {
		const int obj = kPuzzles[k].object;
		if (game.objectName(obj) != kPuzzles[k].name) {
			fail("an object is not the puzzle it should be");
			continue;
		}
		game.object_move(obj, 1, 0);                      // (into the player's hands)
		Legend::Surface before = display.screen();
		input.waits = 0;
		input.hoverInk = -1;
		display.setHoverName("some object under the pointer");
		game.executeCommand(0x2F, obj, 0);
		int diff = 0;
		for (int y = 4; y <= 125; y++)
			for (int x = 51; x <= 314; x++)
				if (before.get(x, y) != display.screen().get(x, y))
					diff++;
		printf("test_puzzle_flow: %s: %d waits, %d pixels of the picture window differ from before\n", kPuzzles[k].name, input.waits, diff);
		if (input.hoverInk != 0)
			fail("the name of an object under the pointer stays on the screen of the puzzle");
		if (input.waits < 1)
			fail("the puzzle did not wait for the player");
		if (input.waits > 20000)
			fail("the puzzle cannot be left");
		if (diff != 0)
			fail("the room's picture is not back after the puzzle");
	}
	printf("test_puzzle_flow: %s\n", g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
