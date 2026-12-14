// The pentominoes puzzle (Game::sub_312F7): the tray selection, taking pieces up and putting them down with the keys and the mouse, and solving it. The player is a script of
// events; the solution of the 10 x 6 tray is found by a search here, and played with the mouse (the right button turns the piece in hand, both flip it).
// Environment: XANTH_DATA (game files; skipped without), XANTH_PENT_SHOTS (a folder: the screen is written there as PPM files at some moments of the play).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "common/files.h"
#include "xanth/display.h"

static int g_failures = 0;

static void fail(const char *what) {
	printf("FAIL: %s\n", what);
	g_failures++;
}

// the pieces as the puzzle starts with them: five rows of five bits, and where the top left corner is (in squares)
static const struct {
	unsigned char rows[5];
	int x, y;
} kPieces[12] = {
	{{0x04, 0x04, 0x04, 0x04, 0x04}, -1, 0},  {{0x00, 0x06, 0x04, 0x04, 0x04}, 1, 0},  {{0x00, 0x04, 0x06, 0x04, 0x04}, 4, -1}, {{0x04, 0x04, 0x06, 0x02, 0x00}, 7, 0},
	{{0x00, 0x00, 0x07, 0x04, 0x04}, 10, -2}, {{0x00, 0x06, 0x04, 0x0C, 0x00}, 15, -1}, {{0x00, 0x0E, 0x04, 0x04, 0x00}, 0, 12}, {{0x00, 0x06, 0x06, 0x04, 0x00}, 3, 12},
	{{0x00, 0x06, 0x04, 0x06, 0x00}, 6, 12}, {{0x00, 0x08, 0x0C, 0x06, 0x00}, 10, 12}, {{0x00, 0x08, 0x0E, 0x04, 0x00}, 14, 12}, {{0x00, 0x04, 0x0E, 0x04, 0x00}, 18, 9}};

// the screen of a square of the board (14 x 12 pixels)
static const int kCellW = 14, kCellH = 12;

struct Script : Xanth::InputSource {
	std::deque<Xanth::InputEvent> events;
	const Xanth::Display *display;
	std::string shotDir;
	std::vector<int> shotAt;                     // after how many events a screenshot is taken
	int taken;
	Script() : display(NULL), taken(0) {}

	void add(Xanth::InputEvent::Type type, int x, int y, int key) {
		Xanth::InputEvent e;
		e.type = type;
		e.x = x;
		e.y = y;
		e.key = key;
		events.push_back(e);
	}
	void click(int x, int y, int buttons = 1) { add(Xanth::InputEvent::Click, x, y, buttons); }
	void move(int x, int y) { add(Xanth::InputEvent::Move, x, y, 0); }
	void key(int k) { add(Xanth::InputEvent::Key, 0, 0, k); }
	void clickCell(int col, int row, int buttons = 1) { click(col * kCellW + kCellW / 2, row * kCellH + kCellH / 2, buttons); }
	void moveCell(int col, int row) { move(col * kCellW + kCellW / 2, row * kCellH + kCellH / 2); }

	virtual Xanth::InputEvent wait() {
		for (size_t i = 0; i < shotAt.size(); i++)
			if (shotAt[i] == taken && display && !shotDir.empty()) {
				char name[64];
				sprintf(name, "/pent_%02d.ppm", taken);
				display->screen().savePpm(shotDir + name);
			}
		taken++;
		Xanth::InputEvent e;
		if (events.empty()) {
			if (display && !shotDir.empty() && getenv("XANTH_PENT_END"))
				display->screen().savePpm(shotDir + "/pent_end.ppm");
			e.type = Xanth::InputEvent::Quit;
			return e;
		}
		e = events.front();
		events.pop_front();
		return e;
	}
	// (the waits with a limit - the fades, the buttons' pressed look, the flashing - are only time passing)
	virtual Xanth::InputEvent wait(unsigned) {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		return e;
	}
};

// ---- a search for a solution of the 10 x 6 tray

typedef unsigned char Mask[5];

static void rotateRight(Mask m) {
	Mask out = {0, 0, 0, 0, 0};
	for (int r = 0; r < 5; r++)
		for (int c = 0; c < 5; c++)
			if (m[c] & (0x10 >> r))
				out[r] |= (unsigned char)(1 << c);
	memcpy(m, out, 5);
}

static void flipHorizontal(Mask m) {
	for (int r = 0; r < 5; r++) {
		unsigned char out = 0;
		for (int c = 0; c < 5; c++)
			if (m[r] & (1 << c))
				out |= (unsigned char)(0x10 >> c);
		m[r] = out;
	}
}

struct Orientation {
	Mask mask;
	std::string ops;                             // R (right button) and F (both buttons) that make it from the start
};

static std::vector<Orientation> orientations(const unsigned char *start) {
	std::vector<Orientation> list;
	Orientation first;
	memcpy(first.mask, start, 5);
	list.push_back(first);
	for (size_t i = 0; i < list.size(); i++)             // (breadth first: the shortest way to each orientation comes first)
		for (int op = 0; op < 2; op++) {
			Orientation next = list[i];
			if (op == 0)
				rotateRight(next.mask);
			else
				flipHorizontal(next.mask);
			next.ops += op == 0 ? 'R' : 'F';
			bool known = false;
			for (size_t k = 0; k < list.size(); k++)
				known = known || !memcmp(list[k].mask, next.mask, 5);
			if (!known)
				list.push_back(next);
		}
	return list;
}

struct Placement {
	int piece;
	std::string ops;
	int fx, fy;                                  // where the 5 x 5 frame of the piece goes
};

struct Solver {
	int w, h;
	std::vector<std::vector<Orientation> > orient;
	bool grid[16][22];
	bool used[12];
	std::vector<Placement> placed;
	long steps;

	bool search(int filled) {
		if (filled == w * h)
			return true;
		if (++steps > 20000000)
			return false;
		int r0 = 0, c0 = 0;
		bool found = false;
		for (int r = 0; r < h && !found; r++)
			for (int c = 0; c < w && !found; c++)
				if (!grid[r][c]) {
					r0 = r;
					c0 = c;
					found = true;
				}
		for (int p = 0; p < 12; p++) {
			if (used[p])
				continue;
			for (size_t o = 0; o < orient[p].size(); o++) {
				const Orientation &ori = orient[p][o];
				int mr = -1, mc = -1;                 // the first square of the piece (row by row)
				for (int r = 0; r < 5 && mr < 0; r++)
					for (int c = 0; c < 5 && mr < 0; c++)
						if (ori.mask[r] & (0x10 >> c)) {
							mr = r;
							mc = c;
						}
				const int fy = r0 - mr, fx = c0 - mc;
				bool fits = true;
				for (int r = 0; r < 5 && fits; r++)
					for (int c = 0; c < 5 && fits; c++)
						if (ori.mask[r] & (0x10 >> c)) {
							int y = fy + r, x = fx + c;
							fits = y >= 0 && y < h && x >= 0 && x < w && !grid[y][x];
						}
				if (!fits)
					continue;
				for (int r = 0; r < 5; r++)
					for (int c = 0; c < 5; c++)
						if (ori.mask[r] & (0x10 >> c))
							grid[fy + r][fx + c] = true;
				used[p] = true;
				Placement pl = {p, ori.ops, fx, fy};
				placed.push_back(pl);
				if (search(filled + 5))
					return true;
				placed.pop_back();
				used[p] = false;
				for (int r = 0; r < 5; r++)
					for (int c = 0; c < 5; c++)
						if (ori.mask[r] & (0x10 >> c))
							grid[fy + r][fx + c] = false;
			}
		}
		return false;
	}
};

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_pentomino: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_pentomino: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_pentomino: cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Script input;
	input.display = &display;
	if (getenv("XANTH_PENT_SHOTS"))
		input.shotDir = getenv("XANTH_PENT_SHOTS");
	display.setInput(&input);

	// the boxes of the trays on the selection screen, and the buttons
	const int kBox0X = 40, kBox0Y = 60, kNoneX = 195, kNoneY = 140, kDoneX = 0x112 + 5, kDoneY = 0xB8 + 5;
	// the board of the 10 x 6 tray: the squares from column 6, row 5
	const int kTrayCol = 6, kTrayRow = 5;

	// Esc on the selection gives the puzzle up
	input.key(27);
	if (game.sub_312F7() != 0)
		fail("Esc on the selection of the tray does not give the puzzle up");
	if (!input.events.empty())
		fail("events are left after Esc on the selection");

	// so does the Done button
	input.click(kDoneX, kDoneY);
	if (game.sub_312F7() != 0)
		fail("Done on the selection of the tray does not give the puzzle up");

	// choose a tray, then Esc leaves the table for the selection again; Esc there ends it
	input.shotAt.clear();
	input.click(kBox0X, kBox0Y);
	input.key(27);
	input.key(27);
	if (game.sub_312F7() != 0)
		fail("the puzzle is solved with nothing on the tray");
	if (!input.events.empty())
		fail("Esc did not take the puzzle back to the selection and out of it");

	// the cursor keys move through the trays, Enter chooses; a piece is taken up with Tab, moved with the cursor keys and put down with Enter
	input.shotAt.push_back(1);
	input.key(0x150);                            // down: the second tray ...
	input.key(0x148);                            // ... and up again: the first
	input.key(13);
	input.key(9);                                // the first piece: the bar at the left
	for (int i = 0; i < 5; i++)
		input.key(0x14D);
	for (int i = 0; i < 5; i++)
		input.key(0x150);
	input.key(13);                               // put down: at the first square of the tray
	input.key(27);
	input.key(27);
	{
		Script keys;
		keys.events.swap(input.events);
		keys.display = &display;
		keys.shotDir = input.shotDir;
		keys.shotAt.push_back(1);
		display.setInput(&keys);
		// (stop before the last two Escapes to look at the screen: they are the last two events)
		keys.events.pop_back();
		keys.events.pop_back();
		game.sub_312F7();                        // ends with the Quit that an empty script gives
		const Legend::Surface &s = display.screen();
		(void)s;
		display.setInput(&input);
	}

	// the keys only: the bar lies at the first column of the tray (the check is of the pixels of the square: the fill of a piece)
	{
		Script keys;
		keys.display = &display;
		keys.key(13);                            // the first tray
		keys.key(9);                             // the first piece
		for (int i = 0; i < 5; i++)
			keys.key(0x14D);
		for (int i = 0; i < 5; i++)
			keys.key(0x150);
		keys.key(13);
		display.setInput(&keys);
		bool sawFill = false;
		struct Probe : Xanth::InputSource {
			Script *script;
			const Xanth::Display *display;
			bool *saw;
			int calls;
			virtual Xanth::InputEvent wait() {
				// when the script has played all its events (the next call would end the puzzle), look at the square of the first piece
				if (script->events.empty()) {
					const int x = kTrayCol * kCellW + kCellW / 2, y = kTrayRow * kCellH + kCellH / 2;
					*saw = display->screen().get(x, y) == 0x56;
				}
				return script->wait();
			}
			virtual Xanth::InputEvent wait(unsigned ms) { return script->wait(ms); }
			Probe() : script(NULL), display(NULL), saw(NULL), calls(0) {}
		} probe;
		probe.script = &keys;
		probe.display = &display;
		probe.saw = &sawFill;
		display.setInput(&probe);
		if (game.sub_312F7() != 0)
			fail("the puzzle is solved by one piece");
		if (!sawFill)
			fail("the piece put down with Enter is not on the tray");
		display.setInput(&input);
	}

	// ---- the whole puzzle with the mouse
	Solver solver;
	solver.w = 10;
	solver.h = 6;
	solver.steps = 0;
	memset(solver.grid, 0, sizeof(solver.grid));
	memset(solver.used, 0, sizeof(solver.used));
	for (int p = 0; p < 12; p++)
		solver.orient.push_back(orientations(kPieces[p].rows));
	if (!solver.search(0)) {
		fail("no solution for the 10 x 6 tray was found (the test's own search)");
	} else {
		Script mouse;
		mouse.display = &display;
		mouse.shotDir = input.shotDir;
		mouse.click(kBox0X, kBox0Y);             // the first tray
		for (size_t i = 0; i < solver.placed.size(); i++) {
			const Placement &pl = solver.placed[i];
			// a square of the piece where it starts (inside the board)
			int pc = -1, pr = -1;
			for (int r = 0; r < 5 && pc < 0; r++)
				for (int c = 0; c < 5 && pc < 0; c++) {
					const int col = kPieces[pl.piece].x + c, row = kPieces[pl.piece].y + r;
					if ((kPieces[pl.piece].rows[r] & (0x10 >> c)) && col >= 0 && col < 22 && row >= 0 && row < 16) {
						pc = col;
						pr = row;
					}
				}
			if (pc < 0) {
				fail("a piece starts out of the board");
				continue;
			}
			if (getenv("XANTH_PENT_ALL"))
				printf("piece %d ops '%s' frame %d,%d start cell %d,%d\n", pl.piece, pl.ops.c_str(), pl.fx, pl.fy, pc, pr);
			const int tx = kTrayCol + pl.fx + 2, ty = kTrayRow + pl.fy + 2;            // the mouse is at the middle of the frame of the piece
			mouse.clickCell(pc, pr);                              // take it up
			for (size_t k = 0; k < pl.ops.size(); k++)
				mouse.clickCell(tx, ty, pl.ops[k] == 'R' ? 2 : 3);
			if (i == 1) {
				// the second piece onto the first: it cannot be put down there
				mouse.clickCell(kTrayCol + solver.placed[0].fx + 2, kTrayRow + solver.placed[0].fy + 2);
			}
			mouse.clickCell(tx, ty);                              // put it down
		}
		input.shotAt.clear();
		display.setInput(&mouse);
		if (getenv("XANTH_PENT_ALL"))
			for (int i = 1; i < 16; i++)
				mouse.shotAt.push_back(i);
		mouse.shotAt.push_back(12); mouse.shotAt.push_back(30);
		mouse.shotAt.push_back(46);
		const int solved = game.sub_312F7();
		if (solved != 1)
			fail("the puzzle is not solved by the solution that was played");
		if (!mouse.events.empty())
			fail("events of the solution are left");
		display.setInput(&input);
	}

	if (g_failures)
		printf("test_pentomino: %d failure(s)\n", g_failures);
	else
		printf("test_pentomino: ok\n");
	(void)kNoneX;
	(void)kNoneY;
	return g_failures ? 1 : 0;
}
