#include "dgate/game.h"

namespace DGate {

/** The verbs that are always offered: lists in the program. */
enum { kVerbsOfPlayer = 0x8417F, kVerbsOfDog = 0x8419F };

void prepareNewGame(World &world, GameState &state) {
	static const struct { uint16 object; uint8 verb; } kGone[] = {{Obj::ClothesLine, Verb::Swing}, {Obj::BlackDisk, Verb::Drop}, {Obj::Stump, Verb::Enter}, {Obj::Branch264, Verb::Pull}, {Obj::Branch264, Verb::Push}, {Obj::Bottle387, Verb::Drop},
		{Obj::Bottle388, Verb::Drop}, {Obj::Bottle390, Verb::Drop}, {Obj::Bottle389, Verb::Drop}, {Obj::Bottle391, Verb::Drop}, {Obj::Bottle392, Verb::Drop}, {Obj::KeyRing, Verb::Drop}};
	static const uint8 kPages[3][2] = {{7, 12}, {7, 14}, {6, 4}};
	for (int i = 0; i < ARRAYSIZE(kGone); i++)
		world.removeVerb(kGone[i].object, kGone[i].verb);
	for (int i = 0; i < 3; i++) {
		state.vars.bookPagesRead[i][0] = kPages[i][0];
		state.vars.bookPagesRead[i][1] = kPages[i][1];
	}
	state.vars.partyCount = 1;
}

Game::Game(Host &host, const std::string &folder)
	: _host(host), _folder(folder), _world(_state), _text(_messages, _names, _program, _world), _still(false) {
}

bool Game::fail(const std::string &what) {
	_error = what;
	return false;
}

bool Game::load() {
	Common::Bytes data;
	if (!_files.setFolder(_folder))
		return fail("no folder " + _folder);
	if (!_files.load("DGATE.EXE", data) || !_program.load(data))
		return fail("DGATE.EXE 1.2.0 is missing");
	if (_program.isVga())
		return fail("this is the VGA version, only the SVGA version runs yet");
	if (!_files.load("DGATESTR.DAT", data) || !_messages.load(data))
		return fail("DGATESTR.DAT is missing");
	if (!_files.load("OBJECT.DAT", data) || !_names.load(data))
		return fail("OBJECT.DAT is missing");
	_screen.reset(new MainScreen(_host, _files, _state, _random, _program, Layout::svga()));
	if (!_screen->load())
		return fail("pictures or fonts are missing");
	return true;
}

void Game::run(const Common::Bytes *savegame) {
	_state.reset();
	_logic.reset(new Logic(_world, _text, _program, _random, *_screen));
	_screen->reset();
	_screen->setLogic(*_logic, _text);
	_logic->sceneVars().noAnimations = _still;
	if (savegame && _state.load(*savegame))
		show(true);
	else
		start();
	_screen->play();
}

void Game::start() {
	prepareNewGame(_world, _state);
	const int room = _state.vars.currentRoom;
	_screen->clearHighlights();
	_screen->highlight(kVerbsOfPlayer);
	_screen->drawParty(1, false);
	_screen->redraw(Stage::kEverything);
	_logic->startRoomMusic(room);
	_logic->callObject(room, Phase::ShowRoom);
	_logic->callObject(room, Phase::FirstVisit);
	_screen->print("\v");
	_world.setAttr(room, kAttrMentioned);
	_world.setAttr(room, kAttrDone);
}

void Game::show(bool describe) {
	const int room = _state.vars.currentRoom;
	_logic->callObject(room, Phase::ShowRoom);
	_screen->clearHighlights();
	_screen->highlight(_state.vars.playingAsDog ? kVerbsOfDog : kVerbsOfPlayer);
	_screen->redraw(Stage::kEverything);
	if (describe) {
		_logic->callObject(room, Phase::Visit);
		_screen->print("\v");
	}
	_logic->startRoomMusic(room);
}

} // namespace DGate
