#include "shannara/interface.h"

#include <cstdio>
#include <cstdlib>

namespace Shannara {

uint32_t sub_105B0(Game &g, uint32_t eax, uint32_t edx, uint32_t argp);
uint32_t sub_101E8(Game &g, uint32_t eax, uint32_t argp);

uint32_t object_get_display_name_(Game &g, uint32_t eax, uint32_t argp);
uint32_t build_command_line_(Game &g, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp);

uint32_t sub_221C4(Game &g, uint32_t ecx, uint32_t argp);
uint32_t sub_1F720(Game &g, uint32_t argp);
uint32_t sub_2544C(Game &g, uint32_t ecx, uint32_t argp);
uint32_t sub_2A1F0(Game &g, uint32_t ecx, uint32_t argp);
uint32_t help_menu_(Game &g, uint32_t argp);
uint32_t advance_time_(Game &g, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp);

std::vector<std::string> Interface::verbMenu(int obj) {
	std::vector<std::string> names;
	_menuVerbs.clear();
	const uint32_t list = 0x7E200000u;
	for (int i = 0; i < 32; i++)
		_game.wr32(list + 4 * i, 0);
	uint32_t sp = _game.sp;
	_game.sp -= 256;
	sub_105B0(_game, (uint32_t)obj, list, _game.sp + 128);
	for (int i = 0; i < 30 && _game.rd32(list + 4 * i); i++) {
		_menuVerbs.push_back((int)_game.rd32(list + 4 * i));
		names.push_back(_game.str(sub_101E8(_game, _game.rd32(list + 4 * i), 0)));
	}
	_game.sp = sp;
	return names;
}

const Legend::PicImage *PictureSource::get(uint32_t id) {
	std::map<uint32_t, std::unique_ptr<Legend::PicImage> >::iterator c = _cache.find(id);
	if (c != _cache.end())
		return c->second.get();
	int file = (int)(id >> 8) & 0xFF;
	if (!_pics.count(file)) {
		char name[32];
		snprintf(name, sizeof name, "SHAN%03d.PIC", file);
		Common::Bytes d;
		std::unique_ptr<Legend::PicFile> pf(new Legend::PicFile());
		if (!_files.load(name, d) || !pf->load(d, false))
			pf.reset();
		_pics[file] = std::move(pf);
	}
	std::unique_ptr<Legend::PicImage> im;
	if (Legend::PicFile *pf = _pics[file].get()) {
		im.reset(new Legend::PicImage());
		if (!pf->decode(id & 0xFF, *im))
			im.reset();
	}
	const Legend::PicImage *r = im.get();
	_cache[id] = std::move(im);
	return r;
}

int Interface::compassDirection(int x, int y) {
	// the hit boxes of the eight arrows relative to the compass picture at (539, 250): x1, y1, x2, y2 (the original's table at 0xCA424 after its start-up scaling)
	static const unsigned char box[8][4] = {{44, 5, 56, 35}, {62, 18, 82, 39}, {66, 45, 95, 55}, {62, 62, 82, 82}, {45, 66, 55, 95}, {18, 62, 38, 82}, {5, 45, 34, 55}, {18, 18, 38, 39}};
	for (int d = 0; d < 8; d++)
		if (x >= 539 + box[d][0] && x <= 539 + box[d][2] && y >= 250 + box[d][1] && y <= 250 + box[d][3])
			return d;
	return -1;
}

// sub_10770's use of the command builder: verb 0 lets it choose one for the two objects; 0 comes back while the command still lacks a part
Interface::ClickResult Interface::buildCommand(int verb, int dobj, int iobj) {
	uint32_t sp = _game.sp;
	_game.sp -= 512;
	_game.wr32(_game.sp + 128, 0x7E300000u);
	// the actor (word 0xA7E44): the member picked by a click on their portrait, else a thing somebody carries is used by the one who carries it (sub_10394)
	uint32_t actor = (uint32_t)_actor;
	if (!actor && dobj && _game.carrier(dobj) && _game.partyHasMember(_game.world().location(dobj)))
		actor = (uint32_t)_game.world().location(dobj);
	const uint32_t complete = build_command_line_(_game, actor, (uint32_t)verb, (uint32_t)dobj, (uint32_t)iobj, _game.sp + 128);
	_game.sp = sp;
	ClickResult r;
	if (complete) {
		r.kind = ClickResult::kCommand;
		r.verb = (int)_game.rd16(0xCD918);
		r.dobj = (int)_game.rd16(0xCD924);
		r.iobj = (int)_game.rd16(0xCD926);
		r.actor = actor ? (int)actor : 3;
	}
	return r;
}

// The panel's members (sub_10DAC): the table at 0xADB84 of portrait picture and object, those who are in the party, in its order.
std::vector<Interface::PartyMember> Interface::party() {
	std::vector<PartyMember> out;
	for (int i = 0; i < 24; i++) {
		PartyMember m;
		m.picture = (int)_game.rd32(0xADB84 + 8 * i);
		m.object = (int)_game.rd32(0xADB88 + 8 * i);
		if (m.object > 0 && _game.partyHasMember(m.object))
			out.push_back(m);
	}
	return out;
}

Interface::ClickResult Interface::click(int x, int y) {
	ClickResult r;
	int dir = compassDirection(x, y);
	if (_game.onMap()) {
		const Common::Rect pw = Screen::pictureWindow();
		if (dir >= 0) {
			static const int kStep[8][2] = {{0, -8}, {8, -8}, {8, 0}, {8, 8}, {0, 8}, {-8, 8}, {-8, 0}, {-8, -8}};
			mapStep([this, dir]() { _game.mapWalk(kStep[dir][0], kStep[dir][1]); });
			return r;
		}
		if (x >= pw.left && x < pw.right && y >= pw.top && y < pw.bottom) {
			mapStep([this, x, y]() { _game.mapClick(x, y); });
			return r;
		}
	}
	if (dir >= 0) {
		_menuObj = 0;
		if (exits() & (1u << dir)) {
			_game.wr8(0xCD930, (uint32_t)dir + 1);      // the direction the Go verb (16) reads
			r.kind = ClickResult::kCommand;
			r.verb = 16;
			r.dobj = 0;
		}
		return r;
	}
	if (_menuObj && x >= 545 && x <= 630 && y >= 70 && y < 70 + 22 * (int)_menuVerbs.size()) {
		const int verb = _menuVerbs[(size_t)(y - 70) / 22];
		r = buildCommand(verb, _menuObj, 0);
		if (r.kind == ClickResult::kCommand) {
			_menuObj = 0;
			_selVerb = 0;
		} else
			_selVerb = verb;                // (the verb waits for the second object)
		return r;
	}
	if (x >= 504 && x < 526 && y >= 371 && y < 466) {
		// the inventory's scroll arrows (regions 1 and 2 of the strip's window)
		if (y < 420 && _stripRow > 0)
			_stripRow--;
		else if (y >= 426)
			_stripRow++;               // (clamped when the strip is next built)
		return r;
	}
	int obj = _game.picRegions().clickTarget(x, y);
	// a party member's portrait (the original's regions of type 100 name the object): its verb menu opens; the message window's lower rows are plain
	const std::vector<PartyMember> members = party();
	for (size_t i = 0; i < members.size(); i++) {
		const Common::Rect box = Screen::portraitSlot((int)i);
		if (x >= box.left && x < box.right && y >= box.top && y < box.bottom) {
			// the bag in the lower right corner: this member's belongings are listed (handle_click_event?, 0x12F75)
			if (x - box.left > 0x20 && y - box.top > 0x20 && !_game.bitset_test(0xCD8AC, 9, 0)) {
				_game.wr32(0xA7E48, (uint32_t)members[i].object);
				_stripRow = 0;
				_menuObj = 0;
				_canvasDirty = true;
				return r;
			}
			// with nothing picked yet, a click names who is to act ("Shella, climb ..."); the next one is on what they act (handle_click_event?, 0x12FCC)
			if (!_actor && !_menuObj) {
				_actor = members[i].object;
				return r;
			}
			obj = members[i].object;
			_tail = 0;
			_fullRow = false;
		}
	}
	if (x >= 190 && x < 190 + 63 * 5 && y >= 370 && y < 370 + 104) {
		// an inventory icon: the object goes in the hand and its verb menu opens
		inventory(stripOwner());
		size_t slot = (size_t)(x - 190) / 63 + 5 * ((size_t)(y - 370) / 52);
		obj = 0;
		if (slot < _stripObjects.size())
			obj = (int)_stripObjects[slot];
		// (with another object selected, the click uses that one on this: below)
		if (obj && !(_menuObj && _menuObj != obj)) {
			_game.wr16(0xA7E54, (uint32_t)obj);
			_heldFromStrip = obj;
			_selVerb = 0;
			_menuWords = verbMenu(obj);
			_menuObj = obj;
			r.kind = ClickResult::kMenu;
			r.dobj = obj;
			return r;
		}
	}
	if (_menuObj && obj && obj != _menuObj) {
		// a click on another object while one is selected: it is the second object, with the verb picked from the menu if any
		r = buildCommand(_selVerb, _menuObj, obj);
		if (r.kind == ClickResult::kCommand) {
			_menuObj = 0;
			_selVerb = 0;
			return r;
		}
	}
	_selVerb = 0;
	_menuObj = 0;
	if (!obj)
		_actor = 0;
	if (obj) {
		_menuWords = verbMenu(obj);
		_menuObj = obj;
		r.kind = ClickResult::kMenu;
		r.dobj = obj;
	}
	return r;
}

/** The verb a held object is used with by default: the object's own first verb (the verbs after the generic ones its menu starts with). */
std::string Interface::commandText(int obj, int iobj, int verb) {
	uint32_t sp = _game.sp;
	_game.sp -= 512;
	const uint32_t buf = 0x7E300000u;
	for (int i = 0; i < 256; i++)
		_game.wr8(buf + i, 0);
	_game.wr32(_game.sp + 128, buf);
	build_command_line_(_game, (uint32_t)_actor, (uint32_t)verb, (uint32_t)obj, (uint32_t)iobj, _game.sp + 128);
	_game.sp = sp;
	std::string s;
	for (int i = 0; i < 255 && _game.rd8(buf + i); i++)
		s += (char)_game.rd8(buf + i);
	return s;
}

int Interface::panelObject(int x, int y) {
	const std::vector<PartyMember> members = party();
	for (size_t i = 0; i < members.size(); i++) {
		const Common::Rect box = Screen::portraitSlot((int)i);
		if (x >= box.left && x < box.right && y >= box.top && y < box.bottom)
			return members[i].object;
	}
	if (x >= 190 && x < 190 + 63 * 5 && y >= 370 && y < 370 + 104) {
		inventory(stripOwner());
		const size_t slot = (size_t)(x - 190) / 63 + 5 * ((size_t)(y - 370) / 52);
		if (slot < _stripObjects.size())
			return (int)_stripObjects[slot];
	}
	return 0;
}

std::string Interface::hoverLabel(int x, int y) {
	int obj = panelObject(x, y);
	if (!obj)
		obj = _game.picRegions().objectAt(x, y);
	if (!obj)
		return std::string();
	uint32_t sp = _game.sp;
	_game.sp -= 512;
	const uint32_t buf = 0x7E300000u;
	for (int i = 0; i < 256; i++)
		_game.wr8(buf + i, 0);
	_game.wr32(_game.sp + 128, buf);
	_game.sp = sp;
	(void)buf;
	return _game.str(object_get_display_name_(_game, (uint32_t)obj, 0));
}

bool Interface::begin() {
	Common::Bytes a, b;
	if (!_pics.file("SHAN101.FNT", a) || !_font101.load(a) || !_pics.file("SHAN110.FNT", b) || !_font110.load(b))
		return false;
	if (!_pics.file("SHAN010.FNT", a) || !_font010.load(a))
		return false;
	if (_pics.file("SHAN102.FNT", a) && _font102.load(a))
		_game.journalFont = &_font102;
	// what the start of a new game has told the journal: the title, the place and the first page of entries (the original's table at the start, checked by journal_diff)
	{
		const int starts[] = {1, 2, 11, 12, 13, 14, 15};
		for (size_t i = 0; i < sizeof starts / sizeof starts[0]; i++)
			_game.journalMark(starts[i]);
		_game.wr32(_game.sp - 64, 15);
		_game.wr32(_game.sp - 60, 0);
		_game.journal_add_entries_(0, _game.sp - 64);
	}
	_fontsLoaded = true;
	_game.liveRoomRefresh = true;
	enterRoom();
	return true;
}

void Interface::collectDialogs() {
	std::vector<Game::Dialog> d = _game.dialogs();
	std::string after = _game.textAfterDialogs();
	// a pause with nothing after it changes nothing on the screen
	while (!d.empty() && d.back().pause && after.empty()) {
		after = d.back().before;
		d.pop_back();
		if (d.empty()) {
			_game.clearDialogs();
			_game.conversed = false;
			return;                      // (the message has all of it already)
		}
	}
	if (d.empty()) {
		if (_game.conversed || _saidBeforeCut)
			setMessage(_game.textAfterDialogs());       // (the lines and the text between them have been shown)
		_game.conversed = false;
		if (!_cutActive)                  // (a line of the video's own with nothing to say leaves it for the command's end)
			_saidBeforeCut = false;
		return;
	}
	// text printed between and after the conversations: the message is only what came first
	std::vector<Game::Dialog> queued = d;
	const bool paused = queued[0].pause != 0 || !queued[0].cut.empty();
	bool between = _game.conversed || paused;
	for (size_t i = 1; i < queued.size(); i++)
		between = between || !queued[i].before.empty();
	_afterDialog.clear();
	if (paused) {
		setMessage(std::string());
		_afterDialog = after;
	} else if (between || !after.empty()) {
		setMessage(queued[0].before);
		_afterDialog = after;
	}
	if (!paused)
		queued[0].before.clear();
	_game.conversed = false;
	_pauseSpent = 0;
	_dialog = linesFor(queued);
	_dialogPos = 0;
	_dialogWait = !_message.empty();
	_game.clearDialogs();
	speakLine();
}

std::vector<Interface::DialogLine> Interface::linesFor(const std::vector<Game::Dialog> &d) {
	std::vector<DialogLine> lines;
	for (size_t i = 0; i < d.size(); i++) {
		uint32_t id = d[i].id;
		if (!d[i].before.empty() || !d[i].cut.empty()) {
			DialogLine told;
			told.speaker = 0;
			told.narration = true;
			told.text = d[i].before;
			told.portrait = 0;
			told.voice = 0;
			told.pause = d[i].pause;
			told.cut = d[i].cut;
			// printing goes on in the same window until a page break (\v): what has not been broken off stays above what follows
			if (!lines.empty() && (lines.back().pause || !lines.back().cut.empty()) && !lines.back().text.empty() && lines.back().text[lines.back().text.size() - 1] != 11)
				told.text = lines.back().text + told.text;
			lines.push_back(told);
		}
		for (int guard = 0; id < 3403 && guard < (d[i].single ? 1 : 64); guard++) {         // the chain of descriptors: layout/speaker, text, next
			uint32_t rec = 0xBBA0Eu + id * 6;
			DialogLine line;
			line.speaker = _game.rd16(rec);
			const uint32_t words = _game.rd32(0xB66F0u + (uint32_t)_game.rd16(rec + 2) * 4);        // (sub_25B60: the message id of the line's text from a table)
			if (words)
				line.text = _game.str(words);
			line.portrait = 0;
			line.voice = id;
			// the speaker table: 0x4E-byte records keyed by the layout word, the portrait picture at +2; the layouts 0x100-0x300 keep the speaker the call named
			unsigned key = line.speaker >= 0x100 && line.speaker <= 0x300 ? d[i].flags : line.speaker;
			for (unsigned k = 0; k < 0x61; k++)
				if (_game.rd16(0xC2876u + k * 0x4E) == key) {
					line.portrait = _game.rd16(0xC2876u + k * 0x4E + 2);
					line.record = 0xC2876u + k * 0x4E;
					break;
				}
			if (!line.portrait)                     // (a voice with no portrait: the original draws no frame; picture 0 is the compass)
				line.narration = true;
			if (!line.text.empty())                 // (a line with no words is passed over, as in the original)
				lines.push_back(line);
			uint32_t next = _game.rd16(rec + 4);
			if (next >= 0x8000)
				break;
			id = next;
		}
	}
	return lines;
}

void Interface::setMessage(const std::string &text) {
	_message = text;
	Screen scratch;
	scratch.showMessage(_font110, _message);
	_tail = scratch.tail();
	_fullRow = !_message.empty() && scratch.messageLines() < 2;
}

bool Interface::renderDialogLine(Screen &screen, const DialogLine &line) {
	if (line.narration) {
		// while an animation is still to come, the room stays as it was before the command
		bool before = false;
		for (size_t i = _dialogPos; i < _dialog.size() && !before; i++)
			before = !_dialog[i].cut.empty() && _dialog[i].cut[0].kind == Game::CutEvent::Pictures;
		bool after = false;                      // past an animation nothing redraws the room: its last frame stays
		for (size_t i = 0; i < _dialogPos && !after; i++)
			after = !_dialog[i].cut.empty() && _dialog[i].cut[0].kind == Game::CutEvent::Pictures;
		if (before)
			screen = _before;
		else if (after)
			screen = _frames;
		else if (!drawScreen(screen, _font101))
			return false;
		screen.showMessage(_font110, line.text);
		return true;
	}
	const Legend::PicImage *p = _pics.get(line.portrait);
	if (p && line.record && _portrait.record() == line.record)
		p = &_portrait.image();
	Common::Bytes pic0;
	if (!p || !_pics.file("SHAN000.PIC", pic0) || !_art.load(pic0))
		return false;
	screen.showDialogLine(_art, *p, _font110, line.text);
	return true;
}

void Interface::startDialog(unsigned id, unsigned speaker) {
	_game.show_dialog_(id, speaker, 0);
	collectDialogs();
}

void Interface::pointerClicked(int x, int y) {
	if (cutRunning()) {                           // a click skips the step
		cutSkip();
		return;
	}
	if (journalOpen()) {
		if (_edit != kNoEdit) {
			if (_edit == kNotFound)
				_edit = kNoEdit;
			return;
		}
		const int pages = (int)_game.rd16(_game.rd32(0xC6688) + 2);
		bool link = false;
		for (size_t i = 0; i < _journalLinks.size() && !link; i++)
			if (x >= 177 && x < 452 && y >= _journalLinks[i].y0 && y < _journalLinks[i].y1) {
				_journalPage = _journalLinks[i].page;
				link = true;
			}
		// the original's regions: the left page turns back (and shuts the book on page 1, where the pointer is an EXIT sign), the page itself and the right edge turn on
		const bool journal = _book == Game::kJournalBook, rows = y >= 43 && y < 423;
		const int rightEnd = journal ? 480 : 472;
		if (link) {
		}
		else if (rows && x < 177) {
			if (_journalPage > 1)
				_journalPage--;
			else
				closeJournal();
		} else if (journal && x >= 480 && x < 632)
			journalTab(x, y);
		else if (rows && x < rightEnd) {
			if (_journalPage < pages)
				_journalPage++;
		} else if (!journal || x < 478)
			closeJournal();                     // (outside the book)
		return;
	}
	if (x >= 545 && x < 635 && y >= 385 && y < 475 && (int16_t)_game.rd16(0xA7E54) == 48) {
		openBook(Game::kJournalBook);          // (the journal in the hand panel: an assumption, not seen in the original)
		return;
	}
	if (_journalPending) {
		_journalPending = false;
		openBook(Game::kJournalBook);
		return;
	}
	if (dialogActive()) {
		if (_dialogWait) {
			_dialogWait = false;
			speakLine();
		} else
			nextLine();
		return;
	}
	if (y >= 8 && y < 48 && x >= 550 && x < 632) {        // the two buttons at the top right: UNDO and the disk menu
		const bool undo = x < 588;
		if (undo)
			undoLast();
		else
			runRoutine([this]() { sub_221C4(_game, 0, 0); });
		return;
	}
	perform(click(x, y));
}

void Interface::rightClicked() {
	if (_cutActive || dialogActive() || journalOpen())
		return;
	_menuObj = 0;
	_selVerb = 0;
	_actor = 0;
	_menuWords.clear();
}

void Interface::nextLine() {
	const bool paused = _dialog[_dialogPos].pause != 0 || !_dialog[_dialogPos].cut.empty();
	const std::string shown = _dialog[_dialogPos].text;
	_dialogPos++;
	_pauseSpent = 0;
	_portrait.clear();
	speakLine();
	if (!dialogActive()) {
		// the conversation's end redraws the whole main screen: no leftover strip, only what was printed after it (a paused line with nothing after it stays)
		setMessage(_afterDialog.empty() && paused ? shown : _afterDialog);
		_afterDialog.clear();
	}
}

bool Interface::animatePortrait(const DialogLine &line, uint32_t ms) {
	if (line.narration || !line.record)
		return false;
	const Legend::PicImage *p = _pics.get(line.portrait);
	if (!p)
		return false;
	_portrait.show(line.record, *p);
	const bool talking = _game.voiceOn && _game.sound && _game.sound->voicePlaying();
	return _portrait.advance(_game, ms, talking, [this](uint32_t id) { return _pics.get(id); });
}

void Interface::perform(const ClickResult &r) {
	if (r.kind != ClickResult::kCommand)
		return;
	if (beforeCommand)
		beforeCommand();
	int room = _game.currentRoom();
	const int heldBefore = (int16_t)_game.rd16(0xA7E54);
	_message = run(r);
	if ((int16_t)_game.rd16(0xA7E54) == 48 && heldBefore != 48)
		_journalPending = true;           // (picking up the journal: its book opens at the next click)
	Screen scratch;
	scratch.showMessage(_font110, _message);
	if (scratch.tail())
		_tail = scratch.tail();
	else if (scratch.messageLines() == 2)
		_tail = 0;                     // (two lines: the strip an earlier full message left is gone)
	_fullRow = !_message.empty() && scratch.messageLines() < 2;
	if (r.iobj && (r.iobj == _game.rd16(0xA7E54) || r.dobj == _game.rd16(0xA7E54)) && !scratch.tail() && scratch.messageLines() < 2) {
		_tail = 0;                     // (an object of the inventory used on something clears the bottom rows altogether)
		_fullRow = false;
	}       // (one line: the window's bottom row is black all along)
	if (_game.currentRoom() != room) {
		enterRoom();
		_fullRow = false;
	} else
		refreshRoom();
	collectDialogs();
}

// UNDO. With nothing to go back to, the original's routine says so; after a successful load it jumps back to the main loop, which enters the room
// again and prints "[Undone.]" (the rest of the routine does not run).
void Interface::undoLast() {
	if (!_game.rd8(0xC2741)) {
		runRoutine([this]() { sub_2544C(_game, 0, 0); });
		return;
	}
	const int room = _game.currentRoom();      // (the original leaves the room that was current after it has loaded)
	if (!_game.undoLoad || !_game.undoLoad())
		return;
	_game.callObjectHandler(room, 0x18);
	_game.wr8(0xC2741, 0);               // (one step only)
	stateReplaced();
	std::string text = _game.readText(0xA0004);
	while (!text.empty() && (byte)text[text.size() - 1] < ' ')
		text.erase(text.size() - 1);
	runRoutine([this, &text]() { _game.say(text); });
}

void Interface::runRoutine(const std::function<void()> &routine) {
	const int room = _game.currentRoom();
	_menuObj = 0;
	drawScreen(_before, _font101);
	_game.clearOutput();
	_game.cutEvents.clear();
	routine();
	std::string text;
	for (size_t i = 0; i < _game.output().size(); i++)
		text += _game.output()[i];
	if (!text.empty()) {
		_message = text;
		Screen scratch;
		scratch.showMessage(_font110, _message);
		_tail = scratch.tail();
		_fullRow = scratch.messageLines() < 2;
	}
	if (_game.currentRoom() != room)
		enterRoom();
	collectDialogs();
	if (!_game.cutEvents.empty())
		startCutscene();
}

void Interface::startIntro() {
	if (!_fontsLoaded && !begin())
		return;
	std::vector<Game::CutEvent> v;
	auto add = [&v](Game::CutEvent::Kind k, const char *file, int a, int b) {
		Game::CutEvent e; e.kind = k; e.file = file; e.a = a; e.b = b;
		v.push_back(e);
	};
	auto video = [&](const char *file, int y) { add(Game::CutEvent::Video, file, 1, 0); v.back().y = y; };
	add(Game::CutEvent::Music, "", 0x4C, 0);
	video("LECPFIXD.FLC", 80);
	video("SHANNARA.FLC", 0);                   // (not in every copy: the title picture stands either way)
	add(Game::CutEvent::Title, "", 0x25, 0);
	add(Game::CutEvent::Music, "", 0x1E, 0);
	add(Game::CutEvent::Sound, "", 0x0D55, 1);
	video("OPEN3.FLC", 96);
	add(Game::CutEvent::Delay, "", 4000, 0);
	add(Game::CutEvent::Music, "", -1, 0);
	add(Game::CutEvent::Voice, "", 0x0D56, 0);
	add(Game::CutEvent::Music, "", 0x4B, 0);
	for (int k = 0; k < 10; k++) {              // the table at 0x23620: 52-byte records, the file name and four (frame, sound) pairs
		const uint32_t rec = 0x23620u + 52u * (uint32_t)k;
		std::string name;
		for (uint32_t i = 0; i < 20 && _game.rd8(rec + i); i++)
			name += (char)_game.rd8(rec + i);
		video(name.c_str(), 80);
		for (int c = 0; c < 4; c++)
			if (_game.rd32(rec + 24 + 8 * c))
				v.back().cues.push_back(std::make_pair((int)_game.rd32(rec + 20 + 8 * c), (int)_game.rd32(rec + 24 + 8 * c)));
	}
	_cut.swap(v);
	_cutPos = 0;
	_cutActive = _intro = true;
	_cutFlicOk = _picShown = _picOn = _titleOn = _cutVideoFg = false;
	_cutWait = _cutSound = 0;
	cutNext();
}

void Interface::endIntro() {
	_intro = _titleOn = false;
	_cutActive = _cutFlicOk = false;
	_cut.clear();
	if (_game.sound) {
		_game.sound->stopSound(-2);
		_game.sound->stopSound(0x0D56);
	}
	if (_game.music) {
		_game.music->stop();
		const uint32_t sp = _game.sp;
		_game.sp -= 256;
		_game.play_music_entry_(0x32, 0, _game.sp + 128);
		_game.sp = sp;
	}
	_canvasDirty = true;
	startGame();
}

void Interface::startGame() {
	_game.clearOutput();
	_game.callObjectHandler(_game.currentRoom(), 0x19);
	_game.callObjectHandler(_game.currentRoom(), 9);
	std::string text;
	for (size_t i = 0; i < _game.output().size(); i++)
		text += _game.output()[i];
	if (!text.empty())
		setMessage(text);
	collectDialogs();
}

void Interface::cutCues() {
	for (size_t i = 0; i < _cues.size(); i++)
		if (_cues[i].first == _cutFrameNo && _game.sound) {
			const int id = _cues[i].second;
			_game.effect(id, 1);
			if ((id >= 0x0D7F && id <= 0x0D82) || id == 0x0DA3)          // (sub_23838: these play quieter)
				_game.sound->setSoundVolume(id, 0x40);
		}
}

bool Interface::keyPressed(int key) {
	if (_intro) {
		if (key == 27 || key == 13)
			endIntro();
		return true;
	}
	if (journalOpen()) {
		if (_edit != kNoEdit)
			return journalType(key);
		if (key != '+' && key != '-')
			return false;
		journalKey(key);
		return true;
	}
	if (_cutActive || dialogActive())
		return false;
	if (key >= 0x147 && key <= 0x151 && _game.onMap()) {        // the arrows and the keypad walk the party
		mapStep([this, key]() { _game.mapKey(key); });
		return true;
	}
	if (key >= 'a' && key <= 'z')
		key -= 'a' - 'A';
	if (key == 'H' || key == '?' || key == '/' || key == 0x13B)
		runRoutine([this]() { help_menu_(_game, 0); });
	else if (key == 'Q' || key == 0x1B || key == 3)
		runRoutine([this]() { sub_2A1F0(_game, 0, 0); });
	else if (key == 'S' || key == 0x13F)
		_game.hostRequest = Game::kSave;
	else if (key == 'R' || key == 0x140)
		_game.hostRequest = Game::kRestore;
	else
		return false;
	return true;
}

void Interface::tutorialSetup() {
	// sub_1F720: the party the tutorial shows, standing in Leah
	runRoutine([this]() { sub_1F720(_game, 0); });
}

void Interface::openBook(uint32_t book) {
	_book = book;
	_game.wr32(0xC6688, _game.rd32(book + 0x16));       // the journal routines work on this book's table while it is shown
	_journalArtLoaded = false;
	_journalPage = 1;
}

void Interface::closeJournal() {
	if (!journalOpen())
		return;
	_journalPage = 0;
	_edit = kNoEdit;
	_found = 0;
	_inNotes = false;
	if (_book != Game::kJournalBook) {
		_book = Game::kJournalBook;
		_game.wr32(0xC6688, _game.rd32(_book + 0x16));
		_journalArtLoaded = false;
		return;
	}
	if (_game.rd16(0xA7E54) == 48)
		_heldFromStrip = 48;       // the journal now shows in the strip as well
	_message.clear();
	_tail = 0;
	_fullRow = false;
}

bool Interface::openJournalArt() {
	if (_journalArtLoaded)
		return true;
	static const unsigned entries[5] = {24, 25, 26, 29, 30};
	const Legend::PicImage *book = _pics.get(_game.rd16(_book));
	if (!book)
		return false;
	_journalArt.book = *book;
	_journalArt.bare = _book != Game::kJournalBook;
	for (int i = 0; i < 5 && !_journalArt.bare; i++) {
		const Legend::PicImage *t = _pics.get(0x0700 | entries[i]);
		if (!t)
			return false;
		_journalArt.tabs[i] = *t;
	}
	_journalArtLoaded = true;
	return true;
}

/** The entries of a journal page from the game's table (what sub_74914 prints): every record whose page is this one. An entry that leads to another page (sub_73CB8) is red and a link. */
std::vector<Screen::JournalText> Interface::journalEntries(int page) {
	std::vector<Screen::JournalText> out;
	_journalLinks.clear();
	for (int r = 1; r < 400; r++) {
		const uint32_t rec = _game.journalRec(r);
		if (_game.rd16(rec + 2) == 0xFFFF)
			break;
		if ((int)(_game.rd16(rec + 18) >> 2) != page)
			continue;
		Screen::JournalText t;
		t.y = (int)(int16_t)_game.rd16(rec + 20);
		t.text = _game.str(_game.rd32(rec + 4));
		t.red = false;
		if (const uint32_t pic = _game.rd16(rec + 8))
			if (const Legend::PicImage *p = _pics.get(pic)) {
				t.pic = p;
				t.picX = 177 + (275 - p->width) / 2;
				t.picY = 43 + t.y + _game.journalHeight(t.text);
			}
		int target = 0;
		const int parent = (int)_game.rd16(rec + 14), child = (int)_game.rd16(rec + 16);
		if (parent && (int)(_game.rd16(_game.journalRec(parent) + 18) >> 2) != page)
			target = (int)(_game.rd16(_game.journalRec(parent) + 18) >> 2);
		else if (child && (int)(_game.rd16(_game.journalRec(child) + 18) >> 2) != page)
			target = (int)(_game.rd16(_game.journalRec(child) + 18) >> 2);
		if (target) {
			t.red = true;
			JournalLink l;
			l.y0 = 43 + t.y;
			l.y1 = 43 + t.y + _game.journalHeight(t.text) - 4;
			l.page = target;
			_journalLinks.push_back(l);
		}
		out.push_back(t);
	}
	return out;
}

// The journal's right side (sub_73C60's regions, sub_741E4): the tabs at x 480..510 - the arrow before, Find, the arrow after, Notes, Index - and the feather, which writes a note.
void Interface::journalTab(int x, int y) {
	if (x >= 510) {
		if (y >= 35 && y < 313) {
			_edit = kNote;
			_editText.clear();
		}
		return;
	}
	if (y >= 51 && y < 80)
		findStep(-1);
	else if (y >= 80 && y < 156) {
		_edit = kFind;
		_editText.clear();
	} else if (y >= 156 && y < 184)
		findStep(1);
	else if (y >= 304 && y < 380 && !_inNotes) {
		_inNotes = true;
		if (const int page = _game.journalPageOf((int)_game.journal_find_entry_(0xE7, 0)))
			_journalPage = page;
	} else if (y >= 380 && y < 452 && _inNotes) {
		_inNotes = false;
		if (const int page = _game.journalPageOf((int)_game.journal_find_entry_(1, 0)))
			_journalPage = page;
	}
}

void Interface::findStep(int dir) {
	if (!_found)
		return;
	if (const int r = _game.journalSearch(_sought, _found, dir)) {
		_found = r;
		if (const int page = _game.journalPageOf(r))
			_journalPage = page;
	}
}

// A key for the box being typed into (sub_762A8: Enter takes the words, Escape leaves them).
bool Interface::journalType(int key) {
	if (_edit == kNotFound) {
		_edit = kNoEdit;
		return true;
	}
	if (key == 27)
		_edit = kNoEdit;
	else if (key == 8) {
		if (!_editText.empty())
			_editText.erase(_editText.size() - 1);
	} else if (key == 13) {
		if (_editText.empty())
			_edit = kNoEdit;
		else if (_edit == kNote) {
			_edit = kNoEdit;
			if (const int page = _game.journalAddNote(_editText))
				_journalPage = page;
		} else {
			_sought = _editText;
			_found = _game.journalSearch(_sought, 0, 1);
			_edit = _found ? kNoEdit : kNotFound;
			if (const int page = _game.journalPageOf(_found))
				_journalPage = page;
		}
	} else if (key >= 32 && key < 127 && _editText.size() < (_edit == kFind ? 13u : 247u))
		_editText += (char)key;
	return true;
}

void Interface::journalKey(int ch) {
	if (!journalOpen())
		return;
	const int pages = (int)_game.rd16(_game.rd32(0xC6688) + 2);
	if (ch == '+' && _journalPage < pages)
		_journalPage++;
	else if (ch == '-' && _journalPage > 1)
		_journalPage--;
}

bool Interface::render(Screen &screen) {
	if (!_fontsLoaded && !begin())
		return false;
	if (getenv("SHANNARA_TRACE_CUT"))
		fprintf(stderr, "render cut %d dialog %d pos %d ok %d q %d\n", (int)_cutActive, (int)dialogActive(), (int)_cutPos, (int)_cutFlicOk, (int)_cutIsQ);
	if (cutRunning()) {
		cutDraw(screen);
		return true;
	}
	if (_game.gameOverShown) {
		if (const Legend::PicImage *p = _pics.get(0x3200)) {      // game_over_screen?: SHAN050's picture fills the screen
			screen.showFullPicture(*p);
			return true;
		}
	}
	if (journalOpen()) {
		if (!openJournalArt())
			return false;
		const std::vector<Screen::JournalText> entries = journalEntries(_journalPage);
		Common::Bytes opening;
		const bool haveOpening = _pics.file("1910.FLC", opening);
		screen.showJournalPage(_journalArt, _font102, entries, _journalPage, haveOpening && !_journalArt.bare ? &opening : NULL);
		if (_edit != kNoEdit) {                     // (SHAN007 entries 27 and 28; where sub_75334 and sub_75CB0 put their windows)
			const bool note = _edit == kNote;
			if (const Legend::PicImage *box = _pics.get(note ? 0x071C : 0x071B))
				screen.drawJournalEntry(*box, _font102, note ? 150 : 474, note ? 124 : 86, note ? 270 : 139, _editText, _edit == kNotFound ? "Not found..." : "");
		}
		return true;
	}
	if (dialogActive() && !_dialogWait && _dialog[_dialogPos].narration)
		return renderDialogLine(screen, _dialog[_dialogPos]);
	if (dialogActive() && !_dialogWait) {
		const DialogLine &line = _dialog[_dialogPos];
		const Legend::PicImage *p = _pics.get(line.portrait);
		Common::Bytes pic0;
		if (p && _pics.file("SHAN000.PIC", pic0) && _art.load(pic0)) {
			screen.showDialogLine(_art, *p, _font110, line.text);
			return true;
		}
	}
	if (!drawScreen(screen, _font101))
		return false;
	if (!_message.empty())
		screen.showMessage(_font110, _message);
	if (!_menuObj && !_actor) {          // (with an actor picked the command line says it)
		std::string name = hoverLabel(_px, _py);
		if (!name.empty())
			screen.showHoverName(_font101, name);
	}
	return true;
}

std::string Interface::run(const ClickResult &r) {
	if (r.kind != ClickResult::kCommand)
		return std::string();
	_actor = 0;
	drawScreen(_before, _font101);       // (an animation of the command starts from this)
	_game.clearOutput();
	_game.setSubject(r.actor);   // (sub_1B9C8: the speaker word 0xCD92C is the actor)
	_game.wr8(0xADDE9, 0);       // (a command that takes no time sets it)
	_game.bookOpened = 0;
	_game.command(r.verb, r.dobj, r.iobj);
	// what follows every command in the original (sub_1B9C8): the turn message of the object at 0xADEB0 and of the room, then the turns pass
	// (advance_time?: the queued events count down and fire; 0xADEA8 turns, 1 unless the command said otherwise)
	_game.callObjectHandler(_game.rd16(0xADEB0), 7);
	_game.callObjectHandler(_game.currentRoom(), 7);
	advance_time_(_game, 0, _game.rd32(0xADEA8), 0, 1, 0);
	_game.wr32(0xADEA8, 1);
	_game.wr32(0xADE9C, _game.rd32(0xADE9C) + 1);
	_game.wr8(0xADDE9, 0);
	if (_game.bookOpened) {
		openBook(_game.bookOpened);
		_game.bookOpened = 0;
	}
	std::string text;
	for (size_t i = 0; i < _game.output().size(); i++)
		text += _game.output()[i];
	return text;
}

uint32_t sub_1D818(Game &g, uint32_t argp);
uint32_t sub_1D970(Game &g, uint32_t eax, uint32_t argp);

uint32_t refresh_room_(Game &g, uint32_t ecx, uint32_t argp);
uint32_t object_get_prop_a_(Game &g, uint32_t eax, uint32_t);

void Interface::stateReplaced() {
	_message.clear();
	_afterDialog.clear();
	_dialog.clear();
	_dialogPos = 0;
	_dialogWait = false;
	_game.clearDialogs();
	closeJournal();
	_game.bookOpened = 0;
	_journalPending = false;
	_heldFromStrip = 0;
	_tail = 277;
	_fullRow = false;
	_cutActive = _lineCut = _picShown = _picOn = _intro = _titleOn = false;
	_game.clear_pic(0xCC6FC, 0);      // (the original's restart: the room picture and what lies on it are loaded again)
	enterRoom();
}

// The screen's redraw after a command (events 0x20 and 0x40): refresh_room? keeps the picture it has, but the room's handler lays or takes away
// the pictures of objects that came or went (setup_pic_regions?).
void Interface::refreshRoom() {
	const bool live = _game.liveRoomRefresh;
	_game.liveRoomRefresh = true;
	const uint32_t sp = _game.sp;
	_game.sp -= 256;
	refresh_room_(_game, 0, _game.sp + 128);
	_game.sp = sp;
	_game.callObjectHandler(_game.currentRoom(), 0x17);
	_game.liveRoomRefresh = live;
}

void Interface::enterRoom() {
	_menuObj = 0;
	_canvasDirty = true;
	bool live = _game.liveRoomRefresh;
	_game.liveRoomRefresh = true;
	uint32_t sp = _game.sp;
	_game.sp -= 256;
	refresh_room_(_game, 0, _game.sp + 128);
	_game.sp = sp;
	_game.callObjectHandler(_game.currentRoom(), 0x17);
	_game.liveRoomRefresh = live;
	_game.mapReload();           // (arriving on the overland map: it draws itself and lays out its regions, event 0x40)
}

void Interface::gotoRoom(int room) {
	_game.wr16(0xADE96, (uint32_t)room);
	enterRoom();
}

unsigned Interface::exits() {
	uint32_t sp = _game.sp;
	_game.sp -= 256;
	uint32_t m = sub_1D818(_game, _game.sp + 128);
	_game.sp = sp;
	return m;
}

int Interface::stripOwner() {
	const int owner = (int16_t)_game.rd16(0xA7E48);
	return owner > 0 && _game.partyHasMember(owner) ? owner : 3;
}

std::vector<uint32_t> Interface::inventory(int member) {
	uint32_t sp = _game.sp;
	_game.sp -= 256;
	uint32_t list = sub_1D970(_game, (uint32_t)member, _game.sp + 128);
	_game.sp = sp;
	std::vector<uint32_t> icons;
	const uint32_t held = _game.rd16(0xA7E54);
	_stripObjects.clear();
	const uint32_t count = _game.rd32(0xCD910);
	if (_stripRow * 5 >= count)
		_stripRow = count > 5 ? (count - 1) / 5 : 0;
	for (uint32_t i = 0; i < count && i < 96; i++)
		if (!held || (int)held == _heldFromStrip || _game.rd32(list + 8 * i + 4) != held) {          // (the list is {icon, object} pairs; an object picked up into the hand leaves the strip, one selected from it stays, highlighted)
			icons.push_back(_game.rd32(list + 8 * i));
			_stripObjects.push_back(_game.rd32(list + 8 * i + 4));
		}
	// only the rows scrolled to: the icons and objects from the first shown row on
	const size_t skip = std::min(_stripRow * 5, icons.size());
	icons.erase(icons.begin(), icons.begin() + (long)skip);
	_stripObjects.erase(_stripObjects.begin(), _stripObjects.begin() + (long)skip);
	return icons;
}

void Interface::provideSizes() {
	_game.pictureSize = [this](uint32_t id, int &w, int &h) {
		const Legend::PicImage *p = _pics.get(id);
		if (!p)
			return false;
		w = p->width;
		h = p->height;
		return true;
	};
}

bool Interface::drawScreen(Screen &screen, const Legend::Font &verbFont) {
	screen.setTail(_tail);
	screen.setFullRow(_fullRow);
	Common::Bytes pic0;
	if (!_pics.file("SHAN000.PIC", pic0) || !_art.load(pic0))
		return false;
	screen.drawMainFrame(_art.backdrop);
	std::vector<int> others;
	const std::vector<PartyMember> members = party();
	for (size_t i = 1; i < members.size(); i++)
		others.push_back(members[i].picture);
	int lit = 0;
	for (size_t i = 0; i < members.size(); i++)
		if (members[i].object == stripOwner())
			lit = (int)i;
	screen.drawInterface(_art, exits(), others, lit);
	if (const Legend::PicImage *slot = _pics.get(0x0100)) {
		std::vector<uint32_t> ids = inventory(stripOwner());
		std::vector<const Legend::PicImage *> icons;
		int selected = -1;
		for (size_t i = 0; i < ids.size() && i < 10; i++) {
			icons.push_back(_pics.get(ids[i]));
			if (_menuObj && i < _stripObjects.size() && (int)_stripObjects[i] == _menuObj)
				selected = (int)i;
		}
		screen.drawInventory(*slot, icons, selected);
	}
	if (int held = (int16_t)_game.rd16(0xA7E54)) {          // the object in the hand (word_A7E54): its icon in the bottom right panel
		if (const Legend::PicImage *icon = _pics.get(object_get_prop_a_(_game, (uint32_t)held, 0)))
			screen.drawHeldItem(*icon);
	}
	if (_game.onMap())
		drawMap(screen);
	else
		drawRoom(screen);
	if (_menuObj) {
		screen.showVerbs(verbFont, _menuWords);
		const int target = _game.picRegions().clickTarget(_px, _py);
		if (target && target != _menuObj && (_selVerb || _menuObj == (int16_t)_game.rd16(0xA7E54)))
			screen.showCommandLine(verbFont, commandText(_menuObj, target, _selVerb));      // what a click here would do
		else
			screen.showCommandLine(verbFont, commandText(_menuObj, 0, _selVerb));
	} else if (_actor) {
		screen.showCommandLine(verbFont, commandText(_game.picRegions().clickTarget(_px, _py), 0, 0));
	}
	return true;
}

void Interface::drawMap(Screen &screen) {
	const Common::Rect pw = Screen::pictureWindow();
	const Legend::PicImage *map = _pics.get(_game.rd16(0xD0296));
	if (!map)
		return;
	screen.showMapPart(*map, (int16_t)_game.rd16(0xD029C), (int16_t)_game.rd16(0xD029E));
	for (size_t i = 0; i < _game.mapSprites.size(); i++)
		if (const Legend::PicImage *p = _pics.get(_game.mapSprites[i].id))
			screen.drawSprite(*p, _game.mapSprites[i].x, _game.mapSprites[i].y, pw);
}

void Interface::drawRoom(Screen &screen) {
	Common::Rect pw = Screen::pictureWindow();
	const Legend::PicImage *room = _game.roomPicture() ? _pics.get(_game.roomPicture()) : NULL;    // (0: a dark room; picture 0 is the compass)
	if (room)
		screen.showRoomPicture(*room);
	const std::vector<uint32_t> &ov = _game.overlays();
	for (size_t i = 0; i < ov.size(); i++) {
		if (const Legend::PicImage *p = _pics.get(ov[i]))
			screen.drawPicture(*p, pw.left + p->x, pw.top + p->y);
	}
	syncAnimations();
	// the animation frames already shown: the canvas holds exactly the XOR of those over the plain room
	const int w = 528, h = 293;
	if (_canvas.size() == (size_t)(w * h))
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				screen.surface().put(pw.left + x, pw.top + y, _canvas[(size_t)y * w + x]);
}

// ---- picture animations -------------------------------------------------------------------------------------------------------------------------------

uint32_t Interface::picDelay(const Legend::PicImage &p) {       // get_pic_delay: 50 ms times the base byte plus a random part of 50 ms times the random byte
	_rand = _rand * 1103515245u + 12345u;
	uint32_t r = (_rand >> 8) & 0x7FFFFF;
	return 50u * p.delayBase + r % (50u * p.delayRandom + 1);
}

/** Notices that the game asked for other animations (a new room) and restarts: the canvas is the plain room again, the sequences wait for their first delay. */
void Interface::syncAnimations() {
	Common::Rect pw = Screen::pictureWindow();
	const int w = 528, h = 293;
	if (_animGen == _game.animationGeneration() && _canvas.size() == (size_t)(w * h) && !_canvasDirty && _builtRoom == _game.roomPicture() && _builtOverlays == _game.overlays())
		return;
	_builtRoom = _game.roomPicture();
	_builtOverlays = _game.overlays();
	// the plain room into the canvas
	Screen tmp;
	const Legend::PicImage *room = _game.roomPicture() ? _pics.get(_game.roomPicture()) : NULL;    // (0: a dark room; picture 0 is the compass)
	if (room)
		tmp.showRoomPicture(*room);
	const std::vector<uint32_t> &ov = _game.overlays();
	for (size_t i = 0; i < ov.size(); i++)
		if (const Legend::PicImage *p = _pics.get(ov[i]))
			tmp.drawPicture(*p, pw.left + p->x, pw.top + p->y);
	_canvas.assign((size_t)(w * h), 0);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			_canvas[(size_t)y * w + x] = tmp.surface().get(pw.left + x, pw.top + y);
	_canvasDirty = false;
	_animGen = _game.animationGeneration();
	_seq.clear();
	const std::vector<Game::PicSequence> &q = _game.sequences();
	for (size_t i = 0; i < q.size(); i++) {
		Seq s;
		s.dir = q[i].dir;
		s.cur = q[i].dir == -1 ? (int)q[i].count - 1 : 0;
		s.active = _game.animationRunning();
		s.next = _clock + q[i].delay;
		_seq.push_back(s);
	}
}

// a step of the map (the original's main loop sends it events all the time): its texts, conversations and a change of room
void Interface::mapStep(const std::function<void()> &step) {
	runRoutine(step);
	_menuWords.clear();
	// someone speaks: the walk stops (a blocked step would otherwise repeat its warning before anything could be clicked). Not a walk the game makes by
	// itself (dword 0xC6048, clicks ignored: stopping it would leave the party unable to move): that one goes on when the talk is over
	if (dialogActive() && !_game.rd32(0xC6048))
		_game.wr16(0xC6044, 0);
}

void Interface::advance(uint32_t ms) {
	if (dialogActive() && !_dialogWait && !_lineCut) {
		const DialogLine &line = _dialog[_dialogPos];
		if (line.pause > 0) {
			_pauseSpent += (int)ms;
			if (_pauseSpent >= line.pause)
				nextLine();
		} else {
			animatePortrait(line, ms);
			if (voiceOver(line, _heard))
				nextLine();
		}
	}
	if (_game.onMap() && !_cutActive && !dialogActive() && !journalOpen()) {
		for (_mapTime += ms; _mapTime >= 100; _mapTime -= 100)
			mapStep([this]() { _game.mapTick(); });
	}
	startCutscene();
	if (cutRunning())
		cutTick(ms);
	syncAnimations();
	for (uint32_t t = 0; t < ms; t += 10) {          // the original's main loop calls update_animation() often; 10 ms steps
		_clock += 10;
		updateAnimations();
	}
}

/** update_animation(1): every sequence whose time has come shows its current frame and steps on (forward and loop, or back and forth). */
void Interface::updateAnimations() {
	if (!_game.animationRunning())
		return;
	Common::Rect pw = Screen::pictureWindow();
	const int w = 528;
	const std::vector<Game::PicSequence> &q = _game.sequences();
	for (size_t i = 0; i < _seq.size() && i < q.size(); i++) {
		Seq &s = _seq[i];
		if (s.active && s.cur >= 0 && _clock >= s.next) {
			const Legend::PicImage *pic = _pics.get(q[i].first + (uint32_t)s.cur);
			if (!pic)
				break;
			s.next = _clock + picDelay(*pic);
			for (int y = 0; y < pic->height; y++)                       // display_pic: an XOR picture onto what is there
				for (int x = 0; x < pic->width; x++) {
					int px = pic->x + x, py = pic->y + y;
					if (px >= 0 && py >= 0 && px < w && (size_t)(py * w + px) < _canvas.size())
						_canvas[(size_t)py * w + px] ^= pic->pixels[(size_t)y * pic->width + x];
				}
			int n = (int)q[i].count;
			if (s.dir != 0) {
				int t = s.cur + s.dir;
				if (t < 0 || t >= n) {
					s.dir = -s.dir;
					t = s.cur + 2 * s.dir;
				}
				s.cur = t;
			} else {
				s.cur++;
				if (s.cur >= n)
					s.cur = 0;
			}
		}
	}
}

// ---- cutscenes -------------------------------------------------------------------------------------------------------------------------------------------------------------

void Interface::startCutscene() {
	if (_cutActive || _game.cutEvents.empty())
		return;
	// what was printed and said before the video is shown first (a choice in the video is asked while the command still runs)
	if (!_game.dialogs().empty()) {
		collectDialogs();
		_saidBeforeCut = true;            // (when the command ends, only what it printed afterwards stays)
	}
	if (_lineCut) {                       // (a line's animation is on: the video follows it)
		_heldCut.swap(_game.cutEvents);
		_game.cutEvents.clear();
		_heldPos = 0;
		_heldActive = true;
		return;
	}
	_picShown = false;
	_cut.swap(_game.cutEvents);
	_game.cutEvents.clear();
	_cutPos = 0;
	_cutActive = true;
	_cutFlicOk = false;
	_cutWait = _cutSound = 0;
	_cutVideoFg = false;
	if (!dialogActive())                  // (else cutTick begins when the lines are over)
		cutNext();
}

void Interface::cutSkip() {
	if (_titleOn) {                       // input at the title passes over the whole opening
		endIntro();
		return;
	}
	if (_cutSound && _game.sound)
		_game.sound->stopSound(_cutSound);
	_cutWait = 0;
	_cutSound = 0;
	_cutVideoFg = false;
	_picOn = false;
	cutNext();
}

void Interface::startLineCut(const std::vector<Game::CutEvent> &events) {
	_heldActive = _cutActive;
	_heldPos = _cutPos;
	_heldCut.swap(_cut);
	_cut = events;
	_cutPos = 0;
	_lineCut = _cutActive = true;
	_cutFlicOk = false;
	_cutWait = _cutSound = 0;
	_cutVideoFg = _picOn = _picShown = false;
	cutNext();
}

void Interface::speakLine() {
	_heard = false;
	if (!dialogActive() || _dialogWait)
		return;
	const DialogLine &line = _dialog[_dialogPos];
	if (!line.cut.empty())
		startLineCut(line.cut);
	else if (_game.sound && line.voice)
		_game.voice((int)line.voice);
}

void Interface::cutHold() {
	_cutHold = true;
	_cutHeld = false;
	startCutscene();
	if (!_cutActive)                      // nothing was recorded
		_cutActive = _cutHeld = true;
}

void Interface::cutRelease() {
	_cutHold = _cutHeld = _cutActive = false;
	_cutFlicOk = false;
	_cut.clear();
	_cutPos = 0;
}

int Interface::cutChoiceAt(int mode, int x, int y) {
	const Common::Rect pw = Screen::pictureWindow();
	const int px = x - pw.left, py = y - pw.top;
	if (mode == 1) {
		if (px >= 181 && px <= 344 && py >= 0 && py <= 215)
			return 1;
		return px >= 0 && px <= 527 && py >= 230 && py <= 292 ? 2 : 0;
	}
	if (px >= 0 && px <= 180 && py >= 0 && py <= 229)
		return 3;
	return px >= 345 && px <= 527 && py >= 0 && py <= 229 ? 4 : 0;
}

void Interface::cutLoadVideo(const std::string &name) {
	std::string up;
	for (size_t i = 0; i < name.size(); i++)
		up += (char)toupper((unsigned char)name[i]);
	const size_t dot = up.rfind('.');
	const std::string base = dot == std::string::npos ? up : up.substr(0, dot);
	_cutAcc = 0;
	_cutFlicOk = false;
	_cutIsQ = false;
	if (_pics.file((base + ".Q").c_str(), _cutData) && _cutQ.load(_cutData)) {      // (the original looks for the Q file first)
		_cutIsQ = true;
		_cutFlicOk = cutFrame();
	} else
		_cutFlicOk = _pics.file(up.c_str(), _cutData) && _cutFlic.load(_cutData) && _cutFlic.nextFrame();
}

bool Interface::cutFrame() {
	if (_cutIsQ) {
		Legend::QFrame f;
		return _cutQ.nextFrame(f);
	}
	return _cutFlic.nextFrame();
}

/** The next step of the list (the previous one is over). */
void Interface::cutNext() {
	while (_cutPos < _cut.size()) {
		const Game::CutEvent e = _cut[_cutPos++];
		if (getenv("SHANNARA_TRACE_CUT"))
			fprintf(stderr, "cut step %d kind %d %s %d %d\n", (int)_cutPos - 1, (int)e.kind, e.file.c_str(), e.a, e.b);
		switch (e.kind) {
		case Game::CutEvent::Pictures:
			_picFirst = e.a;
			_picCount = e.b;
			_picBack = e.file == "r";
			_picIndex = _picWait = 0;
			_picOn = true;
			if (!_picShown) {                 // the frames go onto the screen as it was before the command
				_frames = _before;
				if (_lineCut && dialogActive() && !_dialog[_dialogPos].text.empty())
					_frames.showMessage(_font110, _dialog[_dialogPos].text);
				_picShown = true;
			}
			_cutFlicOk = false;
			return;
		case Game::CutEvent::Music:
			if (_game.music && _game.musicOn) {
				if (e.a < 0)
					_game.music->fadeOut();
				else
					_game.music->play(e.a);
			}
			break;
		case Game::CutEvent::Title:
			_titleOn = true;
			_cutFlicOk = false;
			_cutWait = 4000;
			return;
		case Game::CutEvent::Video:
			_picShown = false;
			_cutY = e.y;
			_cues = e.cues;
			_cutFrameNo = 0;
			cutLoadVideo(e.file);
			if (_cutFlicOk)
				cutCues();
			if (e.a > 0 && _cutFlicOk) {            // plays in front, the step ends with its last loop
				_cutLoops = e.a;
				_cutVideoFg = true;
				return;
			}
			break;                                      // (-1: keeps looping behind the voice that follows; no file: nothing to show)
		case Game::CutEvent::Voice:
		case Game::CutEvent::Sound:
			_cutSound = e.a;
			if (_game.sound) {
				if (e.kind == Game::CutEvent::Voice)
					_game.voice(e.a);
				else
					_game.effect(e.a, e.b);
			}
			_cutY = -1;
			_cutWait = 1500;                            // (without a front end that tells when it ends: a fixed time)
			return;
		case Game::CutEvent::Delay:
			if (e.a > 0) {
				_cutWait = e.a;
				return;
			}
			break;
		case Game::CutEvent::Dialog:
			startDialog((unsigned)e.a, (unsigned)e.b);
			return;                                      // the conversation runs; cutTick goes on when it is over
		}
	}
	if (_lineCut) {                       // the line's animation is over: back to what was waiting, and on to the next line
		_lineCut = false;
		_cut.swap(_heldCut);
		_cutPos = _heldPos;
		_cutActive = _heldActive;
		_cutFlicOk = _picOn = _picShown = false;
		_canvasDirty = true;
		nextLine();
		return;
	}
	if (_intro) {
		endIntro();
		return;
	}
	if (_cutHold) {
		_cutHeld = true;                  // a choice follows: the last frame stays
		return;
	}
	_cutActive = false;
	_cutFlicOk = false;
	enterRoom();                          // the room is drawn again
}

void Interface::cutTick(uint32_t ms) {
	if (_cutHeld && !_lineCut)
		return;
	if (_titleOn) {                           // held while the tune plays (without music, four seconds)
		_cutWait -= (int)ms;
		if (_game.music && _game.musicOn ? !_game.music->playing() : _cutWait <= 0) {
			_titleOn = false;
			_cutWait = 0;
			cutNext();
		}
		return;
	}
	if (_picOn) {
		_picWait -= (int)ms;
		while (_picWait <= 0) {
			if (_picIndex >= _picCount) {
				_picOn = false;
				cutNext();
				return;
			}
			const int n = _picBack ? _picCount - 1 - _picIndex : _picIndex;
			_picIndex++;
			const Legend::PicImage *f = _pics.get((uint32_t)(_picFirst + n));
			if (!f)
				continue;
			_frames.drawAnimationFrame(*f);
			_picWait += std::max(30, 50 * (int)f->delayBase);
		}
		return;
	}
	if (_cutFlicOk) {
		_cutAcc += (int)ms;
		const int delay = _cutIsQ ? 1000 / _cutQ.fps() : (_cutFlic.frameDelay() > 0 ? _cutFlic.frameDelay() : 70);
		while (_cutAcc >= delay) {
			_cutAcc -= delay;
			_cutFrameNo++;
			if (_intro)
				cutCues();
			if (!cutFrame()) {                // the end: again (a loop of the step) or from the start
				if (_cutVideoFg && --_cutLoops <= 0) {
					_cutVideoFg = false;
					cutNext();
					return;
				}
				if (!(_cutIsQ ? _cutQ.load(_cutData) : _cutFlic.load(_cutData)) || !cutFrame()) {
					_cutFlicOk = false;
					break;
				}
			}
		}
	} else if (_cutVideoFg) {
		_cutVideoFg = false;
		cutNext();
		return;
	}
	if (_cutVideoFg)
		return;
	if (_cutSound && _game.sound && ms) {
		// a sound the front end can tell about: the step lasts as long as it plays (at least a moment, so that it has started)
		_cutWait -= (int)ms;
		if (_cutWait > 1400 || _game.sound->soundPlaying(_cutSound))
			return;
		_cutSound = 0;
		_cutWait = 0;
		cutNext();
		return;
	}
	if (_cutWait > 0) {
		_cutWait -= (int)ms;
		if (_cutWait > 0)
			return;
	}
	_cutSound = 0;
	cutNext();
}

void Interface::cutDraw(Screen &screen) {
	if (_picShown) {
		screen = _frames;
		return;
	}
	if (_titleOn) {
		screen.surface().clear(0);
		if (const Legend::PicImage *p = _pics.get(0x25))
			screen.showFullPicture(*p);
		return;
	}
	Legend::Surface &s = screen.surface();
	s.clear(0);
	if (!_cutFlicOk)
		return;
	if (_cutIsQ) {                                    // 640-pixel rows, a picture of blocks; played in the picture window's place on a black screen; the palette is 6-bit
		s.clear(0);
		const Common::Rect pw = _cutY >= 0 ? Common::Rect(0, _cutY, 640, 480) : Screen::pictureWindow();
		const int w = std::min(_cutQ.width(), pw.right - pw.left), h = std::min(_cutQ.height(), pw.bottom - pw.top);
		s.setPalette(_cutQ.palette());
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				s.put(pw.left + x, pw.top + y, _cutQ.video()[(size_t)y * 640 + x]);
		return;
	}
	const int w = _cutFlic.width(), h = _cutFlic.height();
	const byte *src = _cutFlic.pixels();
	s.setPalette(_cutFlic.palette());
	if (_cutY >= 0) {
		s.blit(0, _cutY, src, w, h);
		return;
	}
	if (w >= 640) {
		s.blit(0, 0, src, w, h);
		return;
	}
	const int ox = (640 - w * 2) / 2, oy = (480 - h * 2) / 2;       // 320x200 and the like: doubled
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			byte c = src[y * w + x];
			s.put(ox + 2 * x, oy + 2 * y, c);
			s.put(ox + 2 * x + 1, oy + 2 * y, c);
			s.put(ox + 2 * x, oy + 2 * y + 1, c);
			s.put(ox + 2 * x + 1, oy + 2 * y + 1, c);
		}
}

} // namespace Shannara
