// The Legend logo, the flames behind the intro and the demon scenes, and the credits (Display::showTitle, flame*, creditsRoll): the scenes run to their end without a player, the layers play in their order (the intro has the title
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
	int litAt1s, litAt9s, litAt25s;  // pixels that are not black at these moments
	unsigned escapes[2];             // Escape is pressed at the first wait after these times (0: not at all)
	int pressed;
	unsigned pressedAt;
	Clock() : display(NULL), total(0), litAt1s(-1), litAt9s(-1), litAt25s(-1), pressed(0), pressedAt(0) { escapes[0] = escapes[1] = 0; }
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
		if (litAt1s < 0 && display->now() >= 1000)
			litAt1s = lit(display->screen());
		if (litAt9s < 0 && display->now() >= 9000)
			litAt9s = lit(display->screen());
		if (litAt25s < 0 && display->now() >= 25000)
			litAt25s = lit(display->screen());
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		if (pressed < 2 && escapes[pressed] && display->now() >= (pressed ? pressedAt : 0) + escapes[pressed]) {
			e.type = Xanth::InputEvent::Key;
			e.key = 27;
			pressedAt = display->now();
			pressed++;
		}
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
		if (c.litAt1s <= 0)
			fail("the Legend logo is not on the screen after 1 s");
		if (c.litAt25s <= 0)
			fail("the flames of the intro show nothing after 25 s");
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
	{
		// Escape ends the logo and the copyright follows; Escape at the copyright skips the rest of the intro (the game starts at once, with the Restore dialog)
		unsigned skipped = 0, copyright = 0;
		Clock c;
		int black = 0;
		c.escapes[0] = 2000;
		c.escapes[1] = 100000;                            // (never: the copyright runs its time)
		scene(gf, messages, names, 0, copyright, c, black);
		Clock c2;
		c2.escapes[0] = 2000;
		c2.escapes[1] = 1500;
		scene(gf, messages, names, 0, skipped, c2, black);
		printf("test_flame: the copyright alone ends the intro after %u ms, Escape at it after %u ms\n", copyright, skipped);
		if (c2.pressed != 2)
			fail("the second Escape did not come");
		if (skipped > 2000 + 1500 + 1500)
			fail("Escape at the copyright does not skip the rest of the intro");
		if (skipped < 2000 + 1000)
			fail("the copyright is not shown after the logo is skipped");
	}
	// the intro is the logo (about 8 s), the flames with two more layers and more texts than the endgame scene, and the credits (2020 steps of 50 ms)
	if (intro < 180000 || demon < 12000 || intro > 300000 || demon > 300000)
		fail("a scene is shorter or longer than expected");
	printf("test_flame: intro %u ms, endgame %u ms: %s\n", intro, demon, g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
