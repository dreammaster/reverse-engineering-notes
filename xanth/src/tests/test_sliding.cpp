// The sliding-blocks puzzle (sub_31301): the keys and the mouse (a click picks a block up and another puts it down, or a button held while the block moves), Undo, Reset,
// Next and Done, and the first level solved by a search of the moves. A scripted player drives it; the screen is looked at from inside the script (the puzzle is modal).
// Environment: XANTH_DATA (game files; skipped without), XANTH_SHOTS (a folder: screenshots of the stages are written there as PPM files).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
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

struct Script : Xanth::InputSource {
	struct Step {
		Xanth::InputEvent ev;
		std::function<void()> fn;
	};
	std::deque<Step> steps;
	bool release = false;                        // does this player say when the button is let go?
	unsigned idle = 0;
	void add(Xanth::InputEvent::Type t, int x = 0, int y = 0, int key = 0) {
		Step s;
		s.ev.type = t;
		s.ev.x = x;
		s.ev.y = y;
		s.ev.key = key;
		steps.push_back(s);
	}
	void key(int k) { add(Xanth::InputEvent::Key, 0, 0, k); }
	void click(int x, int y) { add(Xanth::InputEvent::Click, x, y); }
	void move(int x, int y) { add(Xanth::InputEvent::Move, x, y); }
	void up() { add(Xanth::InputEvent::Release); }
	void time() { add(Xanth::InputEvent::Timeout); }
	void call(const std::function<void()> &fn) {
		Step s;
		s.ev.type = Xanth::InputEvent::Timeout;
		s.fn = fn;
		steps.push_back(s);
	}
	virtual bool setReleaseEvents(bool) { return release; }
	virtual Xanth::InputEvent wait() { return take(false); }
	virtual Xanth::InputEvent wait(unsigned ms) {
		if (ms == 14) {
			Xanth::InputEvent none;               // (the fades of the puzzle: they take no steps)
			none.type = Xanth::InputEvent::Timeout;
			return none;
		}
		return take(true);
	}
	Xanth::InputEvent take(bool timed) {
		for (;;) {
			if (steps.empty()) {
				Xanth::InputEvent none;
				none.type = timed && ++idle < 400 ? Xanth::InputEvent::Timeout : Xanth::InputEvent::Quit;
				return none;
			}
			Step s = steps.front();
			steps.pop_front();
			if (!s.fn)
				return s.ev;
			s.fn();
		}
	}
};

// the first level, for the search of the solution
static const int kW = 4, kH = 5;
static const int kShape[9] = {4, 2, 2, 1, 1, 3, 3, 2, 2};
static const int kSw[5] = {0, 1, 2, 1, 2}, kSh[5] = {0, 1, 1, 2, 2};
typedef std::string State;                       // x, y of the nine blocks

static bool fits(const State &s, int piece, int nx, int ny) {
	if (nx < 0 || ny < 0 || nx + kSw[kShape[piece]] > kW || ny + kSh[kShape[piece]] > kH)
		return false;
	for (int i = 0; i < 9; i++) {
		if (i == piece)
			continue;
		int x = s[i * 2], y = s[i * 2 + 1];
		if (nx < x + kSw[kShape[i]] && x < nx + kSw[kShape[piece]] && ny < y + kSh[kShape[i]] && y < ny + kSh[kShape[piece]])
			return false;
	}
	return true;
}

struct Move {
	int piece, dx, dy;
};

static bool solve(const State &start, std::vector<Move> &path) {
	std::map<State, std::pair<State, Move> > from;
	std::deque<State> queue;
	queue.push_back(start);
	from[start] = std::make_pair(start, Move());
	static const int dir[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	while (!queue.empty()) {
		State s = queue.front();
		queue.pop_front();
		if (s[0] == 0 && s[1] == 3) {
			while (s != start) {
				path.insert(path.begin(), from[s].second);
				s = from[s].first;
			}
			return true;
		}
		for (int p = 0; p < 9; p++)
			for (int d = 0; d < 4; d++) {
				int nx = s[p * 2] + dir[d][0], ny = s[p * 2 + 1] + dir[d][1];
				if (!fits(s, p, nx, ny))
					continue;
				State t = s;
				t[p * 2] = (char)nx;
				t[p * 2 + 1] = (char)ny;
				if (from.count(t))
					continue;
				Move m;
				m.piece = p;
				m.dx = dir[d][0];
				m.dy = dir[d][1];
				from[t] = std::make_pair(s, m);
				queue.push_back(t);
			}
	}
	return false;
}

int main() {
	const char *dir = getenv("XANTH_DATA");
	const char *shots = getenv("XANTH_SHOTS");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_sliding: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_sliding: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_sliding: cannot load the interface pictures and fonts\n");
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
	const intptr_t noArgs[5] = {0, 0, 0, 0, 0};

	auto shot = [&](const char *name) {
		if (!shots)
			return;
		Legend::Surface s(320, 200);
		display.render(s);
		s.savePpm(std::string(shots) + "/sliding_" + name + ".ppm");
	};
	// the colours of the board: a point of the face of a block (purple, or yellow while it is held)
	const int X0a = (320 - 4 * 24) / 2, Y0 = (200 - 5 * 20) / 2;
	auto at = [&](int x, int y) { return (int)display.screen().get(x, y); };
	auto expect = [&](const char *what, int got, int want) {
		if (got != want) {
			char buf[80];
			snprintf(buf, sizeof(buf), "(got %d, wanted %d)", got, want);
			fail(what, buf);
		}
	};
	// the pixels of a button (0 Help .. 4 Done) added up: they change with the label (Undo greyed out or not)
	auto button = [&](int i) {
		unsigned sum = 0;
		for (int y = 2; y < 10; y++)
			for (int x = 2; x < 46; x++)
				sum = sum * 31 + (unsigned)at(266 + x, 120 + 16 * i + y);
		return sum;
	};
	unsigned undoOff = 0;
	// the face of the block (cx, cy) of level 0 (4 x 5 board): a cell's pixel at (6, 6) from its corner is inside it
	auto face = [&](int cx, int cy) { return at(X0a + cx * 24 + 6, Y0 + cy * 20 + 6); };

	// ---- Done at once: the puzzle is not solved
	{
		input.call([&]() {
			shot("start");
			expect("the large block is purple", face(0, 0), 0x51);
			expect("the wooden background", at(5, 5) >= 20 && at(5, 5) <= 31, 1);
			expect("the board frame", at(X0a - 3, Y0 + 40), 0x54);
			undoOff = button(2);
		});
		input.key(27);
		unsigned t0 = display.now();
		int r = display.other("sub_31301", noArgs, 0);
		if (r != 0)
			fail("Done reports solved");
		if (display.now() - t0 < 150)
			fail("the button did not flash");
		if (!input.steps.empty())
			fail("the steps were not all taken");
	}

	// ---- the keys: Tab picks up a block that can move, the arrow keys move it, Enter puts it down; U takes the move back, R and N
	{
		input.key('\t');
		input.call([&]() {
			shot("tab");
			expect("the first movable block is yellow", face(2, 1), 0x58);
			expect("where it was is the board", face(2, 1) == 0x58 && at(X0a + 2 * 24 + 6, Y0 + 1 * 20 + 6) == 0x58, 1);
		});
		input.key(0x150);                                  // down
		input.call([&]() {
			shot("down");
			expect("the block has moved down", face(2, 2), 0x58);
			expect("its old place is the floor", at(X0a + 2 * 24 + 6, Y0 + 1 * 20 + 6), 0x54);
		});
		input.key(0x150);                                  // (the board ends there for it: nothing)
		input.key(0x0D);                                   // put down
		input.call([&]() {
			shot("dropped");
			expect("the block is put down", face(2, 2), 0x51);
			expect("Undo works now", button(2) != undoOff, 1);
		});
		input.key('u');
		input.time();                                      // (the flash of the button takes it)
		input.call([&]() {
			expect("Undo puts it back", face(2, 1), 0x51);
			expect("its place is free again", face(2, 2), 0x54);
			expect("Undo is greyed out again", button(2), undoOff);
		});
		input.key(0x14B);                                  // (no block is held: the arrow does nothing)
		input.key('\t');
		input.key('\t');
		input.call([&]() { expect("Tab goes on to the next one", face(2, 3), 0x58); });
		input.key(0x10F);                                  // Shift-Tab: back
		input.call([&]() { expect("Shift-Tab goes back", face(1, 2), 0x58); });
		input.key('r');                                    // Reset
		input.time();
		input.call([&]() {
			shot("reset");
			expect("Reset puts the blocks as they were", face(2, 1), 0x51);
		});
		input.key('n');
		input.time();
		input.call([&]() {
			shot("level2");
			const int X0 = (320 - 6 * 24) / 2;
			expect("the second level is wider", at(X0 + 6, Y0 + 6), 0x51);
		});
		input.key(0x13C);                                  // F2: the third level
		input.time();
		input.call([&]() { shot("level3"); });
		input.key('N');                                    // and round to the first
		input.time();
		input.call([&]() { expect("the levels go round", face(0, 0), 0x51); });
		input.key('H');                                    // the help
		input.time();
		input.call([&]() { shot("help"); });
		input.key(13);
		input.time();
		input.call([&]() { expect("the help is gone", face(0, 0), 0x51); });
		input.key(27);
		int r = display.other("sub_31301", noArgs, 0);
		if (r != 0)
			fail("Esc reports solved");
		if (!input.steps.empty())
			fail("the keys were not all taken");
	}

	// ---- the mouse, click by click: a click picks the block up, it follows the pointer, a click puts it down
	{
		input.click(X0a + 2 * 24 + 5, Y0 + 1 * 20 + 5);   // the wide block at (2, 1)
		input.move(X0a + 2 * 24 + 5, Y0 + 2 * 20 + 5);
		input.call([&]() {
			shot("mouse");
			expect("it follows the pointer", face(2, 2), 0x58);
		});
		input.move(X0a + 2 * 24 + 5 + 100, Y0 + 2 * 20 + 5);   // (a free way to the right: nothing there, it stays)
		input.call([&]() { expect("it cannot leave the board", face(2, 2), 0x58); });
		input.click(X0a + 2 * 24 + 5, Y0 + 2 * 20 + 5);
		input.call([&]() {
			expect("a click puts it down", face(2, 2), 0x51);
			expect("it is a move", button(2) != undoOff, 1);
		});
		input.click(266 + 10, 152 + 5);                    // the Undo button
		input.time();
		input.call([&]() { expect("the button undoes it", face(2, 1), 0x51); });
		input.click(266 + 10, 168 + 5);                    // Reset
		input.time();
		input.click(5, 5);                                 // (a click on the wood does nothing)
		input.click(266 + 10, 184 + 5);                    // Done
		int r = display.other("sub_31301", noArgs, 0);
		if (r != 0)
			fail("the Done button reports solved");
		if (!input.steps.empty())
			fail("the clicks were not all taken");
	}

	// ---- the mouse with the button held: the block is put down when the button is let go
	{
		input.release = true;
		input.click(X0a + 2 * 24 + 5, Y0 + 1 * 20 + 5);
		input.move(X0a + 2 * 24 + 5, Y0 + 2 * 20 + 5);
		input.call([&]() { expect("it follows the pointer", face(2, 2), 0x58); });
		input.up();
		input.call([&]() { expect("letting go puts it down", face(2, 2), 0x51); });
		input.click(X0a + 2 * 24 + 5, Y0 + 2 * 20 + 5);   // a quick click only picks it up
		input.up();
		input.call([&]() { expect("a click without moving keeps it", face(2, 2), 0x58); });
		input.click(X0a + 2 * 24 + 5, Y0 + 2 * 20 + 5);
		input.up();
		input.call([&]() { expect("and the next one puts it down", face(2, 2), 0x51); });
		input.key(27);
		display.other("sub_31301", noArgs, 0);
		input.release = false;
	}

	// ---- the first level solved: every move of a shortest solution is a click, a move of the pointer and a click
	{
		State start;
		static const int pos[9][2] = {{0, 0}, {2, 0}, {2, 1}, {0, 2}, {1, 2}, {0, 3}, {1, 3}, {2, 3}, {2, 4}};
		for (int i = 0; i < 9; i++) {
			start.push_back((char)pos[i][0]);
			start.push_back((char)pos[i][1]);
		}
		std::vector<Move> path;
		if (!solve(start, path)) {
			fail("no solution found for the first level");
		} else {
			printf("test_sliding: the first level takes %u single moves\n", (unsigned)path.size());
			State s = start;
			for (size_t i = 0; i < path.size(); i++) {
				const Move &m = path[i];
				int px = s[m.piece * 2], py = s[m.piece * 2 + 1];
				int cx = X0a + px * 24 + 5, cy = Y0 + py * 20 + 5;
				input.click(cx, cy);
				input.move(cx + m.dx * 24, cy + m.dy * 20);
				input.click(cx + m.dx * 24, cy + m.dy * 20);
				s[m.piece * 2] = (char)(px + m.dx);
				s[m.piece * 2 + 1] = (char)(py + m.dy);
				if (i + 1 == path.size() / 2)
					input.call([&]() { shot("half"); });
			}
			input.call([&]() {
				shot("solved");
				expect("the large block is in the corner", face(0, 3), 0x51);
			});
			unsigned t0 = display.now();
			int r = display.other("sub_31301", noArgs, 0);
			if (r != 1)
				fail("the solved puzzle is not reported");
			if (display.now() - t0 < 1000)
				fail("the solution is not celebrated");
			shot("after");
			printf("test_sliding: solved in %u ms of game time\n", display.now() - t0);
		}
	}

	if (g_failures)
		printf("test_sliding: %d FAILED\n", g_failures);
	else
		printf("test_sliding: ok\n");
	return g_failures ? 1 : 0;
}
