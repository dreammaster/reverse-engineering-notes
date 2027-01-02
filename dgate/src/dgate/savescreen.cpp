/* Saving and restoring: a line for the title, the list of savegames, and buttons (original: 0x1C2F0 - 0x1D2E8, the list 0x690B0 - 0x69FA0).
 *
 * Not as in the original: with "cancel" nothing is saved, even if a title has been typed. */
#include "dgate/mainscreen.h"

#include <algorithm>

namespace DGate {

enum : uint32 { kSaveTitle = 0x80E68, kRestoreTitle = 0x80E72, kOkButton = 0x80E7F, kCancelButton = 0x80E82, kDeleteButton = 0x80E89, kTooManySaves = 0x80E90,
	kRestoreQuestion = 0x80CF7, kOverwriteQuestion = 0x80ED5, kDeleteQuestion = 0x80EEF };
enum { kPaper = 13, kCursor = 2, kKeyAltD = 0x120 };

struct MainScreen::SaveList {
	struct Entry {
		int number;
		std::string title;
	};
	std::vector<Entry> entries;
	int top, current;
	std::string typed, shown;            // in the line at the top; shown: while nothing is typed
	bool typing;
	int clickedRow;                      // for double clicks
	uint32 clickTime;

	SaveList() : top(0), current(0), typing(false), clickedRow(-1), clickTime(0) {}
	int count() const { return (int)entries.size(); }
	std::string title() const { return current < count() ? entries[(size_t)current].title : std::string(); }
	void select(int row, int rows) {
		current = std::max(0, std::min(row, count() - 1));
		top = std::max(0, std::max(std::min(top, current), current - rows + 1));
	}
	void scroll(int by, int rows) {
		const int last = std::max(0, count() - rows);
		if (top + by > last) {
			top = last;
			current = std::max(0, count() - 1);
		} else
			current = top = std::max(0, top + by);
	}
	static bool same(char a, char b) { return tolower((byte)a) == tolower((byte)b); }
	/** The entry with this title, or, if there is none, the first that starts with it; -1 if there isn't any. */
	int find(const std::string &text, bool whole) const {
		int found = -1;
		for (size_t i = 0; i < entries.size(); i++) {
			const std::string &t = entries[i].title;
			if (t.size() < text.size() || !std::equal(text.begin(), text.end(), t.begin(), same))
				continue;
			if (t.size() == text.size())
				return (int)i;
			if (!whole && found < 0)
				found = (int)i;
		}
		return found;
	}
};

void MainScreen::readSaves(SaveList &list) {
	list = SaveList();
	const std::vector<int> numbers = _host.saves();
	for (size_t i = 0; i < numbers.size(); i++) {
		Common::Bytes data;
		GameState state;
		if (!_host.readSave(numbers[i], data) || !state.load(data))
			continue;
		const SaveList::Entry entry = {numbers[i], state.title()};
		list.entries.push_back(entry);
	}
}

void MainScreen::drawSaveInput(const SaveList &list) {
	const Box &b = _layout.saves.input;
	const Box inside = {b.x1 + 1, b.y1 + 1, b.x2 - 1, b.y2 - 1};
	const std::string &text = list.typing ? list.typed : list.shown;
	const int x = b.x1 + _listFont.xCenter(), y = b.y1 + _listFont.yCenter();
	_screen.fill(inside, kPaper);
	_screen.drawText(_listFont, x, y, text, 0);
	if (list.typing) {
		const int left = x + Screen::textWidth(_listFont, text, false);
		const Box cursor = {left, y, left + 2 * _listFont.xCenter() - 1, y + _listFont.lineHeight() - 1};
		_screen.fill(cursor, kCursor);
	}
	_screen.touch();
}

/** The buttons at the end of the list. */
static void drawListButton(Screen &screen, int x, int y, bool pressed) {
	if (screen.width() == 320) {
		// 17 x 15
		screen.fill({x, y, x + 16, y + 14}, 0);
		screen.fill({x + 1, y + 1, x + 15, y + 13}, pressed ? Screen::kDark : Screen::kLight);
		if (pressed) {
			screen.fill({x + 2, y + 2, x + 14, y + 12}, Screen::kPlain);
			return;
		}
		screen.fill({x + 14, y + 2, x + 15, y + 13}, 5);
		screen.fill({x + 2, y + 13, x + 15, y + 13}, 5);
		screen.fill({x + 2, y + 2, x + 13, y + 12}, Screen::kPlain);
		return;
	}
	const Box all = {x, y, x + 31, y + 35}, light = {x + 2, y + 2, x + 31, y + 32}, face = {x + 4, y + 4, x + 27, y + 30};
	screen.fill(all, 0);
	screen.fill(light, pressed ? Screen::kDark : Screen::kLight);
	if (pressed) {
		const Box wide = {face.x1, face.y1, face.x2 + 2, face.y2};
		screen.fill(wide, Screen::kPlain);
		return;
	}
	const Box shadows[] = {{x + 28, y + 4, x + 31, y + 32}, {x + 4, y + 31, x + 31, y + 32}};
	screen.fill(shadows[0], 5);
	screen.fill(shadows[1], 5);
	screen.fill(face, Screen::kPlain);
}

/** The top of the slider between the arrows. */
int MainScreen::sliderY(const SaveList &list) const {
	const Layout::SaveWindow &w = _layout.saves;
	const int top = w.list.y1 + w.arrowHeight - w.arrowOverlap, range = w.list.y2 - w.list.y1 - 3 * (w.arrowHeight - w.arrowOverlap);
	return list.count() < 2 ? top : top + (list.current * range + list.count() - 2) / (list.count() - 1);
}

void MainScreen::drawSaveList(const SaveList &list) {
	const Layout::SaveWindow &w = _layout.saves;
	const int height = _listFont.lineHeight();
	const size_t letters = (size_t)((w.arrowsX - w.list.x1) / (2 * _listFont.xCenter()));
	for (int i = 0; i < w.rows; i++) {
		const int row = list.top + i, y = w.rowsY + i * height;
		const bool current = row == list.current && !list.typing;
		const Box box = {w.list.x1 + 1, y, w.arrowsX - 1, y + height - 1};
		_screen.fill(box, current ? 0 : kPaper);
		if (row < list.count())
			_screen.drawText(_listFont, w.list.x1 + _listFont.xCenter(), y, list.entries[(size_t)row].title.substr(0, letters), current ? kPaper : 0);
	}
	if (list.count() > w.rows) {
		const Box track = {w.arrowsX + 1, w.list.y1 + w.arrowHeight - w.arrowOverlap + 1, w.list.x2 - 1, w.list.y2 - w.arrowHeight + w.arrowOverlap - 1};
		_screen.fill(track, kPaper);
		drawListButton(_screen, w.arrowsX, sliderY(list), false);
	}
	_screen.touch();
}

/** The arrows, from the top: rows and how wide they are, in pixels. They are pictures of the original's 320 x 200 screen. */
static void drawListArrow(Screen &screen, int x, int y, bool up, bool pressed = false) {
	static const struct { int rows, width; } kShapes[4][6] = {
		{{9, 8}, {3, 20}, {2, 16}, {3, 12}, {2, 8}, {2, 4}}, {{2, 4}, {3, 8}, {2, 12}, {2, 16}, {3, 20}, {9, 8}},
		{{10, 8}, {2, 20}, {3, 16}, {2, 12}, {2, 8}, {3, 4}}, {{3, 4}, {2, 8}, {2, 12}, {3, 16}, {2, 20}, {10, 8}}
	};
	drawListButton(screen, x, y, pressed);
	if (screen.width() == 320) {
		static const struct { int rows, width; } kSmall[2][6] = {{{4, 4}, {1, 10}, {1, 8}, {1, 6}, {1, 4}, {1, 2}}, {{1, 2}, {1, 4}, {1, 6}, {1, 8}, {1, 10}, {4, 4}}};
		int top = y + (pressed ? 4 : 3);
		const int middle = x + (pressed ? 9 : 8);
		for (const auto &part : kSmall[up ? 1 : 0]) {
			screen.fill({middle - part.width / 2, top, middle + part.width / 2 - 1, top + part.rows - 1}, 0);
			top += part.rows;
		}
		return;
	}
	int top = y + (pressed ? 9 : 7);
	const int middle = x + (pressed ? 18 : 16);
	for (int i = 0; i < 6; i++) {
		const int rows = kShapes[(pressed ? 2 : 0) + (up ? 1 : 0)][i].rows, width = kShapes[(pressed ? 2 : 0) + (up ? 1 : 0)][i].width;
		const Box part = {middle - width / 2, top, middle + width / 2 - 1, top + rows - 1};
		screen.fill(part, 0);
		top += rows;
	}
}

void MainScreen::drawSaveWindow(const SaveList &list, bool restoring) {
	const Layout::SaveWindow &w = _layout.saves;
	_screen.clear(w.window);
	_screen.bevel(w.window, Screen::kRaised);
	const std::string title = programText(restoring ? kRestoreTitle : kSaveTitle);
	_screen.drawText(_menuFont, (_layout.width - 1 - Screen::textWidth(_menuFont, title, true)) / 2, w.titleY, title, Screen::kLight, 0);
	const Box *boxes[] = {&w.input, &w.list};
	for (int i = 0; i < 2; i++) {
		const Box &b = *boxes[i];
		const Box outer = {b.x1 - 1, b.y1 - 1, b.x2 + 1, b.y2 + 1}, inside = {b.x1 + 1, b.y1 + 1, b.x2 - 1, b.y2 - 1};
		_screen.bevel(outer, Screen::kInset);
		_screen.fill(inside, kPaper);
		_screen.frame(b, 0);
	}
	const Box line = {w.arrowsX, w.list.y1, w.arrowsX, w.list.y2};
	_screen.fill(line, 0);
	drawSaveList(list);
	drawListArrow(_screen, w.arrowsX, w.list.y1, true);
	drawListArrow(_screen, w.arrowsX, w.list.y2 - w.arrowHeight + w.arrowOverlap, false);
	drawButton(w.buttons[0], programText(kOkButton));
	drawButton(w.buttons[1], programText(kCancelButton));
	drawButton(w.buttons[2], programText(kDeleteButton));
	drawSaveInput(list);
}

void MainScreen::dragSaveList(SaveList &list, int y) {
	const Layout::SaveWindow &w = _layout.saves;
	const int height = w.arrowHeight - w.arrowOverlap, top = w.list.y1 + height, range = w.list.y2 - w.list.y1 - 3 * height, offset = y - sliderY(list);
	while (_buttons && !leaving()) {
		pass(false);
		const int place = std::max(0, std::min(range, _mouseY - offset - top)), row = place * list.count() / range;
		if (std::min(row, list.count() - 1) != list.current) {
			list.select(row, w.rows);
			drawSaveList(list);
		}
	}
}

/** On the arrows and between them; the rows are done by chooseSave(). */
void MainScreen::clickSaveList(SaveList &list, int x, int y) {
	const Layout::SaveWindow &w = _layout.saves;
	(void)x;
	const bool up = y < w.list.y1 + w.arrowHeight, down = y > w.list.y2 - w.arrowHeight;
	if (!up && !down) {
		// a page towards the click
		if (list.count() <= w.rows)
			return;
		const int slider = sliderY(list);
		if (y >= slider && y < slider + w.arrowHeight - w.arrowOverlap) {
			dragSaveList(list, y);
			return;
		}
		list.scroll(y > slider ? w.rows : -w.rows, w.rows);
		drawSaveList(list);
		waitForRelease();
		return;
	}
	const int arrowY = up ? w.list.y1 : w.list.y2 - w.arrowHeight + w.arrowOverlap;
	drawListArrow(_screen, w.arrowsX, arrowY, up, true);
	do {
		list.select(list.current + (up ? -1 : 1), w.rows);
		drawSaveList(list);
		const uint32 next = _host.time() + 100;
		while (_buttons && !leaving() && (int32)(_host.time() - next) < 0)
			pass(false);
	} while (_buttons && !leaving());
	drawListArrow(_screen, w.arrowsX, arrowY, up);
}

int MainScreen::chooseSave(bool restoring, std::string &title) {
	enum { kNoButton = -1, kOk, kCancel, kDelete };
	const Layout::SaveWindow &w = _layout.saves;
	SaveList list;
	readSaves(list);
	if (restoring && !list.count())
		return -1;
	if (!restoring)
		list.shown = list.title();
	_pointer = kNormalPointer;
	drawSaveWindow(list, restoring);

	// The list has the say again, not what has been typed
	auto stopTyping = [&]() {
		list.typing = false;
		list.typed.clear();
		list.shown = list.title();
		drawSaveInput(list);
		drawSaveList(list);
	};
	for (;;) {
		Event e;
		if (leaving())
			return -1;
		if (!takeInput(e)) {
			pass(false);
			continue;
		}
		int button = kNoButton;
		if (e.type == Event::kPress) {
			for (int i = 0; i < 3; i++) {
				if (w.buttons[i].contains(e.x, e.y))
					button = i;
			}
			if (w.list.contains(e.x, e.y)) {
				const int row = list.top + (e.y - w.rowsY) / _listFont.lineHeight();
				if (e.x >= w.arrowsX)
					clickSaveList(list, e.x, e.y);
				else if (e.y >= w.rowsY) {
					if (row == list.clickedRow && row < list.count() && _host.time() - list.clickTime < 500)
						button = kOk;
					list.clickedRow = row;
					list.clickTime = _host.time();
					list.select(row, w.rows);
					list.typing = false;
					drawSaveList(list);
					waitForRelease();
				}
				stopTyping();
			}
			if (button == kNoButton)
				waitForRelease();
		} else if ((e.key >= 32 && e.key < 127) || e.key == 8) {
			if (restoring) {
				// looks for the title
				std::string text = list.typed;
				if (e.key != 8)
					text += (char)e.key;
				else if (!text.empty())
					text.resize(text.size() - 1);
				const int found = list.find(text, false);
				if (found >= 0) {
					list.typed = list.shown = text;
					list.select(found, w.rows);
					drawSaveInput(list);
					drawSaveList(list);
				}
			} else {
				if (!list.typing) {
					list.typing = true;
					list.typed.clear();
					drawSaveList(list);
				}
				if (e.key == 8) {
					if (!list.typed.empty())
						list.typed.resize(list.typed.size() - 1);
				} else if (list.typed.size() < GameState::kTitleSize - 1)
					list.typed += (char)e.key;
				drawSaveInput(list);
			}
		} else if (e.key == kKeyEnter)
			button = kOk;
		else if (list.typing) {
			if (e.key == kKeyEscape)
				stopTyping();
		} else {
			switch (e.key) {
			case kKeyEscape:
				button = kCancel;
				break;
			case kKeyAltD:
				button = kDelete;
				break;
			case kKeyUp:
				list.select(list.current - 1, w.rows);
				stopTyping();
				break;
			case kKeyDown:
				list.select(list.current + 1, w.rows);
				stopTyping();
				break;
			case kKeyPageUp:
				list.scroll(-w.rows, w.rows);
				stopTyping();
				break;
			case kKeyPageDown:
				list.scroll(w.rows, w.rows);
				stopTyping();
				break;
			case kKeyHome:
				list.scroll(-list.count(), w.rows);
				stopTyping();
				break;
			case kKeyEnd:
				list.scroll(list.count(), w.rows);
				stopTyping();
				break;
			default:
				break;
			}
		}
		if (button == kNoButton)
			continue;

		pressButton(w.buttons[button]);
		if (button == kCancel)
			return -1;
		const bool typed = list.typing && !list.typed.empty();
		if (typed) {
			const int found = list.find(list.typed, true);
			if (found >= 0) {
				list.select(found, w.rows);
				list.typing = false;
				list.shown = list.typed;
				drawSaveList(list);
				drawSaveInput(list);
			}
		}
		if (list.typing && typed) {
			// a new one
			if (button == kDelete) {
				stopTyping();
				continue;
			}
			title = list.typed;
			for (int number = 0; number < Host::kMaxSaves; number++) {
				bool used = false;
				for (size_t i = 0; i < list.entries.size(); i++)
					used = used || list.entries[i].number == number;
				if (!used)
					return number;
			}
			showWindow(_texts->fill(programText(kTooManySaves), {TextArg((int)Host::kMaxSaves)}));
			_pointer = kNormalPointer;
			continue;
		}
		if (!list.count())
			continue;
		if (button == kDelete) {
			if (confirm(programText(kDeleteQuestion))) {
				_host.deleteSave(list.entries[(size_t)list.current].number);
				readSaves(list);
				if (!restoring)
					list.shown = list.title();
				drawSaveWindow(list, restoring);
			}
			continue;
		}
		title = list.title();
		if (restoring || confirm(programText(kOverwriteQuestion)))
			return list.entries[(size_t)list.current].number;
	}
}

void MainScreen::save() {
	std::string title;
	const int number = chooseSave(false, title);
	if (number >= 0) {
		GameState state = _state;
		state.setTitle(title);
		_host.writeSave(number, state.save());
	}
	redraw(kEverything);
}

bool MainScreen::pickSave() {
	std::string title;
	const int number = chooseSave(true, title);
	Common::Bytes data;
	if (number >= 0 && _host.readSave(number, data) && _wanted.load(data)) {
		_canUndo = false;                // though starting over can be undone
		ask(kRestore);
		return true;
	}
	return false;
}

void MainScreen::restore() {
	pickSave();
	redraw(kEverything);
}

bool MainScreen::restoreFirst() {
	if (_host.saves().empty())
		return false;
	const Box all = {0, 0, Screen::kWidth - 1, Screen::kHeight - 1};
	_screen.fill(all, 0);
	_screen.showPalette();
	const bool restored = confirm(programText(kRestoreQuestion)) && pickSave();
	_screen.fill(all, 0);
	return restored;
}

} // namespace DGate
