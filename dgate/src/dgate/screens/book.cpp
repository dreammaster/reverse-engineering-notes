#include "dgate/screens/book.h"

#include "legend/flic.h"

namespace DGate {

/** Books in the program: 28 bytes each, addresses there are relative to kData. */
enum : uint32 { kBooks = 0x98734, kBookSize = 28, kData = 0x80000 };
enum { kFirstLeaf = 0x4300, kRightPage = 0x4313, kRightEdge = 0x4314 };
enum { kTurnSound = 2524, kNoPageSound = 2565, kLeafTime = 35, kManyLeavesTime = 17, kCoverTime = 1000, kFilmTime = 5 * 1000 / 70 };

/** The right page starts at kSpine; to the right of kEdge the book is closed. */
enum { kSpine = 0x6A, kRight = 0x10F, kEdge = 0x129, kBottom = 199 };

/** What the first byte of an entry says. */
enum : byte { kSkipForward = 0xFF, kSkipBack = 0xFE, kPicture = 0xFD };

static uint32 number(const std::string &data, size_t at) {
	return at + 4 > data.size() ? 0 : (byte)data[at] | (byte)data[at + 1] << 8 | (byte)data[at + 2] << 16 | (uint32)(byte)data[at + 3] << 24;
}

int BookScreen::run(int book, int page) {
	_book = book;
	_page = page;
	const std::string data = _main._program.bytes(kBooks + kBookSize * (uint32)book, kBookSize);
	if (data.size() < kBookSize)
		return page;
	const int cover = (int)number(data, 16), open = (int)number(data, 20);
	const std::string film = programText(_main._program.fromProgram(kData + number(data, 24)));
	makePages(_main._program.fromProgram(kData + number(data, 0)));
	this->open();
	pageRead();
	for (int i = 0; i < kLeaves; i++)
		load(kFirstLeaf + i, _leaves[i], 1);

	if (_page >= 0 && film.empty()) {
		_page = std::min(_page, (int)_pages.size() - 1);
		Picture picture;
		if (load(open, picture) && picture.hasPalette)
			_screen.applyPicturePalette(picture.palette);
		_screen.draw(_leaves[0], 0, 0);
		for (int id : {(int)kRightPage, (int)kRightEdge}) {
			if (load(id, picture, 1))
				_screen.draw(picture, 0, 0);
		}
		if (_page >= 0)
			write(_screen, _pages[(size_t)_page].text);
	} else
		openCover(cover, open, film);
	_screen.showPalette();

	bool done = false;
	_main._pointer = MainScreen::kBusyPointer;   // until the mouse moves, as in the original
	while (!leaving() && !done) {
		Event e;
		if (!next(e))
			continue;
		const bool right = e.x >= kSpine && e.x <= kEdge;
		if (e.type == Event::kKey) {
			if (e.key == kKeyEscape)
				done = true;
			else if (e.key == kKeyLeft || e.key == kKeyRight)
				turn(e.key == kKeyRight);
		} else if (e.type == Event::kPress) {
			if (e.x > kEdge)
				done = true;
			else
				turn(right);
		} else if (e.type == Event::kMove) {
			if (right)
				_main._pointer = !isLast() || _page < 0 ? MainScreen::kForwardPointer : MainScreen::kNormalPointer;
			else
				_main._pointer = e.x < kSpine && _page != 0 ? MainScreen::kBackPointer : MainScreen::kNormalPointer;
		}
	}
	_main._pointer = MainScreen::kNormalPointer;
	close();
	return _page;
}

std::string BookScreen::entry(uint32 id) const {
	return id >> 28 == 0xF ? texts().message(id) : programText(_main._program.fromProgram(kData + id));
}

void BookScreen::makePages(uint32 list) {
	Screen scratch(kWidth, kHeight);
	std::string control;
	for (uint32 at = list; ; at += 4) {
		const std::string id = _main._program.bytes(at, 4);
		const std::string text = id.size() == 4 ? entry(number(id, 0)) : "";
		if (text.empty())
			return;
		if ((byte)text[0] >= 0x80) {
			if (control.empty())
				control = text;
			continue;
		}
		for (size_t from = 0; from < text.size();) {
			Legend::TextWindow &window = textWindow({kSpine, 0, kRight, kHeight + 7}, 16, 0);
			window.setMargins(font(16).xCenter(), font(16).yCenter());
			const size_t to = window.printPage(scratch.surface(), text, from);
			_pages.push_back({control, text.substr(from, to - from)});
			from = to;
		}
		control.clear();
	}
}

void BookScreen::write(Screen &screen, const std::string &text) {
	Legend::TextWindow &window = textWindow({kSpine, 0, kRight, kHeight + 7}, 16, 0);
	window.setMargins(font(16).xCenter(), font(16).yCenter());
	window.printPage(screen.surface(), text, 0);
	screen.touch();
}

void BookScreen::openCover(int picture, int openPicture, const std::string &film) {
	Picture closed, open;
	if (!load(openPicture, open))
		return;
	if (open.hasPalette)
		_screen.applyPicturePalette(open.palette);
	if (!logic().sceneVars().noAnimations && load(picture, closed)) {
		_screen.draw(closed, 0, 0);
		_screen.showPalette();
		const uint32 end = time() + kCoverTime;
		while (!leaving() && !isInterrupted() && (int32)(time() - end) < 0)
			pass();
		if (!film.empty())
			playFilm(film, kFilmTime);
		if (open.hasPalette)
			_screen.applyPicturePalette(open.palette);
	}
	_screen.draw(open, 0, 0);
}

/** Entries that aren't text: kSkipForward or kSkipBack and a number of blank pages that nobody stops at in this direction, and kPicture with
 *  "0x", the number of a picture, and where it is. The last may follow kSkipBack. */
void BookScreen::turn(bool forward) {
	if (forward ? isLast() : _page <= 0) {
		playSound(kNoPageSound);
		return;
	}
	const byte skip = forward ? kSkipForward : kSkipBack;
	const std::string &control = _pages[(size_t)(forward ? _page + 1 : _page)].control;
	int count = 1;
	if (control.size() > 1 && (byte)control[0] == skip)
		count = control[1] + 1;
	else if (!control.empty() && (byte)control[0] == kPicture && _page + (forward ? 2 : 1) < (int)_pages.size()) {
		// a page with a picture, and then blank ones
		const std::string &next = _pages[(size_t)(_page + (forward ? 2 : 1))].control;
		if (next.size() > 1 && (byte)next[0] == skip)
			count = next[1] + 2;
	}
	const int page = forward ? _page + count : _page - count;
	if (page < 0 || page >= (int)_pages.size())
		return;

	std::string there = _pages[(size_t)page].control;
	if (!there.empty() && (byte)there[0] == kSkipBack)
		there.erase(0, 2);
	int picture = -1, x = 0, y = 0;
	if (there.size() > 10 && (byte)there[0] == kPicture) {
		picture = (int)strtol(there.substr(3, 4).c_str(), nullptr, 16);
		x = atoi(there.substr(7, 3).c_str());
		y = atoi(there.substr(10, 3).c_str());
	}
	turnLeaves(forward, count, picture, x, y);
	if (forward ? isLast() : _page == 0)
		_main._pointer = MainScreen::kNormalPointer;
}

void BookScreen::turnLeaves(bool forward, int count, int picture, int x, int y) {
	const int page = forward ? _page + count : _page - count;
	// what is under the leaves: a blank page if there are several, and in the end the page itself
	Picture under[2], left, drawing;
	load(kRightPage, under[0], 1);
	Screen sheet(kWidth, kHeight);
	sheet.draw(under[0], 0, 0);
	sheet.draw(_leaves[0], 0, 0);
	write(sheet, _pages[(size_t)page].text);
	if (picture >= 0 && load(picture, drawing, 1)) {
		sheet.draw(drawing, x, y);
		if (x < kSpine)
			left = sheet.grab({x, 0, kSpine - 1, kBottom});
	}
	under[count > 1 ? 1 : 0] = sheet.grab({kSpine, 0, kRight, kBottom});

	if (logic().sceneVars().noAnimations) {
		playSound(kTurnSound);
		_screen.draw(sheet.grab({0, 0, kRight, kBottom}), 0, 0);
		_page = page;
		pageRead();
		return;
	}

	struct Leaf {
		int frame;                       // -1 = isn't turning
		int x, width;
		bool right;                      // of the spine
	} leaves[2] = {{-1, 0, 0, false}, {-1, 0, 0, false}};
	const int leafTime = count > 1 ? kManyLeavesTime : kLeafTime, step = forward ? 1 : -1, lastFrame = forward ? kLeaves : 0;
	int current = 0;
	while (count > 0 && !leaving()) {
		// another one starts
		leaves[current].frame = forward ? 1 : kLeaves - 1;
		leaves[current].right = forward;
		leaves[current].x = forward ? (int)kRight : 0;
		if (forward)
			leaves[current].width = 1;
		_page += step;
		count--;
		int shown = 0;
		for (bool over = false; !over && !leaving();) {
			const uint32 end = time() + (uint32)leafTime;
			Leaf &leaf = leaves[current];
			const bool two = leaves[1].frame >= 0;
			over = leaf.frame == lastFrame;
			Picture &below = under[two && count == 0 ? current : 0];
			Picture area;
			bool flat;                   // the first of two leaves isn't watched to its end
			if (forward) {
				flat = leaf.frame >= 14 && count && two && _page > 1;
				if (flat) {
					leaf.width += leaf.x;
					leaf.x = 0;
				}
				const int edge = leaf.x + leaf.width - 1;
				if (leaf.right) {
					const Picture &p = _leaves[leaf.frame];
					leaf.x = p.x;
					leaf.width = p.width;
				} else if (over)
					leaf.frame = 0;
				const Picture &p = _leaves[flat ? 0 : leaf.frame];
				area = _screen.grab({leaf.x, 0, edge, kBottom});
				if (leaf.right) {
					area.add(below);
					if (leaf.x + leaf.width == kSpine) {
						leaf.right = false;
						if (!count)
							below.clear();
					}
					area.add(p);
				} else if (!flat) {
					area.add(p);
					if (!left.empty() && !count && leaf.x + leaf.width == kSpine && (x >= kSpine || edge - leaf.width <= x))
						area.add(left);
				}
			} else {
				flat = leaf.frame <= 4 && count && two;
				if (flat)
					leaf.width = kRight - leaf.x;
				const int edge = leaf.x;
				if (!flat && !over) {
					const Picture &p = _leaves[leaf.frame];
					leaf.x = p.x;
					leaf.width = p.width;
				}
				area = _screen.grab({edge, 0, leaf.x + leaf.width - 1, kBottom});
				if (!leaf.right && leaf.x) {
					area.add(_leaves[0]);
					if (!left.empty() && x < leaf.x && !count)
						area.add(left);
				}
				if (leaf.x >= kSpine) {
					if (!leaf.right) {
						left.clear();
						leaf.right = true;
					}
					area.add(below);
				}
				if (!flat)
					area.add(_leaves[leaf.frame]);
			}
			leaf.frame += step;
			if (!over)
				waitUntil(end);
			if ((flat || over) && two) {
				// the other one is the first now
				if (!count)
					std::swap(under[0], under[1]);
				leaves[current] = leaves[1];
				leaves[1].frame = -1;
				over = false;
			}
			if (shown++ == 4)
				playSound(kTurnSound);
			_screen.draw(area, 0, 0);
			const int frame = leaves[current].frame;
			if ((forward ? frame >= 7 : frame <= 11) && count && leaves[1].frame < 0) {
				current = 1;
				break;
			}
			if (!over && leaves[1].frame >= 0)
				current = 1 - current;
		}
	}
	_page = page;
	pageRead();
}

/** Some pages teach a spell. */
void BookScreen::pageRead() {
	const int i = logic().spellPage(_book, _page);
	if (i < 0)
		vars().bookPagesRead[-i - 1][2] = 1;
}

} // namespace DGate
