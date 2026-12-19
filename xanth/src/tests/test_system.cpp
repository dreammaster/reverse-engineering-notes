// What the game asks of the system around it: the game-over dialog (Start over / Restore / Undo / Quit, which comes again until one of them has been done), the Quit
// command's confirmation, and keeping and bringing back the game (write_game_state / read_game_state).
// Environment: XANTH_DATA (game files; skipped without).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"
#include "xanth/logic/logic.h"

static int g_failures = 0;

static void fail(const char *what) {
	printf("FAIL: %s\n", what);
	g_failures++;
}

struct Script : Xanth::InputSource {
	std::deque<Xanth::InputEvent> events;
	int waits = 0;
	unsigned lastMs = 0;                            // the time of the timed wait that is being answered (0 = a wait for a click)
	const Legend::Surface *watch = nullptr;         // when set: whether the screen's palette is black at a wait is noted in `dark`
	bool dark = false;
	std::function<void()> onWait;                   // called at every wait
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
	Xanth::InputEvent next(Xanth::InputEvent::Type otherwise) {
		waits++;
		if (onWait)
			onWait();
		if (watch) {
			bool any = false;
			for (int i = 0; i < 768; i++)
				any = any || watch->palette[i];
			dark = dark || !any;
		}
		if (!events.empty()) {
			Xanth::InputEvent e = events.front();
			events.pop_front();
			return e;
		}
		Xanth::InputEvent e;
		e.type = otherwise;
		return e;
	}
	virtual Xanth::InputEvent wait() { lastMs = 0; return next(Xanth::InputEvent::Quit); }
	virtual Xanth::InputEvent wait(unsigned ms) { lastMs = ms; return next(Xanth::InputEvent::Timeout); }
};

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_system: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_system: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_system: cannot load the interface pictures and fonts\n");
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
	gf.setSaveFolder(".");                                 // (the saved games of the test are files in the current folder)
	remove("XANTH000.SAV");

	// the buttons of the game-over dialog, from the top: Start over, Restore, Undo, Quit
	const int kX = 160, kStart = 79, kRestore = 95, kUndo = 111, kQuit = 127;

	// save the game (the Save dialog: a name and Enter), change it, bring it back (the Restore dialog: Enter takes the game listed)
	input.key('A');
	input.key(13);
	game.write_game_state(2);
	game.state.v.score = 123;
	input.key(13);
	if (game.read_game_state(2) == 0 || game.state.v.score == 123)
		fail("the game saved with write_game_state does not come back");

	// the start of play: with a saved game "Restore?" is asked; No begins the game, Yes and the Restore dialog bring the saved game back
	game.state.v.score = 99;
	{   // (a skipped intro leaves the screen black with a black palette: the dialog must still show)
		Legend::Surface &scr = const_cast<Legend::Surface &>(display.screen());
		scr.clear(0);
		byte black[768] = {0};
		scr.setPalette(black);
	}
	input.watch = &display.screen();
	input.click(160, 111);
	ui.startUp();
	input.watch = nullptr;
	if (!input.events.empty() || game.state.v.score != 99)
		fail("No to Restore? does not begin the game as it is");
	if (input.dark)
		fail("the Restore? dialog is shown with a black palette");
	display.enableMusic(true);
	display.playMusic(0x101, true);                 // (the intro's tune plays when the saved game is asked for)
	const bool tune = display.musicEntry() == 0x101;
	if (!tune)
		fail("the intro's tune does not play");
	input.click(160, 95);
	input.key(13);
	// the Restore dialog stays on the screen while the tune fades out; then the screen fades to black, and only after that the game is drawn
	int fadeWaitsWithDialog = 0, darkWaitsWithDialog = 0, fullSum = -1;
	unsigned tFirst = 0, tDim = 0, tLast = 0;
	input.onWait = [&]() {
		if (!input.events.empty())
			return;                                  // (the dialog is still being used)
		const Legend::Surface &scr = display.screen();
		int sum = 0;
		for (int i = 0; i < 768; i++)
			sum += scr.palette[i];
		if (scr.get(200, 139) == 13) {               // (the colour of the list's rows: the dialog is on the screen)
			if (fullSum < 0) {
				fullSum = sum;
				tFirst = display.now();
			}
			if (sum < fullSum && !tDim)
				tDim = display.now();
			tLast = display.now();
			fadeWaitsWithDialog++;
			if (sum < 100)
				darkWaitsWithDialog++;
		}
	};
	ui.startUp();
	input.onWait = nullptr;
	if (tune && fadeWaitsWithDialog < 10)
		fail("the Restore dialog does not stay on the screen while the tune fades out");
	printf("test_system: the tune fades for %u ms, the screen starts to fade after %u ms and is black %u ms later\n", tLast - tFirst, tDim - tFirst, tLast - tDim);
	if (tune && (tDim - tFirst < 600 || tLast - tDim > 400 || tLast - tFirst < 900 || tLast - tFirst > 1200))
		fail("the screen does not fade out so that it ends together with the tune");
	if (tune && darkWaitsWithDialog < 1)
		fail("the screen does not fade to black with the Restore dialog on it before the saved game is drawn");
	if (!input.events.empty() || game.state.v.score == 99)
		fail("Yes to Restore? does not bring the saved game back");
	if (tune && display.musicEntry() == 0x101)
		fail("the tune that played goes on after a saved game is restored");
	if (tune && display.musicEntry() != (game.state.v.flag_8532E_sword ? 0x302 : 0x307))
		fail("the tune of the room is not started after a saved game is restored");
	display.enableMusic(false);

	// Undo with nothing to undo: the dialog comes again; then Start over begins the game anew
	game.state.v.score = 55;
	input.click(kX, kUndo);
	input.click(kX, kStart);
	game.sub_1EDBC();
	if (!input.events.empty())
		fail("the dialog did not come again after Undo had nothing to do");
	if (game.state.v.score != 0)
		fail("Start over does not begin the game anew");
	if (ui.quitRequested())
		fail("Start over quits");

	// a death during a turn (event_fn_12, the event with id 13, ends in the dialog): after Start over the rest of the turn is not done, as the original longjmps to its main loop
	{
		game.newGame();
		ui.start();
		const int turn0 = game.state.v.turn_counter;
		game.schedule_event(13, 0);
		game.rt.word_85222 = 1;
		input.click(10, 10);                              // (the text waits for a click)
		input.click(kX, kStart);
		game.executeCommand(0, 0, 0);
		input.events.clear();
		printf("test_system: turn counter %d before, %d after a restart inside a turn\n", turn0, game.state.v.turn_counter);
		if (game.state.v.turn_counter != turn0)
			fail("the turn goes on after a restart");
		if (game.event_pending(13))
			fail("the old event list is still there after a restart");
	}

	// Restore shows the Restore dialog and brings back the game saved
	game.state.v.score = 77;
	input.click(kX, kRestore);
	input.key(13);
	game.sub_1EDBC();
	if (game.state.v.score == 77)
		fail("Restore does not bring back the game saved");

	// Quit
	input.click(kX, kQuit);
	game.sub_1EDBC();
	if (!ui.quitRequested())
		fail("Quit does not quit");

	// the confirmation of the Quit command: the buttons are Yes and No (a click on the first or the second gives 1 or 2)
	input.click(160, 95);
	int yes = game.DialogBtn_show(0, 0, 0);
	input.click(160, 111);
	int no = game.DialogBtn_show(0, 0, 0);
	printf("test_system: Quit? answers %d and %d\n", yes, no);
	if (yes != 1 || no != 2)
		fail("the Quit confirmation does not answer 1 for Yes and 2 for No");

	// the ending: answering the telephone when the call has come (flag 2) shows the last conversation, the score, the closing scene and the credits, and the game ends
	{
		game.newGame();
		ui.start();
		int phone = 0;
		for (int o = 1; o <= game.rt.object_count && !phone; o++)
			if (game.state.objects.handlerIndex(o) == 61)
				phone = o;
		if (!phone) {
			fail("no object with the telephone's handler");
		} else {
			game.state.v.flag_871EE_telephone = 2;
			input.events.clear();
			input.waits = 0;
			game.executeCommand(1, phone, 0);
			printf("test_system: the ending took %d waits, quit %d\n", input.waits, ui.quitRequested() ? 1 : 0);
			if (!ui.quitRequested())
				fail("the game does not end after the telephone call");
		}
	}
	// the game menu clears the sentence line (the name under the pointer) while it is open, and the line is back when the menu is cancelled
	{
		game.newGame();
		ui.start();
		input.events.clear();
		game.RoomItem_Draw(0x10);
		int ox = -1, oy = -1;
		for (int y = 4; y < 126 && ox < 0; y++)
			for (int x = 51; x < 315; x++)
				if (display.objectAt(x, y) != 0) {
					ox = x;
					oy = y;
					break;
				}
		if (ox < 0) {
			fail("no object to click on in the first room");
		} else {
			ui.click(ox, oy);                                 // (the thing waits with its default verb: the line says what would be done)
			ui.move(35, 175);
			const std::string sentence = display.hoverName();
			bool shown = false;
			input.onWait = [&]() { shown = shown || !display.hoverName().empty(); };
			input.key(27);                                    // (Escape leaves the menu)
			ui.click(35, 175);                                // (the disk icon)
			input.onWait = nullptr;
			if (sentence.empty())
				fail("a clicked thing does not leave a sentence on the line");
			if (shown)
				fail("the sentence line is still there while the game menu is open");
			if (display.hoverName() != sentence)
				fail("the sentence line is not back after the game menu is cancelled");
			ui.click(300, 150);                              // (a click on nothing drops the sentence)
		}
	}
	// show_text_box: a panel with the text over the picture until a click or a key; then the picture is as it was and the text window is untouched
	{
		game.newGame();
		ui.start();
		input.events.clear();
		game.RoomItem_Draw(0x10);
		const Legend::Surface before = display.screen();
		int covered = 0;
		input.onWait = [&]() {
			for (int y = 4; y <= 125; y++)
				for (int x = 51; x <= 314; x++)
					if (before.get(x, y) != display.screen().get(x, y))
						covered++;
		};
		input.key(13);
		game.show_text_box(MSG(46, 24));
		input.onWait = nullptr;
		int differ = 0;
		for (int y = 0; y < 200; y++)
			for (int x = 0; x < 320; x++)
				if (before.get(x, y) != display.screen().get(x, y))
					differ++;
		printf("test_system: a text box covers %d pixels of the picture window and leaves %d changed\n", covered, differ);
		if (covered < 5000)
			fail("show_text_box does not put a panel over the picture");
		if (differ != 0)
			fail("the picture is not as it was after a text box");
	}
	// the sword chosen and the pointer over the Prize: the pair is in the original's table of verbs, "Throw the sword at the Prize" (not "Put")
	{
		game.newGame();
		ui.start();
		input.events.clear();
		game.state.v.current_room = 496;
		game.object_move(139, game.rt.player_obj, 0);
		game.RoomItem_Draw(0x10);
		int ix = -1, iy = -1, mx = -1, my = -1;
		for (int y = 150; y < 195 && ix < 0; y++)
			for (int x = 90; x < 290; x++)
				if (display.inventoryObjectAt(x, y) == 139) {
					ix = x;
					iy = y;
					break;
				}
		for (int y = 4; y < 126 && mx < 0; y++)
			for (int x = 51; x < 315; x++)
				if (display.objectAt(x, y) == 498) {
					mx = x;
					my = y;
					break;
				}
		if (ix < 0 || mx < 0) {
			fail("the sword or the Prize is not to be found on the screen");
		} else {
			ui.click(ix, iy);
			ui.move(mx, my);
			if (display.hoverName().compare(0, 6, "Throw ") != 0)
				fail("the sword over the Prize is not offered with Throw");
			// the throw: its text waits for a click, then the lists replace the text and the picture plays (the pictures are exclusive-ors: they must end on the broken window with nothing
			// else on it), a box tells what happened, the window is shown broken for a while, and the box of the last words follows
			bool listsShown = false, grownAtAnimation = true;
			int noisy = -1;
			input.onWait = [&]() {
				if (input.lastMs == 0)
					input.key(13);                       // (a click or key is waited for: the text, then the boxes)
				if (input.lastMs == 150 && grownAtAnimation) {
					grownAtAnimation = display.textGrown();
					int letters = 0;                             // (the colour of the text: none of it is left on the screen below the picture)
					for (int y = 129; y < 195; y++)
						for (int x = 51; x < 315; x++)
							letters += display.screen().get(x, y) == 15;
					listsShown = letters == 0;
				}
				if (input.lastMs == 8000) {                  // (the broken window: the band left of the window is the plain wall)
					int seen[256] = {0}, n = 0;
					for (int y = 20; y < 100; y++)
						for (int x = 52; x < 78; x++)
							if (!seen[display.screen().get(x, y)]++)
								n++;
					noisy = n;
				}
			};
			ui.click(mx, my);
			input.onWait = nullptr;
			if (grownAtAnimation || !listsShown)
				fail("the text of the throw is still over the lists when the picture plays");
			if (noisy < 0)
				fail("the throw does not show the broken window");
			else if (noisy > 12)
				fail("the picture of the broken window is drawn wrongly (noise on the wall)");
		}
		input.events.clear();
	}
	// a conversation covers the screen, and the name that was under the pointer is not there when it is over (the phone: "Take the phone" is not shown again at the end of the story)
	{
		game.newGame();
		ui.start();
		input.events.clear();
		display.setHoverName("Take the phone");
		display.conversationBegin(0x9AC);
		display.conversationEnd();
		if (!display.hoverName().empty())
			fail("the name under the pointer is shown again after a conversation");
	}
	// a carried thing chosen and the pointer over a character: the sentence is "Give the sign to Ma Anathe" (a thing over anything else is "Put ...")
	{
		game.newGame();
		ui.start();
		input.events.clear();
		game.state.v.current_room = 0x158;
		game.object_move(375, game.rt.player_obj, 0);
		game.RoomItem_Draw(0x10);
		int ix = -1, iy = -1, mx = -1, my = -1;
		for (int y = 150; y < 195 && ix < 0; y++)
			for (int x = 90; x < 290; x++)
				if (display.inventoryObjectAt(x, y) == 375) {
					ix = x;
					iy = y;
					break;
				}
		for (int y = 4; y < 126 && mx < 0; y++)
			for (int x = 51; x < 315; x++)
				if (display.objectAt(x, y) == 18) {
					mx = x;
					my = y;
					break;
				}
		if (ix < 0 || mx < 0) {
			fail("the sign or Ma Anathe is not to be found on the screen");
		} else {
			ui.click(ix, iy);
			ui.move(mx, my);
			if (display.hoverName().compare(0, 5, "Give ") != 0)
				fail("a carried thing over a character is not offered with Give");
			ui.move(5, 5);
			ui.click(5, 5);
		}
	}
	// Com-Pewter: when the cylinder is closed on a tile it is ejected back down the tube (the lights, then the tile's own animation) and the text says so
	{
		game.newGame();
		ui.start();
		input.events.clear();
		game.state.v.current_room = 0x13E;
		game.object_move(0x149, 0x145, 1);
		game.RoomItem_Draw(0x10);
		for (int o = 0x143; o <= 0x146; o++)
			game.object_set_attr(o, 0xE);               // (the depression, the cylinder, its inside and its door are open)
		game.state.v.byte_852CE = 0;
		const unsigned before = display.framesPlayed();
		input.waits = 0;
		game.executeCommand(8, 0x146, 0);
		const unsigned frames = display.framesPlayed() - before;
		printf("test_system: closing the cylinder on a tile: %u frames of animation\n", frames);
		if (frames <= 0xD + 0xD + 0xE)
			fail("the tile that is ejected back is not animated down the tube");
		if (!game.object_parent_is(0x149, 0x143))
			fail("the tile is not back in the depression after the cylinder is closed");
	}
	// the thing chosen first has a yellow background in its cell (a carried thing: picture 0x10A of the Post-It) until the sentence is dropped
	{
		game.newGame();
		ui.start();
		input.events.clear();
		game.object_move(44, game.rt.player_obj, 0);
		game.RoomItem_Draw(0x10);
		auto yellow = [&]() {
			int n = 0;
			for (int y = 152; y < 172; y++)
				for (int x = 92; x < 116; x++)
					if (display.screen().get(x, y) == 16)
						n++;
			return n;
		};
		if (yellow() != 0)
			fail("a carried thing's cell is yellow before it is chosen");
		ui.click(100, 162);
		if (yellow() < 30)
			fail("the cell of the chosen thing is not yellow");
		ui.click(160, 100);
		if (yellow() != 0)
			fail("the cell stays yellow when the sentence is dropped");
	}
	// the palette routines of the original work on the Display's palette: they must not write into the saved variables (the Void's conversation made the companion go away)
	{
		game.newGame();
		ui.start();
		game.state.v.companion_obj = 5;
		Xanth::Vars before = game.state.v;
		Xanth::Screen_RestoreSubPalettes(game);
		Xanth::Palette_proc1(game);
		if (memcmp(&before, &game.state.v, sizeof(before)) != 0)
			fail("Palette_proc1 or Screen_RestoreSubPalettes changes the saved variables");
	}
	// the five answers about the door that shimmers (conversation text 25): the table lies in the code of another overlay in the original
	for (int i = 0; i < 5; i++) {
		game.state.v.word_85270 = i;
		if (Xanth::conv_text_25(game).id != MSG(53, 4 + i) || game.rt.voice_track != 0x4C2 + i)
			fail("the answer about the door that shimmers is not found");
	}
	// the animations of the cylinders (a table of {first picture, count} after the code of the room's handler)
	{
		const int first[5] = {0xE56, 0xE5F, 0xE67, 0xE71, 0xE7A}, count[5] = {9, 8, 10, 9, 8};
		for (int i = 0; i < 5; i++) {
			Xanth::TextRef t = game.exeText(game.rt.word_8AAE8, i * 4);
			if ((t.id & 0xFFFF) != (unsigned)first[i] || (t.id >> 16) != (unsigned)count[i])
				fail("the animation of a cylinder is not found");
		}
	}
	// the picture of an opened thing is drawn when the callback of the overlay table says "open": the door of the Void is shown closed until it has the attribute 0xE, open after
	{
		game.newGame();
		game.object_clear_attr(0xBF, 0xE);
		if (!Xanth::loc_5B562(game) || Xanth::loc_5B57A(game))
			fail("the closed door of the Void is not shown closed");
		game.object_set_attr(0xBF, 0xE);
		if (Xanth::loc_5B562(game) || !Xanth::loc_5B57A(game))
			fail("the opened door of the Void is not shown open");
	}
	// the room of the Barrow maze has an overlay table of 76 records: the compass arrows stay lit when the map and the picture are switched to and fro
	{
		game.newGame();
		game.state.v.current_room = 205;
		game.RoomItem_Draw(0x10);
		auto arrows = [&]() {
			int n = 0;
			for (int y = 129; y < 170; y++)
				for (int x = 4; x < 46; x++)
					if (display.compassAt(x, y) >= 0)
						n++;
			return n;
		};
		const int lit = arrows();
		if (lit == 0)
			fail("the room of the Barrow maze shows no arrows on the compass");
		for (int i = 0; i < 4; i++)
			ui.click(14, 188);
		if (arrows() != lit)
			fail("the compass arrows go away when the map and the picture are switched to and fro");
	}
	// the text printed after a 0x0B (wputchar, or at the end of a message) replaces what the window showed, the text before it stays (the sink that fills: the second sentence replaces the first)
	{
		game.newGame();
		ui.start();
		display.beginCommand();
		display.printText("first");
		display.printText("second");
		if (display.turnText().size() != 2)
			fail("text printed in a turn does not follow the text before it");
		display.putChar(0x0B);
		display.printText("third");
		if (display.turnText().size() != 1 || display.turnText()[0] != "third")
			fail("text printed after a 0x0B does not replace what the window showed");
		display.printText("fourth\x0B");
		if (display.turnText().size() != 2)
			fail("text printed after a text that ended with 0x0B is not kept with it");
		display.printText("fifth");
		if (display.turnText().size() != 1 || display.turnText()[0] != "fifth")
			fail("text printed after a message that ended with 0x0B does not replace what the window showed");
		display.beginCommand();
	}
	// the trays the troll puts on the tables of his living room are drawn (the table of overlays of the room is found by its address)
	{
		game.newGame();
		game.state.v.current_room = 0x112;
		game.RoomItem_Draw(0x10);
		const Legend::Surface before = display.screen();
		game.object_move(0x121, 0x11C, 1);
		game.RoomItem_Draw(0x10);
		int changed = 0;
		for (int y = 4; y < 126; y++)
			for (int x = 51; x < 315; x++)
				if (before.get(x, y) != display.screen().get(x, y))
					changed++;
		if (changed < 100)
			fail("a tray on the table of the troll's living room is not drawn");
	}
	// a sentence too wide for the picture window is cut short at a space and ends with "..."; a short one stays
	display.setHoverName("Put the firecracker in the wall of fire");
	if (display.hoverName() != "Put the firecracker in the wall of...")
		fail("the sentence line is not cut short to fit the picture window");
	display.setHoverName("Throw the firecracker in the wall of fire");
	if (display.hoverName() != "Throw the firecracker in the wall...")
		fail("the sentence line is not cut short again when it still does not fit");
	display.setHoverName("Look at the computer");
	if (display.hoverName() != "Look at the computer")
		fail("a short sentence line is changed");
	display.setHoverName("");
	remove("XANTH000.SAV");
	printf("test_system: %s\n", g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
