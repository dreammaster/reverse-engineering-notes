/* Books with pages to turn (original: 0x59170 - 0x5AA20). */
#ifndef DGATE_SCREENS_BOOK_H
#define DGATE_SCREENS_BOOK_H

#include "dgate/screens/special.h"

namespace DGate {

class BookScreen : public SpecialScreen {
public:
	explicit BookScreen(MainScreen &main) : SpecialScreen(main) {}
	/** page: opened there at once, or -1: at its cover. Returns the page the player has seen last, -1 = the cover. */
	int run(int book, int page);

private:
	enum { kLeaves = 19 };
	/** One entry of the list of a book: a text of one page or more, blank pages, a picture. */
	struct Page {
		std::string control;             // what is special about it, see turn(); empty = nothing
		std::string text;
	};

	std::string entry(uint32 id) const;
	/** Divides the texts into pages. */
	void makePages(uint32 list);
	/** The cover, a film of it as it is opened. */
	void openCover(int picture, int openPicture, const std::string &film);
	/** Writes on the right page. */
	void write(Screen &screen, const std::string &text);

	bool isLast() const { return _page + 1 >= (int)_pages.size(); }
	void turn(bool forward);
	/** So many leaves turn, two of them at the same time, and there is a picture on the page then, or -1. */
	void turnLeaves(bool forward, int count, int picture, int x, int y);
	void pageRead();

	int _book = 0, _page = -1;
	std::vector<Page> _pages;
	Picture _leaves[kLeaves];            // the left page, and a leaf as it is turned from right to left
};

} // namespace DGate

#endif
