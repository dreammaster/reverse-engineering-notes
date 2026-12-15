// xanth_walk <game folder> <script>: plays a script of commands in words through the real Display and Interface (headless: no window, virtual time) and prints what the game answers.
// The point is to play the whole game the way a player would and see where it stops: every command is one turn of the game (Interface::command), the screen is drawn, the events of the
// room run, conversations show their menus and cutscenes run (the input is a scripted one: every wait is answered with Enter, or with Escape after "keys esc").
//
// Script, one line each ('#' starts a comment):
//   take envelope / put diskette in #49 / talk to grundy ...    a verb of the game and the things (by name, or "#49" by object number; the room's and the inventory's things are searched)
//   go N                       walk: 1 north, 2 north-east, 3 east, 4 south-east, 5 south, 6 south-west, 7 west, 8 north-west
//   wait                       let a turn pass
//   waituntil has NAME [N]     wait until the thing is in the inventory (at most N turns)
//   waitfor TEXT [N]           wait until the game has printed TEXT (at most N turns, 40 by default); "!!" in the output if it never came
//   pick A B C ...             the options chosen in the next conversation menus, counted from 0 or "~text" for the option that contains it (several words run to " ;"); "explore"
//                              takes what has not been said yet (after "want TEXT": an option with TEXT first); the companion selection takes a number too
//   want TEXT                  for "pick explore": an option with this text is taken as soon as the menu has one
//   keys esc|enter             the key that answers a wait of the game from here on (Escape leaves a puzzle)
//   ?                          what is here and in the inventory
//   shotwaits PREFIX           writes PREFIX_1.ppm, PREFIX_2.ppm ... the screen at every wait from here on ("shotwaits -" stops)
//   shot FILE.ppm              writes the screen; "shotwait FILE.ppm" does so at the first wait of the next command (a picture shown until a click)
//   repeat N [until here NAME | until text TEXT] ... end    the lines between run up to N times (the loop ends when the thing is in the room, or the last answer had the text)
//   if text TEXT               the next line runs only if the last answer had the text
//   expect score N | room N | has NAME | lacks NAME | text SUBSTRING | quit | noquit      a check (the number of failed checks is the exit code)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <functional>
#include <string>
#include <vector>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"
#include "xanth/verbs.h"

namespace {

std::string lower(std::string t) {
	for (size_t i = 0; i < t.size(); i++)
		t[i] = (char)tolower((unsigned char)t[i]);
	return t;
}

struct Driver : Xanth::InputSource {
	int key;                      // the answer to a wait
	long waits;                   // waits of the current command
	bool stuck;
	Driver() : key(0x0D), waits(0), stuck(false) {}
	std::function<void()> onFirstWait;           // (set for one command) called at the first wait: the screen as the player sees it then
	std::function<void()> onEveryWait;           // (set by "shotwaits") called at every wait
	Xanth::InputEvent answer(bool timed = false) {
		Xanth::InputEvent e;
		if (onEveryWait)
			onEveryWait();
		if (onFirstWait) {
			std::function<void()> f;
			f.swap(onFirstWait);
			f();
		}
		if (++waits > 300000) {     // a loop that never ends: the input ends
			stuck = true;
			e.type = Xanth::InputEvent::Quit;
			return e;
		}
		if (key == 0x1B) {                         // (leaving a puzzle: it polls with timed waits, and Escape comes now and then)
			if (waits % 40 == 0) {
				e.type = Xanth::InputEvent::Key;
				e.key = 0x1B;
			} else if (timed) {
				e.type = Xanth::InputEvent::Timeout;
			} else {
				e.type = Xanth::InputEvent::Key;
				e.key = 0x0D;
			}
			return e;
		}
		e.type = Xanth::InputEvent::Key;
		e.key = key;
		return e;
	}
	virtual Xanth::InputEvent wait() { return answer(); }
	virtual Xanth::InputEvent wait(unsigned) { return answer(true); }
};

} // namespace

int main(int argc, char **argv) {
	if (argc < 3) {
		printf("usage: xanth_walk <game folder> <script>\n");
		return 2;
	}
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!gf.setFolder(argv[1]) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("cannot read the game files in %s\n", argv[1]);
		return 1;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Xanth::Interface ui(game, display);
	ui.setSaveFiles(NULL);
	Driver driver;
	display.setInput(&driver);
	Xanth::Display::Trace trace;
	std::deque<std::string> picks;               // numbers, or ~text (the option that contains it), or "explore" (see below)
	std::vector<std::string> chosen;             // the options chosen in this conversation (for "explore")
	bool explore = false;
	std::string want;                            // with "explore": an option containing this is taken as soon as there is one
	const bool showMenus = getenv("XANTH_WALK_MENUS") != NULL;           // the options of every menu (to write the "pick" lines)
	trace.menu = [&](const std::vector<std::string> &options, int initial) {
		if (driver.onEveryWait)
			driver.onEveryWait();                       // (a menu is a wait too: the screen shows what was said before it)
		if (showMenus)
			for (size_t i = 0; i < options.size(); i++)
				printf("      menu %d: %s\n", (int)i, options[i].c_str());
		auto wanted = [&](const std::string &o) {            // "want a|b": an option with a or b in it
			std::string lo = lower(o);
			for (size_t from = 0; from <= want.size() && !want.empty();) {
				size_t bar = want.find('|', from);
				std::string alt = want.substr(from, bar == std::string::npos ? std::string::npos : bar - from);
				if (!alt.empty() && lo.find(alt) != std::string::npos)
					return true;
				if (bar == std::string::npos)
					break;
				from = bar + 1;
			}
			return false;
		};
		auto has = [&](const std::string &o) {
			for (size_t k = 0; k < chosen.size(); k++)
				if (chosen[k] == o)
					return true;
			return false;
		};
		if (!picks.empty()) {
			std::string p = picks.front();
			picks.pop_front();
			if (p == "explore") {
				explore = true;
				chosen.clear();
			} else if (!p.empty() && p[0] == '~') {
				for (size_t i = 0; i < options.size(); i++)
					if (lower(options[i]).find(p.substr(1)) != std::string::npos)
						return (int)i;
				printf("   !! no option with \"%s\"\n", p.c_str() + 1);
				return initial < 0 ? 0 : initial;
			} else {
				return atoi(p.c_str());
			}
		}
		if (explore) {                                  // what has not been said yet in this conversation (the wanted option first)
			for (int pass = 0; pass < 2; pass++)
				for (size_t i = 0; i < options.size(); i++)
					if ((pass == 1 || wanted(options[i])) && !has(options[i])) {
						chosen.push_back(options[i]);
						return (int)i;
					}
			return 0;
		}
		return initial < 0 ? 0 : initial;
	};
	trace.companion = [&](const int *, int) {
		if (picks.empty())
			return 0;
		std::string p = picks.front();
		picks.pop_front();
		return atoi(p.c_str());
	};
	display.setTrace(&trace);
	if (getenv("XANTH_WALK_VOICE")) {             // (the speech of the CD: its tracks are known, nothing is played)
		display.enableMusic(true);
		if (display.voiceAvailable())
			game.state.v.voice_on = 1;
	}
	ui.start();

	FILE *script = fopen(argv[2], "rb");
	if (!script) {
		printf("cannot read %s\n", argv[2]);
		return 1;
	}
	int step = 1, failures = 0;
	std::string lastText;            // what the last command printed
	Xanth::Game &g = game;

	// one command: the turn runs, the text it printed is returned
	auto run = [&](const std::string &label, int verb, int dobj, int iobj) {
		trace.text.clear();
		driver.waits = 0;
		g.setSeed(12345u + (unsigned)step * 7919u);
		ui.command(verb, dobj, iobj);
		std::string text;
		for (size_t i = 0; i < trace.text.size(); i++) {
			const std::string &t = trace.text[i];
			if (!text.empty() && t.compare(0, 2, "> ") != 0 && !(text.size() && text[text.size() - 1] == '|') && (t[0] == ' ' || t[0] == '.' || t[0] == ','))
				text += t;
			else
				text += (text.empty() ? "" : " | ") + t;
		}
		printf("%d [room %u] %s -> %s%s\n", step, (unsigned)g.state.v.current_room, label.c_str(), text.c_str(), driver.stuck ? " (!! the game never asked for the player again)" : "");
		step++;
		lastText = lower(text);
		return text;
	};

	// the barrow maze is a grid (row flag_852AA, column flag_852AC); "mazemap" walks all of it (a depth-first search with the real moves) and remembers what each cell says,
	// "mazeto R C" then walks the shortest way to a cell of that map
	struct Cell {
		int exits[9];                       // the neighbour of each compass direction (by row * 100 + column), -1 = none
		std::string text;
	};
	std::map<int, Cell> maze;
	auto mazeNow = [&]() { return (int)g.state.v.flag_852AA_exit_fn_12 * 100 + (int)g.state.v.flag_852AC_exit_fn_12; };
	std::function<void()> mazeExplore = [&]() {
		const int here = mazeNow();
		static const int dirs[4] = {1, 3, 5, 7};
		for (int k = 0; k < 4; k++) {
			const int d = dirs[k];
			if (maze[here].exits[d] != -1)
				continue;
			const unsigned room = (unsigned)g.state.v.current_room;
			std::string text = run("go " + std::to_string(d), 0x51, d, 0);
			const int there = mazeNow();
			if (there == here || (unsigned)g.state.v.current_room != room) {          // a wall (or a way out of the maze)
				maze[here].exits[d] = -2;
				if ((unsigned)g.state.v.current_room != room) {
					printf("   (left the maze towards room %u)\n", (unsigned)g.state.v.current_room);
					return;
				}
				continue;
			}
			maze[here].exits[d] = there;
			const bool fresh = maze.find(there) == maze.end();
			if (fresh) {
				Cell c;
				for (int i = 0; i < 9; i++)
					c.exits[i] = -1;
				c.text = text;
				maze[there] = c;
			}
			maze[there].exits[(d + 3) % 8 + 1] = here;          // (the way back)
			if (fresh)
				mazeExplore();
			run("go " + std::to_string((d + 3) % 8 + 1), 0x51, (d + 3) % 8 + 1, 0);       // back
		}
	};
	std::vector<std::string> lines;
	for (char buf[512]; fgets(buf, sizeof(buf), script);)
		lines.push_back(buf);
	struct Loop {
		size_t start;
		int left;
		std::string until;                    // "here NAME" or "text TEXT": the loop ends as soon as it holds
	};
	std::vector<Loop> loops;
	for (size_t pc = 0; pc < lines.size() && !ui.quitRequested() && !driver.stuck;) {
		std::string line = lines[pc++];
		while (!line.empty() && (line[line.size() - 1] == 10 || line[line.size() - 1] == 13 || line[line.size() - 1] == 32))
			line.erase(line.size() - 1);
		if (line.empty() || line[0] == '#')
			continue;
		const std::string l = lower(line);
		// things of the room and the inventory, for the names
		auto things = [&]() {
			std::vector<int> t;
			for (int root = 0; root < 2; root++)
				g.walkContents(root ? 1 : g.state.v.current_room, true, [&](int o) {
					if (o != 1 && g.state.objects.type(o) != 1)
						t.push_back(o);
					return false;
				});
			return t;
		};
		auto find = [&](const std::string &phrase) {
			if (phrase.empty())
				return 0;
			if (phrase[0] == '#')
				return atoi(phrase.c_str() + 1);
			std::string ph = phrase.compare(0, 4, "the ") == 0 ? phrase.substr(4) : phrase;
			std::vector<int> t = things();
			for (size_t i = 0; i < t.size(); i++)
				if (lower(g.objectName(t[i])) == ph || lower(names.name(g.state.objects.nameOffset(t[i]))) == ph || lower(names.name(g.state.objects.altNameOffset(t[i]))) == ph)
					return t[i];
			for (size_t i = 0; i < t.size(); i++)
				if (lower(g.objectName(t[i])).find(ph) != std::string::npos || lower(names.name(g.state.objects.nameOffset(t[i]))).find(ph) != std::string::npos)
					return t[i];
			printf("   !! no thing \"%s\" here\n", ph.c_str());
			failures++;
			return 0;
		};
		auto nameOf = [&](int o) { return lower(g.objectName(o)); };
		if (l == "mazemap") {
			Cell c;
			for (int i = 0; i < 9; i++)
				c.exits[i] = -1;
			maze.clear();
			printf("   maze start %d,%d\n", mazeNow() / 100, mazeNow() % 100);
			maze[mazeNow()] = c;
			mazeExplore();
			printf("   the maze has %d cells:\n", (int)maze.size());
			for (std::map<int, Cell>::iterator it = maze.begin(); it != maze.end(); ++it)
				printf("   cell %d,%d exits %d%d%d%d: %.160s\n", it->first / 100, it->first % 100, it->second.exits[1] >= 0, it->second.exits[3] >= 0, it->second.exits[5] >= 0, it->second.exits[7] >= 0, it->second.text.c_str());
		} else if (l.compare(0, 7, "mazeto ") == 0) {
			int r = 0, cc = 0;
			sscanf(l.c_str() + 7, "%d %d", &r, &cc);
			const int goal = r * 100 + cc;
			std::map<int, std::pair<int, int> > from;          // cell -> (previous cell, direction)
			std::deque<int> todo;
			todo.push_back(mazeNow());
			from[mazeNow()] = std::make_pair(-1, 0);
			while (!todo.empty() && !from.count(goal)) {
				const int c = todo.front();
				todo.pop_front();
				for (int d = 1; d <= 7; d += 2)
					if (maze[c].exits[d] >= 0 && !from.count(maze[c].exits[d])) {
						from[maze[c].exits[d]] = std::make_pair(c, d);
						todo.push_back(maze[c].exits[d]);
					}
			}
			if (!from.count(goal)) {
				printf("   !! no way to %d,%d in the map\n", r, cc);
				failures++;
			} else {
				std::vector<int> path;
				for (int c = goal; from[c].first >= 0; c = from[c].first)
					path.push_back(from[c].second);
				for (size_t i = path.size(); i-- > 0;)
					run("go " + std::to_string(path[i]), 0x51, path[i], 0);
			}
		} else if (l.compare(0, 4, "msg ") == 0) {                 // "msg BLOCK FIRST [LAST]" (decimal): the game's own messages, to check what an option or line should say
			int b = 0, f = 0, e = -1;
			sscanf(l.c_str() + 4, "%d %d %d", &b, &f, &e);
			if (e < f)
				e = f;
			for (int i = f; i <= e; i++)
				printf("   msg %d.%d: %s\n", b, i, messages.string(0xF0000000u | ((unsigned)b << 16) | (unsigned)i).c_str());
		} else if (l.compare(0, 8, "if text ") == 0) {              // "if text TEXT": the next line runs only if the last answer had the text
			if (lastText.find(l.substr(8)) == std::string::npos)
				pc++;
		} else if (l.compare(0, 7, "repeat ") == 0) {            // "repeat N [until here NAME | until text TEXT]" ... "end": the lines between run up to N times
			Loop lp;
			lp.start = pc;
			lp.left = atoi(l.c_str() + 7);
			size_t u = l.find(" until ");
			if (u != std::string::npos)
				lp.until = l.substr(u + 7);
			loops.push_back(lp);
		} else if (l == "end") {
			if (loops.empty())
				continue;
			Loop &lp = loops.back();
			bool done = --lp.left <= 0;
			if (!done && lp.until.compare(0, 5, "here ") == 0) {
				const std::string ph = lp.until.substr(5);
				for (int o = 1; o <= g.state.objects.count() && !done; o++)
					if (lower(g.objectName(o)).find(ph) != std::string::npos && g.state.objects.location(o) == (int)g.state.v.current_room)
						done = true;
			} else if (!done && lp.until.compare(0, 5, "text ") == 0) {
				done = lastText.find(lp.until.substr(5)) != std::string::npos;
			}
			if (done)
				loops.pop_back();
			else
				pc = lp.start;
		} else if (l.compare(0, 5, "find ") == 0) {       // every object whose name has this text, with its number and parent
			for (int o = 1; o <= g.state.objects.count(); o++)
				if (lower(g.objectName(o)).find(l.substr(5)) != std::string::npos)
					printf("   %d=%s [t%d, in %d, handler %d]\n", o, g.objectName(o).c_str(), (int)g.state.objects.type(o), (int)g.state.objects.location(o), g.state.objects.handlerIndex(o));
		} else if (l == "??") {                       // every object of the room with its type and parent (to find the hidden ones)
			printf("   all (room %u):", (unsigned)g.state.v.current_room);
			g.walkContents(g.state.v.current_room, true, [&](int o) {
				printf(" %d=%s[t%d]", o, g.objectName(o).c_str(), (int)g.state.objects.type(o));
				return false;
			});
			printf("\n");
		} else if (l == "?") {
			printf("   here (room %u):", (unsigned)g.state.v.current_room);
			for (int root = 0; root < 2; root++)
				g.walkContents(root ? 1 : g.state.v.current_room, false, [&](int o) {
					if (o != 1 && g.state.objects.type(o) != 1)
						printf(" %s%d=%s", root ? "inv:" : "", o, g.objectName(o).c_str());
					return false;
				});
			printf("\n");
		} else if (l.compare(0, 5, "pick ") == 0) {
			picks.clear();
			explore = false;
			want.clear();
			for (const char *q = l.c_str() + 5; *q;) {
				if (*q == '~') {                           // ~text runs to the next " ;" or the end: "pick ~fairy nuff ;3"
					const char *e = strstr(q, " ;");
					std::string t = e ? std::string(q, e - q) : std::string(q);
					picks.push_back(t);
					q += t.size();
					if (e)
						q += 2;
				} else {
					std::string t;
					while (*q && *q != ' ')
						t += *q++;
					picks.push_back(t);
				}
				while (*q == ' ')
					q++;
			}
		} else if (l.compare(0, 5, "want ") == 0) {         // "want fairy": with "pick explore", an option with this text is taken first
			want = l.substr(5);
		} else if (l.compare(0, 5, "keys ") == 0) {
			driver.key = l.compare(5, 3, "esc") == 0 ? 0x1B : 0x0D;
		} else if (l.compare(0, 9, "shotwait ") == 0) {      // the screen at the first wait of the next command (a picture shown until a click)
			const std::string file = line.substr(9);
			driver.onFirstWait = [&display, file]() {
				Legend::Surface shown;
				display.render(shown);
				shown.savePpm(file.c_str());
			};
		} else if (l.compare(0, 10, "shotwaits ") == 0) {     // a screen at every wait from here on: PREFIX_1.ppm, PREFIX_2.ppm ... ("shotwaits -" stops)
			const std::string prefix = line.substr(10);
			if (prefix == "-") {
				driver.onEveryWait = nullptr;
			} else {
				int *count = new int(0);
				driver.onEveryWait = [&display, prefix, count]() {
					Legend::Surface shown;
					display.render(shown);
					shown.savePpm((prefix + "_" + std::to_string(++*count) + ".ppm").c_str());
				};
			}
		} else if (l.compare(0, 5, "shot ") == 0) {
			Legend::Surface shown;
			display.render(shown);
			shown.savePpm(line.substr(5).c_str());
		} else if (l.compare(0, 7, "expect ") == 0) {
			const std::string what = l.substr(7);
			bool ok = true;
			std::string shown;
			if (what.compare(0, 6, "score ") == 0) {
				ok = (int)g.state.v.score == atoi(what.c_str() + 6);
				shown = "score is " + std::to_string((int)g.state.v.score);
			} else if (what.compare(0, 5, "room ") == 0) {
				ok = (int)g.state.v.current_room == atoi(what.c_str() + 5);
				shown = "room is " + std::to_string((int)g.state.v.current_room);
			} else if (what.compare(0, 4, "has ") == 0 || what.compare(0, 6, "lacks ") == 0) {
				const bool wantHas = what[0] == 'h';
				std::string ph = what.substr(wantHas ? 4 : 6);
				bool has = false;
				if (ph[0] == '#')
					has = g.object_parent_is(atoi(ph.c_str() + 1), 1) != 0;
				else
					g.walkContents(1, false, [&](int o) {
						if (o != 1 && g.state.objects.type(o) != 1 && nameOf(o).find(ph) != std::string::npos)
							has = true;
						return false;
					});
				ok = has == wantHas;
			} else if (what.compare(0, 5, "text ") == 0) {
				ok = lastText.find(what.substr(5)) != std::string::npos;
			} else if (what == "quit") {
				ok = ui.quitRequested();
			} else if (what == "noquit") {
				ok = !ui.quitRequested();
			}
			if (!ok) {
				printf("   !! expected %s%s%s\n", what.c_str(), shown.empty() ? "" : ": ", shown.c_str());
				failures++;
			}
		} else if (l.compare(0, 10, "waituntil ") == 0) {       // "waituntil has NAME [N]": wait until the thing is in the inventory
			std::string what = l.substr(10);
			int most = 40;
			size_t sp = what.rfind(' ');
			if (sp != std::string::npos && atoi(what.c_str() + sp + 1) > 0) {
				most = atoi(what.c_str() + sp + 1);
				what.erase(sp);
			}
			if (what.compare(0, 4, "has ") == 0)
				what.erase(0, 4);
			auto holds = [&]() {
				bool has = false;
				g.walkContents(1, false, [&](int o) {
					if (o != 1 && g.state.objects.type(o) != 1 && nameOf(o).find(what) != std::string::npos)
						has = true;
					return false;
				});
				return has;
			};
			int n = 0;
			for (; n < most && !holds() && !ui.quitRequested(); n++)
				run("wait (until " + what + ")", 80, 0, 0);
			if (!holds()) {
				printf("   !! no %s after %d turns\n", what.c_str(), most);
				failures++;
			}
		} else if (l.compare(0, 8, "waitfor ") == 0) {
			std::string what = l.substr(8);
			int most = 40;
			size_t sp = what.rfind(' ');
			if (sp != std::string::npos && atoi(what.c_str() + sp + 1) > 0) {
				most = atoi(what.c_str() + sp + 1);
				what.erase(sp);
			}
			bool seen = false;
			for (int n = 0; n < most && !seen && !ui.quitRequested(); n++) {
				run("wait (for " + what + ")", 80, 0, 0);
				seen = lastText.find(what) != std::string::npos;
			}
			if (!seen) {
				printf("   !! \"%s\" never came in %d turns\n", what.c_str(), most);
				failures++;
			}
		} else if (l.compare(0, 3, "go ") == 0 && l.size() > 3 && isdigit((unsigned char)l[3])) {
			run(line, 0x51, atoi(l.c_str() + 3), 0);
		} else if (l == "wait") {
			run(line, 80, 0, 0);
		} else {
			size_t best = 0;
			const Xanth::VerbInfo *bi = NULL;
			for (int id = 1; id < 100; id++) {
				const Xanth::VerbInfo *vi = Xanth::findVerb(id);
				if (!vi)
					continue;
				std::string n = lower(vi->name);
				if (n.size() > best && l.compare(0, n.size(), n) == 0 && (l.size() == n.size() || l[n.size()] == ' ')) {
					best = n.size();
					bi = vi;
				}
			}
			if (!bi) {
				printf("   !! no verb in \"%s\"\n", line.c_str());
				failures++;
				continue;
			}
			std::string rest = best < l.size() ? l.substr(best + 1) : "", second;
			if (bi->objects == 2) {
				std::vector<std::string> preps;
				if (bi->preposition)
					preps.push_back(std::string(" ") + lower(bi->preposition) + " ");
				static const char *kAlt[] = {" in ", " into ", " on ", " onto ", " to ", " with ", " at ", " from ", " under ", " over ", " through "};
				for (size_t k = 0; k < sizeof(kAlt) / sizeof(kAlt[0]); k++)
					preps.push_back(kAlt[k]);
				for (size_t k = 0; k < preps.size(); k++) {
					size_t at = rest.find(preps[k]);
					if (at != std::string::npos) {
						second = rest.substr(at + preps[k].size());
						rest = rest.substr(0, at);
						break;
					}
				}
			}
			int dobj = bi->objects == 0 ? 0 : find(rest);
			int iobj = find(second);
			run(line, bi->id, dobj, iobj);
		}
	}
	fclose(script);
	if (driver.stuck)
		failures++;
	printf("%d steps, score %d, room %u, %s, %d problems\n", step - 1, (int)g.state.v.score, (unsigned)g.state.v.current_room, ui.quitRequested() ? "the game ended" : "the game goes on", failures);
	return failures > 0 ? 1 : 0;
}
