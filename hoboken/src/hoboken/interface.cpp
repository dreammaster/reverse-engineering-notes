#include "hoboken/interface.h"

#include <cstdio>
#include <cstring>

#include "hoboken/conversation.h"
#include "hoboken/logic/logic.h"
#include "hoboken/objects.h"
#include "hoboken/scene.h"
#include "hoboken/tables/layout.inc"

namespace Hoboken {

namespace {

const uint32 kCurrentRoom = 0xA0610;                 // the current room
const uint32 kCommandTable = 0x3DE40;         // {u16 word, second word, objects, verb}, the words in the data segment
const int kCommandCount = 77, kDataSegment = 0x9E42;
// what the command list offers
const int kListed[] = {0x42, 0x2F, 0x13, 0x34, 0x4D, 0x21};
const int kWalk = 0x4E, kRest = 0x34, kWait = 0x4D, kLook = 0x21, kLookAt = 0x13;
const int kPlayerObject = 356;
// the phases of a room's handler that set up its picture and what can be pointed at in it
const int kDrawPicture = 0x16, kDrawRegions = 0x17;
const char *const kSaveName = "HOBOKEN.SAV";

} // namespace

Interface::Interface(const Common::GameFiles &files, Platform &platform)
    : _files(files), _platform(platform), _screen(files), _game(nullptr), _regionFile(-1), _base(0xFFFF), _verb(0), _direct(0), _conversationPicture(0), _quit(false) {}

Interface::~Interface() { delete _game; }

bool Interface::start() {
	Common::Bytes exe, game;
	if (!_text.load(_files) || !_screen.load() || !_files.load("SLH.EXE", exe) || !_files.load("RESTART.DAT", game) || !_state.loadProgram(exe) ||
	    !_state.load(game))
		return false;
	_game = new Game(_state, _text, *this);
	for (size_t i = 0; i < sizeof(kListed) / sizeof(kListed[0]); i++)
		_view.commands.push_back(commandName(kListed[i]));
	return true;
}

std::string Interface::commandName(int verb) {
	for (int i = 0; i < kCommandCount; i++) {
		uint32 record = kCommandTable + 8 * i;
		if (_state.getWord(record + 6) != verb)
			continue;
		std::string name = _game->logic().text(((uint32)kDataSegment << 16) | _state.getWord(record));
		if (_state.getWord(record + 2))
			name += " " + _game->logic().text(((uint32)kDataSegment << 16) | _state.getWord(record + 2));
		return name;
	}
	return std::string();
}

int Interface::commandObjects(int verb) {
	for (int i = 0; i < kCommandCount; i++)
		if (_state.getWord(kCommandTable + 8 * i + 6) == verb)
			return _state.getWord(kCommandTable + 8 * i + 4);
	return 0;
}

void Interface::print(const std::string &text) { _message += text; }

// the layers over the room's own picture
void Interface::showPictures(const std::vector<uint16> &pictures) { _layers = pictures; }

int32 Interface::service(const char *name, const Words &args) {
	Logic &g = _game->logic();
	if (!strcmp(name, "disable_pic_regions")) {
		hiddenRegions(g, args[0], args[1], (int16)args[2], _hiddenObjects, _hiddenRegions);
	} else if (!strcmp(name, "disable_pic_object_")) {
		_hiddenObjects.insert(args[0]);
	} else if (!strcmp(name, "disable_pic_region_")) {
		_hiddenRegions.insert(args[0]);
	} else if (!strcmp(name, "msg_show_buffer")) {
		_message += g.text(((uint32)(uint16)g.w(0xA6142) << 16) | 0x391A);
	} else if (!strcmp(name, "show_text_box") || !strcmp(name, "show_dialog") || !strcmp(name, "show_yes_no_dialog") ||
	           !strcmp(name, "sub_584CA")) {
		// where the far pointer to the words is among the arguments
		size_t at = !strcmp(name, "show_dialog") ? 2 : 0;
		_message += g.text(args.far(at));
		bool question = !strcmp(name, "show_yes_no_dialog");
		if (question)
			_message += " (Y/N)";
		draw();
		Event e = waitEvent();
		while (question && e.type == Event::kKey && e.key != 'y' && e.key != 'n' && e.key != 'Y' && e.key != 'N')
			e = waitEvent();
		_message.clear();
		return question && e.type == Event::kKey && (e.key == 'y' || e.key == 'Y');
	}
	return 0;
}

Event Interface::waitEvent() {
	Event e;
	if (!_quit)
		e = _platform.wait();
	if (e.type == Event::kQuit)
		_quit = true;
	return e;
}

void Interface::pause() {
	Event e = waitEvent();
	while (e.type != Event::kClick && e.type != Event::kKey && !_quit)
		e = waitEvent();
}

void Interface::conversationBegins(int picture) {
	_conversationPicture = picture;
	if (!_message.empty()) {           // what led up to it
		draw();
		pause();
		_message.clear();
	}
}

void Interface::conversationEnds() { _conversationPicture = 0; }

void Interface::conversationLine(const std::string &text, int voice) {
	(void)voice;
	_message = text;
	draw();
	pause();
	_message.clear();
}

int Interface::conversationChoice(const std::vector<std::string> &options, int highlighted) {
	std::vector<int> bottoms;
	while (!_quit) {
		draw();
		_screen.drawChoices(_surface, options, highlighted, bottoms);
		_platform.present(_surface);
		Event e = waitEvent();
		if (e.type == Event::kKey && e.key >= '1' && e.key < '1' + (int)options.size())
			return e.key - '1';
		if (e.type == Event::kClick && e.y > 128) {
			for (size_t i = 0; i < bottoms.size(); i++)
				if (e.y < bottoms[i])
					return (int)i;
		}
	}
	return -1;
}

std::string Interface::objectName(int object) {
	uint32 ref = (uint32)_game->logic().object_get_name(object);
	return _game->logic().text(ref);
}

std::vector<int> Interface::carried() {
	std::vector<int> objects;
	for (int id = 1; id <= kObjectCount; id++)
		if (id != kPlayerObject && (int)_game->logic().object_get_location(id) == kPlayerObject)
			objects.push_back(id);
	return objects;
}

void Interface::draw() {
	// a conversation has a picture of its own in place of the room's
	_view.pictures.clear();
	if (_conversationPicture) {
		_view.pictures.push_back((uint16)_conversationPicture);
	} else if (_base != 0xFFFF) {
		_view.pictures.push_back(_base);
		_view.pictures.insert(_view.pictures.end(), _layers.begin(), _layers.end());
	}
	_view.exits = (uint16)_game->turn().exitMask();
	_view.items.clear();
	std::vector<int> items = carried();
	for (size_t i = 0; i < items.size(); i++)
		_view.items.push_back(objectName(items[i]));
	_view.text = _message;
	if (_verb && _view.text.empty()) {
		_view.text = commandName(_verb) + " ...";
		if (_direct)
			_view.text = commandName(_verb) + " " + objectName(_direct) + " ...";
	}
	_screen.draw(_surface, _view, [this]() {
		_platform.present(_surface);
		pause();
		return !_quit;
	});
	_platform.present(_surface);
}

// what the room looks like now
void Interface::refresh() {
	std::string said = _message;
	_hiddenObjects.clear();
	_hiddenRegions.clear();
	int room = _state.getWord(kCurrentRoom);
	_base = (uint16)sub_50B06(_game->logic(), (uint16)room);
	_layers.clear();
	_game->logic().handler(room, kDrawPicture);
	_game->logic().handler(room, kDrawRegions);
	_message = said;                   // drawing says nothing
}

void Interface::command(int verb, int direct, int indirect) {
	_state.save(_undo);
	_verb = _direct = 0;
	_message.clear();
	_game->execute(verb, direct, indirect);
	refresh();
}

void Interface::chooseCommand(size_t index) {
	int verb = kListed[index];
	if (commandObjects(verb) == 0 || verb == kLook || verb == kRest || verb == kWait) {
		command(verb, 0, 0);
	} else {
		_verb = verb;
		_direct = 0;
		_message.clear();
	}
}

void Interface::chooseObject(int object) {
	if (!_verb) {
		int verb = (int)_game->logic().object_get_default_verb(object);
		command(verb ? verb : kLookAt, object, 0);
	} else if (!_direct && commandObjects(_verb) > 1) {
		_direct = object;
		_message.clear();
	} else if (_direct) {
		command(_verb, _direct, object);
	} else {
		command(_verb, object, 0);
	}
}

// the regions of the room picture's file say what is where in it
int Interface::objectInPicture(int x, int y) {
	if (_base == 0xFFFF)
		return 0;
	int file = _base >> 8, entry = _base & 0xFF;
	if (file != _regionFile) {
		char name[16];
		snprintf(name, sizeof(name), "HOBO_%02d.RGN", file);
		Common::Bytes data;
		_regionFile = _files.load(name, data) && _regions.load(data) ? file : -1;
	}
	if (_regionFile != file || (size_t)entry >= _regions.size())
		return 0;
	const Legend::RgnFile::Scene &scene = _regions.scene(entry);
	for (size_t i = 0; i < scene.regions.size(); i++) {
		int id = scene.regions[i].id;
		if (id > 0 && id <= kObjectCount && !_hiddenObjects.count(id) && !_hiddenRegions.count(id) && scene.regions[i].contains(x, y))
			return id;
	}
	return 0;
}

void Interface::save() {
	Common::Bytes data;
	_state.save(data);
	_message = _files.save(kSaveName, data) ? "Saved." : "The game could not be saved.";
}

void Interface::restore() {
	Common::Bytes data;
	if (_files.loadSaved(kSaveName, data) && _state.load(data)) {
		_message.clear();
		refresh();
	} else {
		_message = "There is no saved game.";
	}
}

void Interface::click(int x, int y) {
	int line = _screen.commandAt(_view, x, y), direction = _screen.directionAt(x, y), button = Screen::buttonAt(x, y);
	int item = _screen.itemAt(_view, x, y), px, py;
	if (line >= 0) {
		chooseCommand((size_t)line);
	} else if (direction && (_game->turn().exitMask() & (1 << (direction - 1)))) {
		command(kWalk, direction, 0);
	} else if (button == 0) {
		command(kWait, 0, 0);
	} else if (button == 1) {
		save();
	} else if (button == 2) {
		command(kRest, 0, 0);
	} else if (button == 3) {
		if (!_undo.empty() && _state.load(_undo)) {
			_message.clear();
			refresh();
		}
	} else if (item >= 0) {
		chooseObject(carried()[item]);
	} else if (Screen::inPicture(x, y, px, py)) {
		int object = objectInPicture(px, py);
		if (object)
			chooseObject(object);
	} else if (y >= 128) {
		_message.clear();          // puts the text away, and the panels come back
		_verb = _direct = 0;
	}
}

void Interface::run() {
	command(kLook, 0, 0);
	while (!_quit) {
		draw();
		Event e = waitEvent();
		if (e.type == Event::kClick)
			click(e.x, e.y);
		else if (e.type == Event::kKey && e.key == 27)
			_verb = _direct = 0;
		else if (e.type == Event::kKey && (e.key == 'r' || e.key == 'R'))
			restore();
	}
}

bool play(const Common::GameFiles &files, Platform &platform) {
	Interface game(files, platform);
	if (!game.start())
		return false;
	game.run();
	return true;
}

} // namespace Hoboken
