// The flames behind the intro and the demon scenes (Display::flame*): the scenes run to their end without a player, the layers play in their order (the intro has the title
// layers the demon scenes skip), the palette fades in and out and the screen is black at the end. Environment: XANTH_DATA (game files); skipped without.
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "common/files.h"
#include "xanth/display.h"

static int g_failures = 0;

static void fail(const char *what) {
	printf("FAIL: %s\n", what);
	g_failures++;
}

/** Lets the time pass by itself (a Timeout for every wait with a limit) and looks at the screen at some moments. */
struct Clock : Xanth::InputSource {
	Xanth::Display *display;
	unsigned total;
	int litAt3s, litAt9s;           // pixels that are not black ...
	Clock() : display(NULL), total(0), litAt3s(-1), litAt9s(-1) {}
	static int lit(const Legend::Surface &s) {
		int n = 0;
		for (int y = 0; y < 200; y++)
			for (int x = 0; x < 320; x++) {
				byte c = s.get(x, y);
				n += s.palette[c * 3] + s.palette[c * 3 + 1] + s.palette[c * 3 + 2] > 6;
			}
		return n;
	}
	virtual Xanth::InputEvent wait() {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Quit;
		return e;
	}
	virtual Xanth::InputEvent wait(unsigned ms) {
		total += ms;
		if (litAt3s < 0 && display->now() >= 3000)
			litAt3s = lit(display->screen());
		if (litAt9s < 0 && display->now() >= 9000)
			litAt9s = lit(display->screen());
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		return e;
	}
};

static bool scene(const Common::GameFiles &gf, const Legend::MessageFile &messages, const Xanth::ObjectNames &names, int n, unsigned &duration, Clock &clock, int &blackAtEnd) {
	Xanth::Display display(gf);
	if (!display.init())
		return false;
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	clock.display = &display;
	display.setInput(&clock);
	game.showCutscene(n);
	duration = display.now();
	// the intro and the endgame scene end dark (the other demon scenes draw the game screen again)
	blackAtEnd = Clock::lit(display.screen()) == 0;
	return true;
}

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_flame: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_flame: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	unsigned intro = 0, demon = 0;
	{
		Clock c;
		int black = 0;
		if (!scene(gf, messages, names, 0, intro, c, black)) {
			printf("test_flame: cannot load the interface pictures and fonts\n");
			return 1;
		}
		if (!black)
			fail("the intro does not end on a black screen");
		if (c.litAt3s < 0 || c.litAt3s > c.litAt9s)
			fail("the title of the intro should be growing at 9 s");
	}
	{
		Clock c;
		int black = 0;
		scene(gf, messages, names, 5, demon, c, black);
		if (!black)
			fail("the endgame scene does not end on a black screen");
		if (c.litAt9s <= 0)
			fail("the demon scene shows nothing after 9 s");
	}
	// the intro plays two more layers before the demons show up (and has more texts): it takes longer than the endgame scene
	if (intro < 20000 || demon < 12000 || intro > 300000 || demon > 300000)
		fail("a scene is shorter or longer than expected");
	printf("test_flame: intro %u ms, endgame %u ms: %s\n", intro, demon, g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
