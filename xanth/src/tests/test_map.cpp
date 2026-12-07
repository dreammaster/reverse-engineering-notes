// The map of the rooms: the MAP button and F3 switch the picture window between the room and the map, the map shows the current room with a yellow frame and the rooms
// the player has been to around it, a click on the map walks the way of the click, and the room animations stand still while it is shown.
// Environment: XANTH_DATA (game files; skipped without).
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

static int g_failures = 0;

static void fail(const char *what) {
	printf("FAIL: %s\n", what);
	g_failures++;
}

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_map: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_map: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_map: cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Xanth::Interface ui(game, display);
	ui.setSaveFiles(&gf);
	ui.start();

	const int start = game.state.v.current_room;
	Legend::Surface room = display.screen();
	if (display.mapMode())
		fail("the map is shown at the start");

	// the button switches to the map: the current room's yellow frame is at (183, 65), 26 x 22, and the button says PICT
	ui.click(14, 188);
	if (!display.mapMode())
		fail("the MAP button does not show the map");
	const Legend::Surface &map = display.screen();
	if (map.get(183, 65 - 11) != 0x10 || map.get(183 - 13, 65) != 0x10 || map.get(183 + 12, 65) != 0x10 || map.get(183, 65 + 10) != 0x10)
		fail("the room the player is in has no yellow frame");
	if (memcmp(map.pixels(), room.pixels(), 320 * 200) == 0)
		fail("the screen did not change");
	bool same = true;
	for (int y = 168; y <= 195 && same; y++)
		for (int x = 4; x <= 24; x++)
			if (y >= 182 && map.get(x, y) != room.get(x, y))
				same = false;
	if (same)
		fail("the button still says MAP");

	// the room's animations stand still while the map is shown
	Legend::Surface before = display.screen();
	display.advance(5000);
	if (memcmp(before.pixels(), display.screen().pixels(), 320 * 200) != 0)
		fail("the map changes with the time");

	// where a click goes: the compass directions around the room, up and down on the room itself (the upper left half of its icon is down)
	static const struct {
		int x, y, arrow;
	} kClicks[] = {{183, 30, 0}, {230, 40, 1}, {250, 65, 2}, {223, 105, 3}, {183, 110, 4}, {140, 100, 5}, {100, 65, 6}, {140, 30, 7}, {175, 62, 9}, {195, 70, 8}};
	for (size_t i = 0; i < sizeof(kClicks) / sizeof(kClicks[0]); i++)
		if (display.mapArrowAt(kClicks[i].x, kClicks[i].y) != kClicks[i].arrow) {
			char what[64];
			snprintf(what, sizeof(what), "a click at (%d, %d) is not arrow %d", kClicks[i].x, kClicks[i].y, kClicks[i].arrow);
			fail(what);
		}
	if (display.mapArrowAt(20, 20) != -1)
		fail("a click outside the picture window is on the map");

	// a click on the map walks: the bedroom's one exit leads north-west
	ui.click(143, 25);
	if (game.state.v.current_room == start)
		fail("a click on the map does not walk");
	if (!display.mapMode())
		fail("the map is gone after a step");
	if (display.screen().get(175, 65 - 11) != 0x10)
		fail("the map is not drawn around the new room");
	bool connector = false;
	for (int y = 4; y <= 125; y++)
		for (int x = 51; x <= 314; x++)
			if (display.screen().get(x, y) == 6)
				connector = true;
	if (!connector)
		fail("no way is drawn between the rooms");

	// F3 and the button again: back to the room
	ui.key(0x13D);
	if (display.mapMode())
		fail("F3 does not show the room again");
	ui.key(0x13D);
	if (!display.mapMode())
		fail("F3 does not show the map");
	ui.click(14, 188);
	if (display.mapMode())
		fail("the PICT button does not show the room");
	// the maze (room 0xCD) is drawn cell by cell around the cell the player is in, only the cells that have been visited
	{
		game.state.v.current_room = 0xCD;
		game.state.v.flag_852AA_exit_fn_12 = 4;
		game.state.v.flag_852AC_exit_fn_12 = 4;
		for (int c = 0; c < 9; c++)
			game.exe16(0x84FC, 0x2C7E + c * 2) = c == 4 ? 0x10 : 0;       // (only the cell the player is in)
		display.setMapMode(false);
		display.setMapMode(true);
		int alone = 0;
		for (int y = 4; y <= 125; y++)
			for (int x = 51; x <= 314; x++)
				if (display.screen().get(x, y) == 10)
					alone++;
		for (int c = 0; c < 9; c++)
			game.exe16(0x84FC, 0x2C7E + c * 2) = 0x3FF;                   // (every cell)
		display.setMapMode(false);
		display.setMapMode(true);
		int all = 0;
		for (int y = 4; y <= 125; y++)
			for (int x = 51; x <= 314; x++)
				if (display.screen().get(x, y) == 10)
					all++;
		printf("test_map: maze: %d pixels of the button colour with one cell visited, %d with all\n", alone, all);
		if (display.screen().get(175, 65 - 11) != 0x10)
			fail("the maze cell the player is in has no yellow frame");
		if (all < alone * 4)
			fail("the visited cells of the maze are not drawn");
	}
	printf("test_map: %s\n", g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
