#include "xanth/interface.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "xanth/verbs.h"

namespace Xanth {

Interface::Interface(Game &game, Display &display) : _game(game), _display(display), _files(NULL), _quit(false), _canUndo(false), _fromDefault(false), _defaultSel(-1), _putHover(false), _pendingObj(0), _selected(-1), _verb(0), _dobj(0) {
	_verbIds = initialVerbs();
	_display.setSystemHook([this](int what) { return system(what); });
}

int Interface::system(int what) {
	switch (what) {
	case 1:
		_game.newGame();
		start();
		return 1;
	case 2:
		return restoreGame() ? 1 : 0;
	case 3: {
		bool could = _canUndo;
		undo();
		return could ? 1 : 0;
	}
	case 4:
		_quit = true;
		return 1;
	case 5:
		showStatus();
		return 1;
	case 6:
		return saveGame() ? 1 : 0;
	}
	return 0;
}

namespace {
/** What the player's click or key does is one action of the main loop of the original: the room is not animated while it lasts (update_animation is called between the actions, not inside
 *  them), and the arrow comes back when it is dealt with (main and handle_key_event end with MouseCursor_SetSmallArrow). */
struct ArrowAfter {
	Display &d;
	Display::BusyScope busy;
	std::function<void()> done;                            // (what the action leaves on screen: the cell of the thing chosen first)
	explicit ArrowAfter(Display &display, std::function<void()> after = std::function<void()>()) : d(display), busy(display), done(after) {}
	~ArrowAfter() {
		d.setCursor(Display::Arrow);
		if (done)
			done();
	}
};
} // namespace

void Interface::showVerbs() {
	std::vector<std::string> names;
	for (size_t i = 0; i < _verbIds.size(); i++) {
		const VerbInfo *v = findVerb(_verbIds[i]);
		names.push_back(v ? v->name : "?");
	}
	_display.setVerbs(names);
}

void Interface::syncSelection() {
	_display.setSelectedObject(_dobj ? _dobj : _pendingObj);
}

void Interface::start() {
	ArrowAfter arrowBack(_display);
	showVerbs();
	_game.beginGame();
}

void Interface::startUp() {
	ArrowAfter arrowBack(_display);
	showVerbs();
	if (_files && !savedGames().empty()) {
		static const char *kYesNo[] = {"Yes", "No"};
		_display.loadFramePalette();                  // (the intro leaves a black screen with a black palette: the dialog goes over the black, with the interface's colours)
		if (_display.buttonDialog("Restore?", std::vector<std::string>(kYesNo, kYesNo + 2)) == 1 && restoreGame())
			return;                                   // (read_game_state(2) ends in the longjmp to the main loop: the rest of the start is not done)
	}
	_game.beginGame();
}

/** The short form of an object in the sentence line: its alternative name with an article ("the computer"), a proper name as it is. */
std::string Interface::shortName(int obj) {
	std::string alt = _game.objectNames.name(_game.state.objects.altNameOffset(obj));
	if (alt.empty() || _game.state.objects.hasAttr(obj, 2)) {
		std::string s = _game.print_obj(2, obj);
		return s.substr(s.find_first_not_of(' ') == std::string::npos ? s.size() : s.find_first_not_of(' '));        // (the sentence puts the space between the words itself)
	}
	return "the " + alt;
}

/** The verb of a sentence that has two things and no verb (build_command_line?): the table of 70 pairs {verb, thing, thing} of the original's data names it ("Throw the sword at the Prize"; a
 *  pair found the other way round turns the two things around), otherwise "Give" to a character (type 5) and "Put" to anything else. */
Interface::PairVerb Interface::verbForPair(int first, int second) {
	const int kTable = 0x3343, kFirst = 8, kRecords = 70;
	PairVerb r = {0, first, second};
	for (int i = 0; i < kRecords && !r.verb; i++) {
		const int verb = _game.exe16(kTable, kFirst + i * 6), a = _game.exe16(kTable, kFirst + i * 6 + 2), b = _game.exe16(kTable, kFirst + i * 6 + 4);
		if (a == first && b == second)
			r.verb = verb;
	}
	for (int i = 0; i < kRecords && !r.verb; i++) {
		const int verb = _game.exe16(kTable, kFirst + i * 6), a = _game.exe16(kTable, kFirst + i * 6 + 2), b = _game.exe16(kTable, kFirst + i * 6 + 4);
		if (a == second && b == first) {
			r.verb = verb;
			r.first = second;
			r.second = first;
		}
	}
	if (!r.verb)
		r.verb = _game.state.objects.type(second) == 5 ? 0x19 : 0x38;
	return r;
}

/** The preposition of a verb in the sentence line (build_command_line?): "on" becomes "in" for a second thing that is a container (attribute 0x11) or has the attribute 1, unless the verb is 0x59. */
std::string Interface::prepositionFor(const VerbInfo *info, int verb, int iobj) {
	std::string p = info && info->preposition ? info->preposition : "";
	if (p == "on" && iobj && verb != 0x59 && (_game.state.objects.hasAttr(iobj, 0x11) || _game.state.objects.hasAttr(iobj, 1)))
		return "in";
	return p;
}

void Interface::move(int x, int y) {
	_display.setMouse(x, y);
	int obj = _display.inventoryObjectAt(x, y);
	if (!obj)
		obj = _display.objectAt(x, y);
	// the line at the bottom of the picture: the sentence so far ("Look at the computer"), or just the name of the thing under the pointer
	std::string name;
	if (obj) {
		name = _game.objectNames.name(_game.state.objects.altNameOffset(obj));
		if (name.empty())
			name = _game.objectName(obj);
	}
	// a thing waits with its default verb and the pointer is over another one: the sentence turns into "Put the first on the second" (verb 0x38)
	bool putMode = _fromDefault && _pendingObj && !_dobj && obj && obj != _pendingObj;
	if (putMode) {
		const PairVerb pv = verbForPair(_pendingObj, obj);
		const int verb = pv.verb;
		const VerbInfo *info = findVerb(verb);
		if (info) {
			for (size_t i = 0; i < _verbIds.size(); i++)
				if (_verbIds[i] == verb)
					_display.selectVerb((int)i);
			_putHover = true;
			name = std::string(info->name) + " " + shortName(pv.first) + (info->preposition ? " " + prepositionFor(info, verb, pv.second) : std::string()) + " " + shortName(pv.second);
			_display.setHoverName(name);
			return;
		}
	}
	if (_putHover) {
		_putHover = false;
		_display.selectVerb(_defaultSel);
	}
	if (_verb) {
		const VerbInfo *info = findVerb(_verb);
		std::string line = info ? info->name : "";
		if (_dobj) {
			line += " " + shortName(_dobj);
			if (info && info->preposition)
				line += " " + prepositionFor(info, _verb, obj && info->objects > 0 && obj != _dobj ? obj : 0);
		}
		if (!obj && _pendingObj && !_dobj)
			obj = _pendingObj;
		if (obj && info && info->objects > 0 && obj != _dobj)
			line += " " + shortName(obj);
		name = line;
	}
	_display.setHoverName(name);
}

/** The verbs listed for a thing (the list its record points to in the original's table): its own, usually the special ones like "Push". */
std::vector<int> Interface::verbsOf(int obj) {
	std::vector<int> out;
	if (!_game.state.objects.valid(obj))
		return out;
	const byte *r = _game.state.objects.record(obj);
	int type = _game.state.objects.type(obj), at = type == 2 ? 0x18 : type == 4 ? 0x0A : (type == 3 || type == 5) ? 0x1C : -1;
	if (at < 0)
		return out;
	unsigned idx = r[at] | (r[at + 1] << 8);
	if (!idx)
		return out;
	for (int i = 0; i < 16; i++) {
		int w = _game.exe16(0x3000, (int)(0x4624 + idx * 2 + 2 + i * 2));
		if (!w)
			break;
		out.push_back(w);
	}
	return out;
}

/** The verb a thing gets when no verb is chosen (build_command_line?): TAKE for something portable that is not carried, else its own default verb,
 *  else LOOK_AT (0x45 for what is alive or one of the two special things). */
int Interface::defaultVerb(int obj) {
	if (_game.object_has_attr(obj, 0xC) && !_game.object_parent_is(obj, 1))
		return 0x44;
	int v = _game.object_get_default_verb(obj);
	if (v)
		return v;
	return (!_game.object_has_attr(obj, 0x17) && obj != 0x182 && obj != 0x183) ? 0x13 : 0x45;
}

void Interface::showObjectVerbs(int obj) {
	_pendingObj = obj;
	_fromDefault = true;
	_defaultSel = -1;
	_putHover = false;
	_extraIds = verbsOf(obj);
	std::vector<std::string> names;
	for (size_t i = 0; i < _extraIds.size(); i++) {
		const VerbInfo *v = findVerb(_extraIds[i]);
		names.push_back(v ? v->name : "?");
	}
	_display.setExtraVerbs(names);
	_verb = 0;
	int def = defaultVerb(obj);                          // the thing's usual verb is chosen already
	for (size_t i = 0; i < _extraIds.size(); i++)
		if (_extraIds[i] == def) {
			_verb = def;
			_defaultSel = 100 + (int)i;
			_display.selectVerb(100 + (int)i);
		}
	for (size_t i = 0; i < _verbIds.size() && !_verb; i++)
		if (_verbIds[i] == def) {
			_verb = def;
			_defaultSel = (int)i;
			_display.selectVerb((int)i);
		}
}

void Interface::click(int x, int y) {
	ArrowAfter arrowBack(_display, [this]() { syncSelection(); });
	if (_display.closeGrownText(x, y)) {          // (a text that covers the inventory goes away with a click on it or below it)
		move(x, y);
		return;
	}
	move(x, y);
	int v = _display.verbAt(x, y);
	if (v >= 0) {
		int id = v < 100 ? _verbIds[v] : _extraIds[v - 100];
		if (id == _verb && !_fromDefault) {       // the verb that is chosen is clicked again: not chosen any more
			_verb = 0;
			_dobj = 0;
			_selected = -1;
			_display.selectVerb(-1);
			move(x, y);
			return;
		}
		_fromDefault = false;
		_selected = v;
		_verb = id;
		int first = _dobj ? _dobj : _pendingObj;       // the thing clicked last, before this verb was chosen
		_dobj = 0;
		_display.selectVerb(v);
		const VerbInfo *info = findVerb(_verb);
		if (info && info->objects == 0 && _verb == 38 && first) {      // "Look" with a thing already clicked is "Look at" it
			_verb = 19;
			execute(first, 0);
		} else if (info && info->objects == 0) {       // a verb without objects ("Look") is a complete sentence
			execute(0, 0);
		} else if (first) {                      // a thing was clicked first: it is the (first) object
			if (info && info->objects == 2)
				_dobj = first;
			else
				execute(first, 0);
		}
		move(x, y);                           // the sentence line shows the verb
		return;
	}
	if (x >= 4 && x <= 24 && y >= 168 && y <= 181) {      // the WAIT button
		_verb = 80;
		_display.pressButton(0);
		execute(0, 0);
		return;
	}
	if (x >= 25 && x <= 45 && y >= 168 && y <= 181) {      // the disk button: the game menu
		_display.pressButton(1);
		diskMenu();
		return;
	}
	if (x >= 25 && x <= 45 && y >= 182 && y <= 195) {      // UNDO
		undo();
		_display.pressButton(3);
		return;
	}
	if (x >= 4 && x <= 24 && y >= 182 && y <= 195) {      // the MAP / PICT button: the picture window shows the map or the room
		dropSentence();
		_display.setMapMode(!_display.mapMode());
		move(x, y);
		return;
	}
	int arrow = _display.mapMode() ? _display.mapArrowAt(x, y) : -1;       // (a click on the map walks the way of the click)
	if (arrow < 0)
		arrow = _display.compassAt(x, y);
	if (arrow >= 0) {
		dropSentence();
		_verb = 0x51;                               // walk: the direction code is the arrow number + 1
		execute(arrow + 1, 0);
		return;
	}
	if (_display.scrollInventory(x, y))
		return;
	int obj = _display.inventoryObjectAt(x, y);
	if (!obj)
		obj = _display.objectAt(x, y, true);
	if (!obj) {                                  // a click on nothing: what was chosen so far is dropped (sub_1923E)
		if (_verb || _dobj || _pendingObj) {
			dropSentence();
			move(x, y);
		}
		return;
	}
	if (!_verb) {                                // no verb yet: the thing's own verbs are listed
		showObjectVerbs(obj);
		move(x, y);
		return;
	}
	if (_fromDefault && _pendingObj && !_dobj && obj != _pendingObj) {       // the first thing waits with its default verb: a second one is "Put the first on the second"
		const PairVerb pv = verbForPair(_pendingObj, obj);
		_verb = pv.verb;
		_putHover = false;
		execute(pv.first, pv.second);
		return;
	}
	const VerbInfo *info = findVerb(_verb);
	bool two = info && info->objects == 2;
	if (two && !_dobj) {
		_dobj = obj;
		_pendingObj = obj;
		_extraIds = verbsOf(obj);                    // the thing's own verbs are listed while the sentence waits for the second one
		std::vector<std::string> names;
		for (size_t i = 0; i < _extraIds.size(); i++) {
			const VerbInfo *vi = findVerb(_extraIds[i]);
			names.push_back(vi ? vi->name : "?");
		}
		_display.setExtraVerbs(names);
		move(x, y);
		return;
	}
	execute(two ? _dobj : obj, two ? obj : 0);
}

std::string Interface::slotName(int slot) const {
	char b[24];
	snprintf(b, sizeof(b), "XANTH%03d.SAV", slot);
	return b;
}

void Interface::dropSentence() {
	_verb = 0;
	_dobj = 0;
	_pendingObj = 0;
	_fromDefault = false;
	_selected = -1;
	_extraIds.clear();
	_display.setExtraVerbs(std::vector<std::string>());
	_display.selectVerb(-1);
}

void Interface::key(int k) {
	ArrowAfter arrowBack(_display, [this]() { syncSelection(); });
	if (k >= 'a' && k <= 'z')
		k -= 32;
	switch (k) {
	case 'H':
	case '?':
		dropSentence();
		help();
		break;
	case 'Z':
	case 0x13B:                                   // F1
		dropSentence();
		_verb = 80;
		_display.pressButton(0);
		execute(0, 0);
		break;
	case 0x13D:                                   // F3: the map
		dropSentence();
		_display.setMapMode(!_display.mapMode());
		break;
	case 0x13C:                                   // F2
		dropSentence();
		_display.pressButton(1);
		diskMenu();
		break;
	case 'U':
	case 0x13E:                                   // F4
		dropSentence();
		undo();
		_display.pressButton(3);
		break;
	case 0x13F:                                   // F5: the Save dialog (write_game_state(2)), then the screen is drawn again
		dropSentence();
		saveGame();
		_game.RoomItem_Draw(0x10);
		break;
	case 0x140:                                   // F6: the Restore dialog (read_game_state(2))
		dropSentence();
		restoreGame();
		_game.RoomItem_Draw(0x10);
		break;
	case 0x141:                                   // F7: the animations of the room off and on
		_display.setAnimations(!_display.animations());
		_game.Font_WriteMessage(_display.animations() ? "Animation enabled" : "Animation disabled");
		break;
	default:
		break;
	}
}

void Interface::undo() {
	_display.beginCommand();
	if (!_canUndo) {
		_game.Font_WriteMessage("[You can't use \"undo\" after that.]");
		return;
	}
	if (_game.state.load(_undoState)) {
		_canUndo = false;
		_game.RoomItem_Draw(0x10);
		_game.Font_WriteMessage(" [Undone.]");
	}
}

void Interface::doubleClick(int x, int y) {
	ArrowAfter arrowBack(_display, [this]() { syncSelection(); });
	if (_display.closeGrownText(x, y))
		return;
	int obj = _display.inventoryObjectAt(x, y);
	if (!obj)
		obj = _display.objectAt(x, y);
	if (!obj)
		return;
	_verb = defaultVerb(obj);
	execute(obj, 0);
}

namespace {

/** The recording of a tutorial (a help file of the original, the records "time type x y button" the original wrote while a game was played, and the pages of text between them),
 *  as the input of the game: the events come when their time has come (the time after an event is the record's first number, in milliseconds), a page of text is shown where
 *  it was recorded, Escape ends it. When it is over the input is the real one again. */
class Replay : public InputSource {
public:
	Replay(Display &display, InputSource *real, const Common::Bytes &file, const std::string &abortedPage) : _display(display), _real(real), _aborted(abortedPage), _pos(0), _due(0), _done(false) {
		std::vector<std::string> lines;
		std::string line;
		for (size_t i = 0; i < file.size(); i++) {
			if (file[i] == '\n') {
				lines.push_back(line);
				line.clear();
			} else if (file[i] != '\r') {
				line += (char)file[i];
			}
		}
		lines.push_back(line);
		for (size_t i = 0; i < lines.size(); i++) {
			unsigned long delta;
			unsigned type;
			int x, y, b;
			if (sscanf(lines[i].c_str(), "%lu %x %d %d %d", &delta, &type, &x, &y, &b) != 5)
				continue;
			Rec r;
			r.delta = (unsigned)delta;
			r.type = (int)type;
			r.x = x;
			r.y = y;
			r.b = b;
			if (type == 0x4000 && i + 1 < lines.size()) {              // (the page of text is on the next line, without the blanks at its end)
				r.text = lines[++i];
				while (!r.text.empty() && (r.text[r.text.size() - 1] == ' ' || r.text[r.text.size() - 1] == '\t'))
					r.text.erase(r.text.size() - 1);
			}
			_recs.push_back(r);
		}
	}
	bool finished() const { return _done; }
	virtual InputEvent wait() { return next(0xFFFFFFFFu); }
	virtual InputEvent wait(unsigned ms) { return next(ms); }

private:
	struct Rec {
		unsigned delta;
		int type, x, y, b;
		std::string text;
	};

	void abort() {
		_display.helpPage(_aborted, _real);                      // ("Help aborted...")
		_done = true;
	}

	InputEvent next(unsigned limit) {
		InputEvent none;
		none.type = InputEvent::Timeout;
		for (;;) {
			if (_done)
				return !_real ? none : limit == 0xFFFFFFFFu ? _real->wait() : _real->wait(limit);
			if (_due) {
				unsigned step = std::min(_due, limit);
				InputEvent k = _display.pauseOn(_real, step);           // (Escape and Ctrl-C end the tutorial, other keys and clicks do nothing)
				if (k.type == InputEvent::Quit) {
					_done = true;
					return k;
				}
				if (k.type == InputEvent::Key && (k.key == 27 || k.key == 3)) {
					abort();
					return none;
				}
				_due -= step;
				if (limit != 0xFFFFFFFFu)
					limit -= step;
				if (_due)
					return none;
			}
			if (_pos >= _recs.size()) {
				_done = true;
				return none;
			}
			const Rec &r = _recs[_pos++];
			_due = r.delta;
			if (r.type == 0x8000) {
				_done = true;
				return none;
			}
			if (r.type == 0x4000) {
				int key = _display.helpPage(r.text, _real);
				if (key == 27 || key == 3) {
					abort();
					return none;
				}
				continue;
			}
			InputEvent e;
			if (r.type & 1) {
				e.type = InputEvent::Key;
				e.key = r.b;
				return e;
			}
			if (r.type & 0xE) {
				e.x = std::max(0, std::min(319, r.x));
				e.y = std::max(0, std::min(199, r.y));
				_display.setMouse(e.x, e.y);
				e.type = (r.type & 4) ? InputEvent::Click : InputEvent::Move;
				if (r.type & 4)
					_display.clickLabel(e.x, e.y, _real);
				return e;
			}
		}
	}

	Display &_display;
	InputSource *_real;
	std::string _aborted;
	std::vector<Rec> _recs;
	size_t _pos;
	unsigned _due;                       // ms to wait before the next record
	bool _done;
};

} // namespace

void Interface::tutorial(const std::string &file) {
	Common::Bytes data;
	if (!_files || !_files->load(file, data))
		return;                                   // ("Error: Unable to open help file")
	Common::Bytes mine;
	_game.state.save(mine);                       // (write_game_state(4): the player's own game waits)
	const int mode = _game.rt.word_85016;          // (the picture window shows the room while the tutorial plays; the player's own mode comes back)
	_game.rt.word_85016 = 0;
	_game.newGame();                              // (read_game_state(1): the game as it starts)
	start();
	dropSentence();
	InputSource *real = _display.input();
	Replay replay(_display, real, data, message(3));
	_display.setInput(&replay);
	while (!replay.finished() && !_quit) {
		InputEvent e = replay.wait();
		if (e.type == InputEvent::Move)
			move(e.x, e.y);
		else if (e.type == InputEvent::Click)
			click(e.x, e.y);
		else if (e.type == InputEvent::Key)
			key(e.key);
		else if (e.type == InputEvent::Quit)
			break;
	}
	_display.setInput(real);
	dropSentence();
	_canUndo = false;
	_game.rt.word_85016 = mode;
	if (_game.state.load(mine)) {                 // (read_game_state(4))
		_game.RoomItem_Draw(0x10);
		move(_display.mouseX(), _display.mouseY());
	}
}

void Interface::help() {
	static const char *kButtons[] = {"~What is an adventure game?", "~On-line tutorial", "~Quick review: game commands", "~Quick review: movement", "~Keyboard shortcuts", "~Helpful hints",
	                                 "~Ok. I've had enough help."};
	static const char *kFiles[] = {"XANTH_00.HLP", "XANTH_01.HLP", "XANTH_02.HLP"};
	// the pages of the other choices: messages 8-9, 0xA-0xD and 0xE-0x13 of the message file's second block
	static const struct {
		int first, last;
	} kPages[] = {{8, 9}, {0xA, 0xD}, {0xE, 0x13}};
	for (;;) {
		int choice = _display.buttonDialog("Help", std::vector<std::string>(kButtons, kButtons + 7));
		if (choice == 7)
			return;
		if (choice >= 2 && choice <= 4) {
			tutorial(kFiles[choice - 2]);                  // (the original goes back to the main loop with the recording running)
			return;
		}
		int which = choice == 1 ? 0 : choice == 5 ? 1 : 2;
		for (int m = kPages[which].first; m <= kPages[which].last; m++)
			if (_display.helpPage(message((unsigned)m)) == 27)
				return;                                    // (Escape leaves the help altogether)
	}
}

void Interface::showStatus() {
	// the ranks of the Status/Score box, one per hundred points
	static const char *kRanks[] = {"Rank Amateur", "Never Done Nothin", "Nearly Neophyte", "Daring Dabbler", "Master of None", "Master Mundane", "Puzzle Master", "Adventuring Brute",
	                               "Dragon Wrangler", "True Believer", "Hintbook Reader"};
	int score = (int)_game.state.v.score;
	_display.statusBox(" You have amassed " + std::to_string(score) + " of 1000 points,\n giving you the rank of " + kRanks[std::min(10, std::max(0, score / 100))] + ".");
}

void Interface::diskMenu() {
	static const char *kItems[] = {"Help", "Save", "Restore", "Restart", "Music/Voice", "Status/Score", "Quit", "Cancel"};
	const std::string hover = _display.hoverName();      // (the sentence line is part of the picture the menu covers: it is not drawn over the menu, and is back when the menu is gone)
	_display.setHoverName(std::string());
	int choice = _display.popupMenu(std::vector<std::string>(kItems, kItems + 8), [&](int item) {
		if (item == 4) {
			bool voice = _game.state.v.voice_on != 0, text = _game.state.v.show_text_with_voice != 0;
			if (_display.soundOptions(voice, text, _display.voiceAvailable())) {
				_game.state.v.voice_on = voice;
				_game.state.v.show_text_with_voice = text;
			}
		}
	});
	if (getenv("XANTH_TRACE"))
		fprintf(stderr, "disk menu: %d\n", choice);
	switch (choice) {
	case 0:
		help();
		break;
	case 1:
		saveGame();
		break;
	case 2:
		restoreGame();
		break;
	case 3:
		_game.newGame();
		start();
		break;
	case 5:                                       // (the menu has gone from the screen when the score box comes)
		showStatus();
		break;
	case 6:
		if (_game.DialogBtn_show(0, 0, 0) == 1)     // (cmdQuit: "Quit?" with Yes and No)
			_quit = true;
		break;
	default:
		break;
	}
	if (choice != 2 && choice != 3)             // (a restored or a new game has no sentence)
		_display.setHoverName(hover);
}

// Saved games: a file XANTHnnn.SAV is a 32-byte description followed by the game state in the original's save format; the Save and Restore dialog lists them, the newest first.
std::vector<Display::SaveEntry> Interface::savedGames() const {
	std::vector<Display::SaveEntry> list;
	if (!_files)
		return list;
	for (int n = 198; n >= 0; n--) {
		Common::Bytes d;
		if (_files->loadSaved(slotName(n), d) && d.size() >= 32) {
			Display::SaveEntry e;
			e.number = n;
			e.name = std::string((const char *)&d[0], strnlen((const char *)&d[0], 32));
			list.push_back(e);
		}
	}
	return list;
}

bool Interface::saveGame() {
	if (!_files)
		return false;
	std::string name;
	const int number = _display.fileDialog(false, savedGames(), name, [&](int n) { return _files->removeSaved(slotName(n)); });
	if (number < 0 || number > 198)
		return false;
	Common::Bytes data(32, 0), state;
	memcpy(&data[0], name.c_str(), std::min<size_t>(name.size(), 31));
	_game.state.save(state);
	data.insert(data.end(), state.begin(), state.end());
	_files->save(slotName(number), data);
	return true;
}

bool Interface::restoreGame() {
	if (!_files)
		return false;
	std::string name;
	const int number = _display.fileDialog(true, savedGames(), name, [&](int n) { return _files->removeSaved(slotName(n)); });
	if (getenv("XANTH_TRACE"))
		fprintf(stderr, "restore: file %d\n", number);
	if (number < 0)
		return false;
	Common::Bytes d;
	if (!_files->loadSaved(slotName(number), d) || d.size() < 32) {
		_display.endRestoreDialog(true);
		return false;
	}
	Common::Bytes state(d.begin() + 32, d.end());
	if (_game.state.load(state)) {              // as after a restore in the original: the dialog stays while the tune fades out, the screen fades to black, then it is drawn again, the room told (phase 0xA) and its tune starts
		_display.fadeOutAfterRestoreDialog();         // (the tune and the screen fade out together, both done at the same moment)
		_game.RoomItem_Draw(0x10);
		_game.call_object_handler(_game.state.v.current_room, 0xA);
		_game.set_room_music(_game.state.v.current_room);
		return true;
	}
	_display.endRestoreDialog(true);
	return false;
}

void Interface::execute(int dobj, int iobj) {
	Display::BusyScope busy(_display);          // (a turn waits for clicks and shows pictures: the room stands still meanwhile)
	_game.state.save(_undoState);               // every command can be undone: the state before it is kept
	_canUndo = true;
	_display.setSelectedObject(0);              // (sub_1923E: the sentence is reset, the cells are drawn plain again)
	_display.beginCommand();
	_display.selectVerb(-1);
	_display.setCursor(Display::Hourglass);     // (execute_command: the hourglass while the turn runs, the arrow when it is done)
	_game.executeCommand(_verb, dobj, iobj);
	_display.setCursor(Display::Arrow);
	_verb = 0;
	_dobj = 0;
	_selected = -1;
	_pendingObj = 0;
	_fromDefault = false;
	_putHover = false;
	_extraIds.clear();
	_display.setExtraVerbs(std::vector<std::string>());
	move(_display.mouseX(), _display.mouseY());
}

} // namespace Xanth
