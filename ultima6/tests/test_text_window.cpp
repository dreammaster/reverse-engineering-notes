// The word wrapping of the message window with the proportional font of Martian Dreams and Savage Empire: a call wraps only what it printed itself (compared with the running originals:
// "with bare hands-" and then "what?" puts "what?" on the next line), and the fixed-width window of Ultima VI still moves the whole word.

#include "ultima6/text_window.h"

#include <cstdio>

using namespace Ultima6;
using ::Ultima6::Ultima6::TextWindow;

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		if (!(cond)) {                                                           \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
			++failures;                                                          \
		}                                                                        \
	} while (0)

int main() {
	Font font;
	font.wou = true;
	for (int c = 0; c < Font::GLYPHS; ++c)
		font.wouWidth[c] = 8;
	TextWindow w(0, 0, 8, 4); // 64 pixels: eight letters
	w.setFont(&font);
	w.print("abc def-");
	w.print("what?"); // does not fit: only the new word moves
	CHECK(w.lines().size() >= 2);
	CHECK(w.lines()[w.lines().size() - 2] == "abc def-");
	CHECK(w.lines().back() == "what?");

	TextWindow v(0, 0, 8, 4);
	v.setFont(&font);
	v.print("abc defgh"); // one call: the word that does not fit moves as a whole
	CHECK(v.lines()[v.lines().size() - 2] == "abc");
	CHECK(v.lines().back() == "defgh");

	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
