// The journal's table (the original's `_journal_table`: a pointer at 0xC6688 to 22-byte records) and the routines that keep it: search, marking an entry as seen, and the layout of
// the pages. The pages are drawn elsewhere (Screen::showJournalEntries); this keeps what the game logic reads and writes.
//
// A record (offsets in bytes):  0 word  id of the parent entry (0: a top level entry)      2 word  this entry's id (0xFFFF ends the table)
//                               4 dword text (a SHANSTR id 0xF0bbnnnn or a pointer)        8 word  picture id (0: none)
//                              10 word  previous sibling (record index)                   12 word  next sibling
//                              14 word  parent record index                               16 word  first child record index
//                              18 word  bit 0: the player has seen the entry, bits 2..15: page   20 word  y on the page
// Record 0 is the list's head (its word at 2 holds the number of pages).
#include "shannara/game.h"

namespace Shannara {

namespace {
const uint32_t kPen = 0xD03D0;       // word_D03D0: where the next entry goes on the page (y)
const int kPageEnd = 0x17C;          // an entry that would end below this starts the next page
const int kWidth = 275;              // the text width (the layout asks get_window_y2 for 0x113)
const int kLine = 13;                // SHAN102's line height
const int kGap = 4;                  // after an entry
}

uint32_t Game::sub_750A8(uint32_t eax, uint32_t) {
	wr32(0xC6684, eax);
	wr32(0xC6688, rd32(eax + 0x16));
	return rd32(0xC6688);
}

uint32_t Game::sub_73D1C(uint32_t, uint32_t, uint32_t) {       // (the original stays in the viewer until the book is shut; here it opens when the command is done)
	callObjectHandler(currentRoom(), 0x18);
	bookOpened = rd32(0xC6684) ? rd32(0xC6684) : kJournalBook;
	const uint32_t table = rd32(rd32(0xC6684) ? 0xC6688 : kJournalBook + 0x16);
	wr8(table, rd8(table) | 1);
	return 0;
}

uint32_t Game::journal_find_entry_(uint32_t eax, uint32_t) {
	const uint16_t id = (uint16_t)eax;
	for (uint32_t i = 1;; i++) {
		const uint32_t rec = journalRec((int)i);
		const uint16_t rid = (uint16_t)rd16(rec + 2);
		if (rid == 0xFFFF)
			return 0;
		if (rid == id)
			return i;
	}
}

/** Appends record `child` to the sibling list that contains record `last` (the list's head or any member). */
static void appendSibling(Game &g, int last, int child) {
	while (g.rd16(g.journalRec(last) + 12))
		last = (int)g.rd16(g.journalRec(last) + 12);
	const int next = (int)g.rd16(g.journalRec(last) + 12);       // 0 here
	g.wr16(g.journalRec(child) + 10, (uint32_t)last);
	g.wr16(g.journalRec(child) + 12, (uint32_t)next);
	g.wr16(g.journalRec(last) + 12, (uint32_t)child);
}

void Game::journalMark(int id) {
	const int idx = (int)journal_find_entry_((uint32_t)id, 0);
	if (!idx)
		return;
	const int parentId = (int16_t)rd16(journalRec(idx));
	if (parentId) {
		const int parent = (int)journal_find_entry_((uint32_t)parentId, 0);
		if (parent && !(rd16(journalRec(idx) + 18) & 1)) {
			if (rd16(journalRec(parent) + 16))
				appendSibling(*this, (int)rd16(journalRec(parent) + 16), idx);       // another child of the parent
			else {
				wr16(journalRec(idx) + 14, (uint32_t)parent);                         // its first
				wr16(journalRec(parent) + 16, (uint32_t)idx);
			}
		}
	} else if (rd16(journalRec(idx) + 18) & 1)
		return;
	else
		appendSibling(*this, 0, idx);                                                  // a top level entry
	wr8(journalRec(idx) + 18, rd8(journalRec(idx) + 18) | 1);
}

/** What get_window_y2 makes of an entry's text at the journal font: a line for the text, one more for each line break and each wrapped line, 13 pixels each, and 4 below. */
int Game::journalHeight(const std::string &text) const {
	int lines = 1;
	size_t pos = 0;
	while (pos < text.size()) {
		size_t nl = text.find('\n', pos);
		const std::string para = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
		if (journalFont) {
			size_t at = 0;
			int x = 0;
			while (at < para.size()) {
				size_t sp = para.find(' ', at);
				const size_t end = sp == std::string::npos ? para.size() : sp;
				const int w = journalFont->textWidth(para.substr(at, end - at));
				if (x > 0 && x + w > kWidth) {
					lines++;
					x = 0;
				}
				x += w + journalFont->textWidth(" ");
				at = end + 1;
			}
		}
		if (nl == std::string::npos)
			break;
		lines++;
		pos = nl + 1;
	}
	return lines * kLine + kGap;
}

int Game::journalRender(int idx, int page, uint32_t pen) {
	const int first = idx;
	for (int i = idx; i;) {
		const uint32_t rec = journalRec(i);
		const std::string text = str(rd32(rec + 4));
		int h = journalHeight(text);
		int pw = 0, ph = 0;
		if (rd16(rec + 8) && pictureSize && pictureSize(rd16(rec + 8), pw, ph))        // an entry's picture stands under its text
			h += ph + 10;
		if ((text.size() && text[0] == 0x0C) || (int16_t)rd16(pen) + h > kPageEnd) {
			page++;
			wr16(pen, 0);
		}
		wr16(rec + 20, rd16(pen));
		wr16(rec + 18, (rd16(rec + 18) & 3) | (((uint32_t)page & 0x3FFF) << 2));
		wr16(pen, rd16(pen) + (uint32_t)h);
		i = (int)rd16(rec + 12);
	}
	for (int i = first; i; i = (int)rd16(journalRec(i) + 12))
		page = journalRender((int)rd16(journalRec(i) + 16), page, pen);
	return page;
}

static const int kFileFields[6] = {2, 10, 12, 14, 16, 18};      // the words of a record that the journal file holds

// A note's record at `idx`, which becomes the last but the end marker.
void Game::journalNoteRecord(int idx, const std::string &text) {
	const uint32_t rec = journalRec(idx);
	for (uint32_t i = 0; i < 22; i++)
		wr8(rec + i, 0);
	wr16(rec, 0xE7);
	wr16(rec + 2, (uint32_t)idx + 0x14);
	wr32(rec + 4, 0x88000000u | (uint32_t)_notes.size());
	wr16(rec + 18, 2);
	wr16(journalRec(idx + 1) + 2, 0xFFFF);
	_notes.push_back(text);
}

int Game::journalAddNote(const std::string &text) {
	const int head = (int)journal_find_entry_(0xE7, 0);
	if (!head || _notes.size() >= 100)
		return 0;
	int idx = head;
	while (rd16(journalRec(idx) + 2) != 0xFFFF)
		idx++;
	journalNoteRecord(idx, text);
	journal_add_entry_((uint32_t)idx + 0x14, 0, 0);
	return journalPageOf(idx);
}

int Game::journalSearch(const std::string &what, int from, int dir) {
	auto lower = [](std::string s) {
		for (size_t i = 0; i < s.size(); i++)
			if (s[i] >= 'A' && s[i] <= 'Z')
				s[i] = (char)(s[i] + 32);
		return s;
	};
	const std::string w = lower(what);
	for (int i = from + dir; i > 0 && rd16(journalRec(i) + 2) != 0xFFFF; i += dir)
		if ((rd16(journalRec(i) + 18) & 1) && lower(str(rd32(journalRec(i) + 4))).find(w) != std::string::npos)
			return i;
	return 0;
}

std::vector<byte> Game::saveJournal() {
	std::vector<byte> out;
	for (int i = 0; i < 2000; i++) {
		for (int f = 0; f < 6; f++) {
			const uint32_t v = rd16(journalRec(i) + kFileFields[f]);
			out.push_back((byte)v);
			out.push_back((byte)(v >> 8));
		}
		if (rd16(journalRec(i) + 2) == 0xFFFF)
			break;
	}
	// after the table the notes' words: how many, then each with its length
	if (!_notes.empty()) {
		out.push_back((byte)_notes.size());
		out.push_back(0);
		for (size_t n = 0; n < _notes.size(); n++) {
			out.push_back((byte)_notes[n].size());
			out.push_back((byte)(_notes[n].size() >> 8));
			out.insert(out.end(), _notes[n].begin(), _notes[n].end());
		}
	}
	return out;
}

bool Game::loadJournal(const std::vector<byte> &data) {
	size_t records = 0;                        // the file must reach its end record before anything is changed
	while (12 * records + 12 <= data.size() && !(data[12 * records] == 0xFF && data[12 * records + 1] == 0xFF))
		records++;
	if (12 * records + 12 > data.size())
		return false;
	// the notes of the present journal go, those of the file take their place
	const int head = (int)journal_find_entry_(0xE7, 0);
	if (head && !_notes.empty())
		wr16(journalRec(head + 1) + 2, 0xFFFF);
	_notes.clear();
	size_t at = 12 * records + 12;
	if (head && at + 2 <= data.size()) {
		const size_t count = data[at] | (data[at + 1] << 8);
		at += 2;
		for (size_t n = 0; n < count && at + 2 <= data.size(); n++) {
			const size_t len = data[at] | (data[at + 1] << 8);
			at += 2;
			if (at + len > data.size())
				break;
			journalNoteRecord(head + 1 + (int)n, std::string(data.begin() + at, data.begin() + at + len));
			at += len;
		}
	}
	for (size_t i = 0; i <= records; i++) {
		const uint32_t rec = journalRec((int)i);
		for (int f = 0; f < 6; f++) {
			const uint32_t v = data[12 * i + 2 * f] | (data[12 * i + 2 * f + 1] << 8);
			if (f < 5)
				wr16(rec + kFileFields[f], v);
			else
				wr16(rec + 18, (rd16(rec + 18) & 2) | (v & 1));
		}
	}
	wr16(kPen, 0);
	int page = journalRender((int)journal_find_entry_(1, 0), 1, kPen);
	if (!_notes.empty()) {                  // (their pages follow the journal's, sub_73F80)
		wr16(kPen, 0);
		page = journalRender(head, page, kPen);
	}
	wr16(rd32(0xC6688) + 2, (uint32_t)page);
	return true;
}

uint32_t Game::journal_add_entry_(uint32_t eax, uint32_t, uint32_t) {
	journalMark((int16_t)eax);
	wr16(kPen, 0);
	int page = journalRender((int)journal_find_entry_(1, 0), 1, kPen);
	wr16(rd32(0xC6688) + 2, (uint32_t)page);
	wr16(kPen, 0);
	page = journalRender((int)journal_find_entry_(0xE7, 0), page, kPen);
	wr16(rd32(0xC6688) + 2, (uint32_t)page);
	return 0;
}

uint32_t Game::journal_add_entries_(uint32_t, uint32_t s) {
	for (uint32_t a = s; (int16_t)rd32(a) != 0; a += 4)
		journalMark((int16_t)rd32(a));
	wr16(kPen, 0);
	int page = journalRender((int)journal_find_entry_(1, 0), 1, kPen);
	if (!_notes.empty()) {
		wr16(kPen, 0);
		page = journalRender((int)journal_find_entry_(0xE7, 0), page, kPen);
	}
	wr16(rd32(0xC6688) + 2, (uint32_t)page);
	return 0;
}

}
