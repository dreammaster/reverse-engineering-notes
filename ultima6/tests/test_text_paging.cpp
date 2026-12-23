// The "more" pause of the text windows (scroll_put_char with flag 0x10, scroll_print_wrapped's '*'): a window holds what follows once it has completed as many lines as it has rows since
// the last input, a book's '*' waits, and only Space, Enter, Escape or a button go on. A long book is read with Look in Ultima VI.
#include "engine/backend.h"
#include "engine/framebuffer.h"
#include "ultima6/session.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace Ultima6;
using namespace ::Ultima6::Ultima6;

static int failures;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, what); ++failures; } } while (0)

static std::string join(const TextWindow &w) {
	std::string s;
	for (const std::string &l : w.lines())
		s += l + "|";
	return s;
}

static void window() {
	TextWindow w(22, 14, 17, 10);
	w.setPaging(true);
	w.inputTaken();
	for (int i = 1; i <= 9; ++i)
		w.print("line " + std::to_string(i) + "\n");
	CHECK(!w.paused(), "nine lines and the empty one do not wait");
	w.print("line 10");
	CHECK(!w.paused(), "a line not yet completed does not wait");
	w.print("\n");
	CHECK(w.paused(), "the tenth line completed waits");
	CHECK(w.lines().back().empty() && w.lines()[8] == "line 9", "the tenth line is not drawn yet");
	for (int i = 11; i <= 30; ++i)
		w.print("line " + std::to_string(i) + "\n");
	w.inputTaken(); // (no input counts while waiting)
	w.resume();
	CHECK(w.paused() && w.lines()[8] == "line 18", "nine more lines to the next page");
	w.resume();
	CHECK(w.paused() && w.lines()[8] == "line 27", "and nine more");
	w.resume();
	CHECK(!w.paused() && w.lines()[8] == "line 30", "the rest");

	// words that wrap count as lines, and none is lost
	TextWindow n(22, 14, 17, 10), m(22, 14, 17, 200);
	n.setPaging(true);
	std::string text;
	for (int i = 0; i < 90; ++i)
		text += "word" + std::to_string(i) + " ";
	n.print(text);
	m.print(text);
	std::string seen;
	size_t top = 0;
	int pages = 0;
	while (n.paused()) {
		for (size_t i = top; i + 1 < n.lines().size(); ++i)
			seen += n.lines()[i] + "|";
		n.resume();
		top = 0;
		++pages;
		if (n.paused())
			top = 0;
		if (pages > 20)
			break;
	}
	CHECK(pages >= 2, "a long text waits more than once");
	CHECK(n.lines().back() == m.lines().back(), "the text ends as it would without waiting");

	// '*': a page break wherever it is, the line goes on after it
	TextWindow s(22, 14, 17, 10);
	s.setPaging(true);
	s.print(std::string("one") + (char)TextWindow::MARK_PAGE + " two");
	CHECK(s.paused() && join(s) == "one|" && s.wantsMore(), "'*' waits");
	s.resume();
	CHECK(!s.paused() && join(s) == "one two|", "and goes on");
	s.setPaging(false);
	s.print(std::string("a") + (char)TextWindow::MARK_PAGE + "b");
	CHECK(!s.paused() && s.lines().back() == "b", "without paging it is a new line");
}

static void book() {
	World *wp = new World;
	World &w = *wp;
	if (!w.load("u6/game")) {
		std::printf("skip u6 (no game data)\n");
		delete wp;
		return;
	}
	w.objects.reserve(w.objects.size() + 16);
	int longest = 1;
	for (int i = 1; i <= 128; ++i)
		if (w.bookText(i).size() > w.bookText(longest).size())
			longest = i;
	Game g(w);
	g.setPaging(true);
	std::vector<int> here; // a place with nothing around: the Avatar goes there, the book beside him
	bool open = false;
	for (int r = 2; r < 60 && !open; ++r)
		for (int dx = -r; dx <= r && !open; ++dx) {
			open = true;
			for (int j = -1; j <= 2 && open; ++j)
				for (int i = -1; i <= 3 && open; ++i) {
					w.objectsAt(g.x + dx + i, g.y + r + j, g.z, here);
					open = here.empty() && w.flags.flags1[w.map.tile(g.z, g.x + dx + i, g.y + r + j) & 0x7FF] == 0;
				}
			if (open) {
				w.moveObject(w.actorObject(w.actors.partyRoster[0]), g.x + dx, g.y + r, g.z);
				g.x += dx;
				g.y += r;
			}
		}
	CHECK(open, "open ground");
	World::Obj o = w.objects[w.actorObject(w.actors.partyRoster[0])];
	o.status = 0;
	o.actor = -1;
	o.parent = -1;
	o.type = 0x97;
	o.frame = 0;
	o.quantity = 1;
	o.quality = (uint8_t)longest;
	o.x = (uint16_t)(g.x + 1);
	o.y = (uint16_t)g.y;
	o.z = (uint8_t)g.z;
	w.objects.push_back(o);
	w.addToMap((int)w.objects.size() - 1);
	const int x0 = g.x, y0 = g.y;
	g.handleKey('L');
	g.handleKey(KEY_RIGHT);
	g.handleKey(KEY_ENTER);
	CHECK(g.textWaiting(), "a long book waits");
	if (!g.textWaiting())
		for (const std::string &l : g.log)
			std::printf("  log: %s\n", l.c_str());
	static Framebuffer fb;
	g.render(fb);
	if (const char *out = std::getenv("SHOTS"))
		fb.savePng((std::string(out) + "/more.png").c_str(), 2);
	const std::string before = join(g.scroll);
	g.handleKey('x');
	g.handleKey(KEY_RIGHT);
	CHECK(g.textWaiting() && join(g.scroll) == before && g.x == x0 && g.y == y0, "other keys do nothing");
	int pages = 0;
	while (g.textWaiting() && pages < 100) {
		g.handleKey(pages % 3 == 0 ? ' ' : pages % 3 == 1 ? KEY_ENTER : KEY_ESC);
		++pages;
	}
	CHECK(pages >= 2 && !g.textWaiting(), "Space, Enter and Escape go on to the end");
	CHECK(!g.scroll.lines().empty() && g.scroll.lines().back() == ">", "the prompt comes last");
	std::printf("book %d (%zu characters): %d pages\n", longest, w.bookText(longest).size(), pages);
	delete wp;
}

int main() {
	window();
	book();
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
