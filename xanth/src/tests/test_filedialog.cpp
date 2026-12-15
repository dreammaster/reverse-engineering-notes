// The Save Game / Restore Game dialog: the keys and clicks that choose, name and delete a saved game, and what the dialog returns.
// Environment: XANTH_DATA (game files; skipped without).
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

#include "common/files.h"
#include "xanth/display.h"

static int g_failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		printf("FAIL: %s\n", what);
		g_failures++;
	}
}

/** The player: what is queued comes first; then the window is closed. */
struct Player : Xanth::InputSource {
	std::deque<Xanth::InputEvent> events;
	bool text = false, starved = false;                  // (starved: the dialog waited for something that was not there)
	virtual bool setReleaseEvents(bool) { return true; }
	void key(int k) {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Key;
		e.key = k;
		events.push_back(e);
	}
	void type(const char *s) {
		for (; *s; s++)
			key((unsigned char)*s);
	}
	void idle() {                                        // (a moment passes: what a button that was pressed waits for)
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		events.push_back(e);
	}
	void click(int x, int y) {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Click;
		e.key = 1;
		e.x = x;
		e.y = y;
		events.push_back(e);
	}
	virtual bool setTextEvents(bool on) {
		text = on;
		return true;
	}
	Xanth::InputEvent next(Xanth::InputEvent::Type idle) {
		Xanth::InputEvent e;
		if (!events.empty()) {
			e = events.front();
			events.pop_front();
			return e;
		}
		e.type = idle;
		return e;
	}
	virtual Xanth::InputEvent wait() {
		starved = starved || events.empty();
		return next(Xanth::InputEvent::Quit);
	}
	virtual Xanth::InputEvent wait(unsigned) { return next(Xanth::InputEvent::Timeout); }
};

static std::vector<Xanth::Display::SaveEntry> saves() {
	std::vector<Xanth::Display::SaveEntry> list;
	const int numbers[] = {5, 3, 0};
	const char *names[] = {"Cave", "Bridge", "Alpha"};
	for (int i = 0; i < 3; i++) {
		Xanth::Display::SaveEntry e;
		e.number = numbers[i];
		e.name = names[i];
		list.push_back(e);
	}
	return list;
}

int main() {
	const char *dir = getenv("XANTH_DATA");
	Common::GameFiles gf;
	if (!dir || !gf.setFolder(dir)) {
		printf("test_filedialog: XANTH_DATA not set, skipped\n");
		return 0;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("test_filedialog: cannot load the interface pictures and fonts\n");
		return 1;
	}
	Player p;
	display.setInput(&p);
	std::vector<int> removed;
	auto remove = [&](int n) {
		removed.push_back(n);
		return true;
	};
	std::string name;
	const int kYes[2] = {160, 96}, kNo[2] = {160, 112};       // (the buttons of the question that comes over the dialog)
	const int kOk[2] = {60, 170}, kCancel[2] = {250, 170};

	// nothing saved: Restore does not even ask
	p.key(13);
	check(display.fileDialog(true, std::vector<Xanth::Display::SaveEntry>(), name, remove) == -1, "restore with nothing saved");
	check(p.events.size() == 1 && !p.text, "restore with nothing saved leaves the events and the text mode alone");
	p.events.clear();

	// Escape and the Cancel button give up
	p.key(27);
	check(display.fileDialog(false, saves(), name, remove) == -1, "escape cancels");
	p.click(kCancel[0], kCancel[1]);
	check(display.fileDialog(true, saves(), name, remove) == -1, "cancel button");
	check(!p.text, "the text mode ends with the dialog");

	// a new name: the next number after the newest
	p.type("Hi there");
	p.key(13);
	p.starved = false;
	check(display.fileDialog(false, saves(), name, remove) == 6 && name == "Hi there", "a new name is saved as the number after the newest");
	check(!p.starved, "Enter ends the dialog (it does not wait for the button to be let go)");

	// Backspace edits what is typed; Escape takes the line back (the field shows the entry again) and the dialog goes on
	p.type("Abc");
	p.key(8);
	p.type("d");
	p.key(13);
	check(display.fileDialog(false, saves(), name, remove) == 6 && name == "Abd", "backspace");
	p.type("zzz");
	p.key(27);
	p.key(27);
	check(display.fileDialog(false, saves(), name, remove) == -1, "escape in the field takes the line back, the next one leaves");

	// the name of an entry (in any letter case) is that entry: asked about, and saved over its file
	p.type("BRIDGE");
	p.key(13);
	p.idle();
	p.click(kYes[0], kYes[1]);
	removed.clear();
	check(display.fileDialog(false, saves(), name, remove) == 6 && removed.size() == 1 && removed[0] == 3, "saving over an older entry removes it and takes the next number");
	p.type("cave");
	p.key(13);
	p.idle();
	p.click(kYes[0], kYes[1]);
	removed.clear();
	check(display.fileDialog(false, saves(), name, remove) == 5 && removed.empty(), "saving over the newest keeps its number");
	p.type("cave");
	p.key(13);
	p.idle();
	p.click(kNo[0], kNo[1]);
	p.key(27);
	check(display.fileDialog(false, saves(), name, remove) == -1, "no to the question goes back to the dialog");

	// Ok with nothing typed: the entry that is selected
	p.key(0x150);
	p.key(0x150);
	p.key(13);
	check(display.fileDialog(true, saves(), name, remove) == 0 && name == "Alpha", "down, down, Ok in Restore");
	p.key(0x14F);
	p.key(0x147);
	p.key(0x151);
	p.key(0x148);
	p.key(13);
	check(display.fileDialog(true, saves(), name, remove) == 3, "end, home, page down, up");
	p.click(100, 72 + 8 * 2 + 3);
	p.click(100, 72 + 8 * 2 + 3);
	check(display.fileDialog(true, saves(), name, remove) == 0, "a double click on an entry takes it");
	p.click(100, 72 + 8 + 3);
	p.click(kOk[0], kOk[1]);
	check(display.fileDialog(true, saves(), name, remove) == 3, "a click on an entry and Ok");

	// typing in Restore selects the entry that starts so; a letter that starts no entry is not taken
	p.type("b");
	p.key(13);
	check(display.fileDialog(true, saves(), name, remove) == 3, "typing the start of a name");
	p.type("qa");
	p.key(13);
	check(display.fileDialog(true, saves(), name, remove) == 0 && name == "Alpha", "a letter that matches nothing is left out");

	// Delete: asked about; the dialog starts again without the entry
	p.key(0x150);
	p.key(0x120);
	p.idle();
	p.click(kYes[0], kYes[1]);
	p.key(0x147);
	p.key(0x150);
	p.key(13);
	removed.clear();
	check(display.fileDialog(true, saves(), name, remove) == 0 && removed.size() == 1 && removed[0] == 3, "delete");
	p.key(0x120);
	p.idle();
	p.click(kNo[0], kNo[1]);
	p.key(27);
	removed.clear();
	check(display.fileDialog(true, saves(), name, remove) == -1 && removed.empty(), "no to delete keeps the file");

	if (g_failures)
		printf("test_filedialog: %d failures\n", g_failures);
	else
		printf("test_filedialog: ok\n");
	return g_failures ? 1 : 0;
}
