// The Save Game / Restore Game dialog (save_restore_dialog? and the list, region and entry field code it uses in the original's user interface library).
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "legend/draw.h"
#include "xanth/display.h"
#include "xanth/game.h"
#include "xanth/mainscreen.h"

namespace Xanth {

using namespace Legend;

namespace {

// the layout, in pixels of the screen (the original gives most of it in character cells of 8 pixels: the list window starts at cell (4, 9))
const int kPanelX1 = 12, kPanelY1 = 22, kPanelX2 = 308, kPanelY2 = 184;
const int kFieldX1 = 28, kFieldY1 = 44, kFieldX2 = 292, kFieldY2 = 60;
const int kListX1 = 28, kListY1 = 68, kListX2 = 292, kListY2 = 142;         // (the window; the scroll bar is its right 17 columns, the down arrow below y2)
const int kBarX1 = 276, kBarX2 = 292;
const int kRowY = 72, kRowX = 32, kRowFillX1 = 29, kRowFillX2 = 275;       // (a row is 8 pixels high; its text is at most 30 characters wide)
const int kPage = 10, kNameChars = 30;
const int kButtonY = 164, kButtonW = 70, kButtonX[3] = {27, 223, 125};      // Ok (1), Cancel (2), Delete (3)
const int kBackground = 13, kBlack = 0;
const char *const kLabels[3] = {"Ok", "Cancel", "Delete"};

enum Button { None = 0, Ok = 1, Cancel = 2, Del = 3 };

} // namespace

int Display::fileDialog(bool restore, std::vector<SaveEntry> entries, std::string &name, const std::function<bool(int)> &removeFile) {
	if (restore && entries.empty())
		return -1;                                       // (nothing saved: no dialog)
	const Font &font0 = _ms.font0(), &font1 = _ms.font1();
	BusyScope modal(*this);
	const Surface saved = _screen;
	const Cursor cursorBefore = cursor();
	setCursor(Arrow);
	const bool releases = _input && _input->setReleaseEvents(true);
	const bool textEvents = _input && _input->setTextEvents(true);

	int ptr = 0, top = 0;                                // (the entry under the highlight and the first one shown)
	std::string typed;                                   // (save_header: what the player typed; in Restore the letters that select an entry)
	bool highlight = true;
	bool havePending = false;
	InputEvent pending;
	int result = -1;
	const std::string title = restore ? "Restore Game" : "Save Game";

	auto count = [&]() { return (int)entries.size(); };
	auto entryName = [&](int i) {
		// get_data_from_list_?: the description without the spaces it ends with
		if (i < 0 || i >= count())
			return std::string();
		std::string n = entries[i].name.substr(0, kNameChars + 2);
		while (!n.empty() && n[n.size() - 1] == ' ')
			n.erase(n.size() - 1);
		return n;
	};

	// ------------------------------------------------------------------------------------------ drawing
	auto drawField = [&](const std::string &text, bool cursor = false) {
		fillArea(_screen, kFieldX1 + 1, kFieldY1 + 1, kFieldX2 - 1, kFieldY2 - 1, kBackground);
		font0.drawText(_screen, kFieldX1 + 4, kFieldY1 + 4, text, 0);
		if (cursor) {                                    // (while a line is typed: the solid square the BIOS writes after the text, a whole character cell)
			const int x = kFieldX1 + 4 + font0.textWidth(text);
			fillArea(_screen, x, kFieldY1 + 4, x + 7, kFieldY1 + 11, kBlack);
		}
	};
	auto drawRows = [&]() {
		for (int i = 0; i < kPage; i++) {
			const int idx = top + i, y = kRowY + 8 * i;
			const bool sel = highlight && idx == ptr;
			fillArea(_screen, kRowFillX1, y, kRowFillX2, y + 7, sel ? kBlack : kBackground);
			if (idx < count())
				font0.drawText(_screen, kRowX, y, entryName(idx).substr(0, kNameChars), sel ? kBackground : 0);
		}
	};
	PicImage upPic, downPic, thumbPic, upPressed, downPressed;
	MainScreen::loadPicture(_files, 0x1A, upPic);
	MainScreen::loadPicture(_files, 0x1B, downPic);
	MainScreen::loadPicture(_files, 0x1C, thumbPic);
	MainScreen::loadPicture(_files, 0x1D, upPressed);
	MainScreen::loadPicture(_files, 0x1E, downPressed);
	auto put = [&](const PicImage &p, int x, int y) {
		if (!p.pixels.empty())
			drawPicture(_screen, x, y, &p.pixels[0], p.width, p.height, (p.flags & 0x40) != 0);
	};
	const int thumbTop = kListY1 + 14, thumbBottom = kListY2 - 14, barBottom = kListY2;
	const bool scrolls = count() > kPage;
	int thumbY = thumbTop;
	auto drawBar = [&]() {
		// the gutter: a black outline round the light grey, the thumb in it when the list is longer than a page
		fillArea(_screen, kBarX1 + 1, thumbTop + 1, kBarX2 - 1, barBottom - 1, kBackground);
		fillArea(_screen, kBarX1, thumbTop, kBarX2, thumbTop, kBlack);
		fillArea(_screen, kBarX1, barBottom, kBarX2, barBottom, kBlack);
		fillArea(_screen, kBarX1, thumbTop, kBarX1, barBottom, kBlack);
		fillArea(_screen, kBarX2, thumbTop, kBarX2, barBottom, kBlack);
		if (scrolls)
			put(thumbPic, kBarX1, thumbY);
	};
	auto thumbFor = [&]() { return count() < 2 ? thumbTop : thumbTop + ((thumbBottom - thumbTop) * ptr + count() - 2) / (count() - 1); };
	auto drawList = [&]() {
		drawRows();
		if (scrolls)
			thumbY = thumbFor();
		drawBar();
	};
	auto buttonRect = [&](int id, int &x1, int &y1, int &x2, int &y2) {
		x1 = kButtonX[id - 1];
		y1 = kButtonY;
		x2 = x1 + kButtonW - 1;
		y2 = y1 + 11;
	};
	auto drawButtons = [&]() {
		for (int id = 1; id <= 3; id++) {
			int x1, y1, x2, y2;
			buttonRect(id, x1, y1, x2, y2);
			buttonFrame(_screen, x1, y1, x2, y2, true);
			font1.drawText(_screen, x1 + (kButtonW - font1.textWidth(kLabels[id - 1])) / 2, y1 + 2, kLabels[id - 1], 0);
		}
	};
	auto drawAll = [&]() {
		_ms.restoreMarble(_screen, kPanelX1, kPanelY1, kPanelX2, kPanelY2);
		raisedBevel(_screen, kPanelX1, kPanelY1, kPanelX2, kPanelY2);
		font1.drawTextOutlined(_screen, 160 - font1.textWidthOutlined(title) / 2, 28, title, 15, 0);
		// the entry field: a sunken frame round a black outline round the light grey
		fillArea(_screen, kFieldX1, kFieldY1, kFieldX2, kFieldY2, kBlack);
		fillArea(_screen, kFieldX1 + 1, kFieldY1 + 1, kFieldX2 - 1, kFieldY2 - 1, kBackground);
		bevelFrame(_screen, kFieldX1 - 1, kFieldY1 - 1, kFieldX2 + 1, kFieldY2 + 1);
		// the list: its window, the rows and the scroll bar, and a sunken frame round them
		fillArea(_screen, kListX1, kListY1, kListX2, kListY2 + 14, kBlack);
		fillArea(_screen, kListX1 + 1, kListY1 + 1, kBarX1 - 1, kListY2 + 13, kBackground);
		put(upPic, kBarX1, kListY1);
		put(downPic, kBarX1, kListY2);
		drawList();
		bevelFrame(_screen, kListX1 - 1, kListY1 - 1, kListX2 + 1, kListY2 + 15);
		drawButtons();
		if (!restore)
			drawField(entryName(ptr));
	};

	// ------------------------------------------------------------------------------------------ the list
	auto moveList = [&](int by) {
		// move_list_ptr_?: one entry up or down (by -1, 0, 1) keeps the highlight in view; more is a jump of the first one shown (a page, to the start or to the end)
		if (count() < 1)
			return;
		if (by >= -1 && by <= 1) {
			ptr += by;
			if (ptr < 0)
				ptr = 0;
			else if (ptr > count() - 1)
				ptr = count() - 1;
			if (top > ptr)
				top = ptr;
			else if (ptr - kPage + 1 > top)
				top = std::max(0, ptr - kPage + 1);
		} else {
			const int maxTop = count() - kPage;
			top += by;
			if (top > maxTop) {
				top = std::max(0, maxTop);
				ptr = count() - 1;
			} else {
				if (top < 0)
					top = 0;
				ptr = top;
			}
		}
		highlight = true;
		drawList();
	};
	auto moveTo = [&](int index) {
		if (count() < 1)
			return;
		ptr = index;
		moveList(0);
	};
	auto showSelected = [&]() {
		// sub_4265B: the entry field shows the entry that is selected, nothing typed
		drawField(entryName(ptr));
		typed.clear();
	};
	// sub_425C9: the index of the entry called `text` (mode 1), or of the first one that starts with it if none is called so (mode 0); -1 if there is none
	auto search = [&](const std::string &text, int mode) {
		auto lower = [](std::string s) {
			for (size_t i = 0; i < s.size(); i++)
				s[i] = (char)tolower((unsigned char)s[i]);
			return s;
		};
		const std::string t = lower(text);
		int found = -1;
		for (int i = 0; i < count(); i++) {
			const std::string n = lower(entries[i].name.substr(0, strnlen(entries[i].name.c_str(), 32)));
			if (mode == 0 && found < 0 && n.compare(0, t.size(), t) == 0) {
				found = i;
				continue;
			}
			if (n == t)
				return i;
		}
		return found;
	};

	// ------------------------------------------------------------------------------------------ events
	auto nextEvent = [&]() {
		if (havePending) {
			havePending = false;
			return pending;
		}
		InputEvent e = _input->wait();
		if (e.type == InputEvent::Move || e.type == InputEvent::Click || e.type == InputEvent::Release) {
			_mouseX = e.x;
			_mouseY = e.y;
		}
		return e;
	};
	// the time passes while the player holds the button or may click again: events that are no end of it go on with what is left
	auto waitFor = [&](unsigned ms, bool &released, bool &clicked) {
		const unsigned start = _now;
		released = clicked = false;
		for (;;) {
			const unsigned used = _now - start;
			if (used >= ms)
				return;
			InputEvent e = _input->wait(ms - used);
			if (e.type == InputEvent::Timeout || e.type == InputEvent::Quit)
				return;
			if (e.type == InputEvent::Release) {
				released = true;
				return;
			}
			if (e.type == InputEvent::Click) {
				clicked = true;
				return;
			}
			if (e.type == InputEvent::Key) {
				pending = e;
				havePending = true;
				return;
			}
			_mouseX = e.x;
			_mouseY = e.y;
		}
	};
	auto waitRelease = [&]() {
		// sub_28778: until the button is let go
		if (!releases)
			return;
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Release || e.type == InputEvent::Quit)
				return;
			if (e.type == InputEvent::Move) {
				_mouseX = e.x;
				_mouseY = e.y;
			}
		}
	};
	auto pressButton = [&](int id, bool held) {
		// click_button_?: the face of the button moves one pixel down and to the right inside a dark edge until the button is let go
		int x1, y1, x2, y2;
		buttonRect(id, x1, y1, x2, y2);
		Surface before = _screen;
		const int w = x2 - 2 - (x1 + 1) + 1, h = y2 - 2 - (y1 + 1) + 1;
		std::vector<byte> face((size_t)w * h);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				face[(size_t)y * w + x] = _screen.get(x1 + 1 + x, y1 + 1 + y);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				_screen.put(x1 + 2 + x, y1 + 2 + y, face[(size_t)y * w + x]);
		// (the label itself stays where it is)
		fillArea(_screen, x1 + 3, y1 + 3, x2 - 3, y2 - 2, _screen.get(x1 + 3, y1 + 3));
		font1.drawText(_screen, x1 + (kButtonW - font1.textWidth(kLabels[id - 1])) / 2, y1 + 2, kLabels[id - 1], 0);
		for (int x = x1; x <= x2; x++) {
			_screen.put(x, y1, 4);
			_screen.put(x, y2, 4);
		}
		for (int y = y1; y <= y2; y++) {
			_screen.put(x1, y, 4);
			_screen.put(x2, y, 4);
		}
		if (_input) {
			bool released, clicked;
			waitFor(150, released, clicked);
			if (!released && held)
				waitRelease();                            // (a button that is not held, as after Enter, is not waited for)
		}
		_screen = before;
		_screen.put(x1, y2, 4);                       // (the dark edge that is not drawn over again)
	};

	// ------------------------------------------------------------------------------------------ the entry field (winput?)
	// A line typed in the field: returns true if it ends with Enter or a click (with something typed), false if Escape took it back or nothing was typed. A click is left for the main loop.
	auto enterText = [&](int firstKey) {
		drawField(typed, true);
		bool first = true;
		for (;;) {
			InputEvent e;
			if (first && firstKey) {
				e.type = InputEvent::Key;
				e.key = firstKey;
			} else {
				e = nextEvent();
			}
			first = false;
			if (e.type == InputEvent::Quit)
				return false;
			if (e.type == InputEvent::Click) {
				pending = e;
				havePending = true;
				drawField(typed);
				return !typed.empty();
			}
			if (e.type != InputEvent::Key)
				continue;
			if (e.key == 27 || e.key == 3) {
				typed.clear();
				return false;
			}
			if (e.key == 13) {
				drawField(typed);
				return true;
			}
			if (e.key == 8) {
				if (!typed.empty())
					typed.erase(typed.size() - 1);
			} else if (e.key >= 0x20 && e.key < 0x7F && (int)typed.size() < 31) {
				typed += (char)e.key;
			} else {
				continue;
			}
			drawField(typed, true);
		}
	};

	// ------------------------------------------------------------------------------------------ the dialog
	// the sub-dialogs go over the panel and leave it as it was
	auto ask = [&](const std::string &question) {
		static const char *kYesNo[] = {"Yes", "No"};
		return buttonDialog(question, std::vector<std::string>(kYesNo, kYesNo + 2));
	};
	auto tooMany = [&](int number) {
		if (number >= 199)
			statusBox("\tNo way!\n\nYou've got over\n200 save files!");
	};
	auto newest = [&]() { return count() ? entries[0].number + 1 : 0; };

	for (;;) {                                           // (a Delete starts the dialog afresh)
		ptr = top = 0;
		highlight = true;
		typed.clear();
		thumbY = thumbTop;
		drawAll();
		if (!_input)
			break;
		int action = None;
		bool again = false, clickedButton = false;
		while (action == None) {
			InputEvent e = nextEvent();
			if (e.type == InputEvent::Quit)
				goto done;
			if (e.type == InputEvent::Key) {
				const int key = e.key;
				if ((key >= 0x20 && key < 0x7F) || key == 8) {
					if (!restore) {
						highlight = false;
						drawRows();
						typed.clear();
						bool entered = enterText(key);
						if (entered && !havePending) {
							action = Ok;
						} else if (!entered) {
							highlight = true;
							drawRows();
							drawField(entryName(ptr));
							typed.clear();
						} else {
							highlight = true;      // (a click ends the entry with what was typed: the click comes next)
						}
					} else {
						// the letters select the entry they begin: one that matches no entry is not taken
						if (key == 8) {
							if (!typed.empty())
								typed.erase(typed.size() - 1);
							moveTo(std::max(0, search(typed, 0)));
						} else if ((int)typed.size() < 31) {
							typed += (char)key;
							const int at = search(typed, 0);
							if (at < 0)
								typed.erase(typed.size() - 1);
							else
								moveTo(at);
						}
						drawField(typed);
					}
					continue;
				}
				bool listKey = true;
				switch (key) {
				case 0x147: moveList(-10000); break;
				case 0x148: moveList(-1); break;
				case 0x149: moveList(-kPage); break;
				case 0x14B:
				case 0x14D: highlight = true; drawRows(); break;
				case 0x14F: moveList(9999); break;
				case 0x150: moveList(1); break;
				case 0x151: moveList(kPage); break;
				default: listKey = false; break;
				}
				if (listKey)
					showSelected();
				else if (key == 27)
					action = Cancel;
				else if (key == 13)
					action = Ok;
				else if (key == 0x120)
					action = Del;
				continue;
			}
			if (e.type != InputEvent::Click)
				continue;
			// a click: on the list, its scroll bar, a button
			if (e.x >= kListX1 && e.x < kBarX1 && e.y >= kListY1 && e.y <= kListY2 + 14) {
				// select_from_list_?: the entry at the pointer (one on the first row for the edge above it); a second click soon after is the Ok button
				const int a = e.y - kRowY;
				const int row = a >= 0 ? a / 8 : 0;
				ptr = row + top;
				moveList(0);
				bool valid = row < kPage && row < count();
				showSelected();
				if (valid && _input) {
					bool released, clicked;
					waitFor(300, released, clicked);
					if (!clicked && released)
						waitFor(300, released, clicked);
					if (clicked)
						action = Ok;
				}
				waitRelease();
			} else if (e.x >= kBarX1 && e.x <= kBarX2 && e.y >= kListY1 && e.y <= kListY2 + 14) {
				if (e.y < thumbTop) {                          // the up arrow: one entry up as long as the button is held
					for (;;) {
						put(upPressed, kBarX1, kListY1);
						if (ptr > 0)
							moveList(-1);
						else
							drawRows();
						bool released = true, clicked;
						if (releases)
							waitFor(100, released, clicked);
						if (released || (ptr == 0 && !releases)) {
							put(upPressed, kBarX1, kListY1);
							break;
						}
						put(upPressed, kBarX1, kListY1);
					}
					showSelected();
				} else if (e.y > barBottom) {                  // the down arrow
					for (;;) {
						put(downPressed, kBarX1, barBottom);
						if (ptr + 1 < count())
							moveList(1);
						else
							drawRows();
						bool released = true, clicked;
						if (releases)
							waitFor(100, released, clicked);
						if (released || !releases) {
							put(downPressed, kBarX1, barBottom);
							break;
						}
						put(downPressed, kBarX1, barBottom);
					}
					showSelected();
				} else if (scrolls && e.y >= thumbY && e.y < thumbY + 15) {
					// the thumb: dragged with the button held
					int grabbed = e.y, y0 = thumbY;
					if (releases) {
						for (;;) {
							InputEvent d = _input->wait();
							if (d.type == InputEvent::Release || d.type == InputEvent::Quit)
								break;
							if (d.type != InputEvent::Move)
								continue;
							_mouseX = d.x;
							_mouseY = d.y;
							int y = y0 - grabbed + d.y;
							y = std::max(thumbTop, std::min(thumbBottom, y));
							if (y != thumbY) {
								ptr = count() * (y - thumbTop) / (thumbBottom - thumbTop);
								moveList(0);
								thumbY = y;               // (the thumb follows the pointer, not the entry)
								drawBar();
							}
						}
					}
					showSelected();
				} else if (scrolls) {                          // the gutter: a page up or down
					moveList(e.y < thumbY ? -kPage : kPage);
					showSelected();
					waitRelease();
				}
			} else {
				for (int id = 1; id <= 3; id++) {
					int x1, y1, x2, y2;
					buttonRect(id, x1, y1, x2, y2);
					if (e.x >= x1 && e.x <= x2 && e.y >= y1 && e.y <= y2) {
						action = id;
						clickedButton = true;
						pressButton(id, true);
					}
				}
			}
		}
		if (!clickedButton)
			pressButton(action, false);                              // (Enter, Escape and Alt+D show their button pressed too)
		int number = -1;
		if (!restore && !typed.empty()) {
			const int at = search(typed, 1);
			if (at < 0) {
				number = newest();
				tooMany(number);
			} else {
				moveTo(at);
			}
		}
		if (action == Ok && number == -1) {
			if (count() < 1)
				continue;                                     // (nothing to take: the original reads past its list here)
			number = entries[ptr].number;
			typed = entries[ptr].name.substr(0, strnlen(entries[ptr].name.c_str(), 32));
			if (!restore) {
				if (ask("Overwrite the saved game?") == 2)
					continue;
				if (ptr > 0) {
					if (removeFile)
						removeFile(entries[ptr].number);
					entries.erase(entries.begin() + ptr);
					number = newest();
					tooMany(number);
				}
			}
		} else if (action == Del) {
			if (number < 0) {
				if (count() < 1 || ask("Delete the saved game?") != 1)
					continue;
				if (removeFile)
					removeFile(entries[ptr].number);
				entries.erase(entries.begin() + ptr);
				again = true;
			} else {
				drawField(typed);
				continue;
			}
		}
		if (again)
			continue;
		if (action != Cancel) {
			name = typed;
			result = number;
		}
		break;
	}
done:
	if (restore && result >= 0) {
		_behindDialog = saved;                           // (the dialog stays on the screen while the tune fades out and the screen goes black, as in the original: the caller ends it)
		_dialogKept = true;
	} else {
		_screen = saved;
	}
	setCursor(cursorBefore);
	if (releases)
		_input->setReleaseEvents(false);
	if (textEvents)
		_input->setTextEvents(false);
	return result;
}

} // namespace Xanth
