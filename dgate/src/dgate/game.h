/* One running game: the data, the state, the rules and the screen together. A front end makes a Host, loads this and calls run(). */
#ifndef DGATE_GAME_H
#define DGATE_GAME_H

#include <memory>

#include "dgate/mainscreen.h"

namespace DGate {

/** What the original changes in its initial data when a new game starts. */
void prepareNewGame(World &world, GameState &state);

class Game {
public:
	Game(Host &host, const std::string &folder);

	/** False if this isn't the folder of the game; error() says why. */
	bool load();
	const std::string &error() const { return _error; }

	/** Until the player quits. With a savegame, the game starts there. */
	/** Without a savegame the player is asked, if `ask`, whether to restore one, otherwise a new game starts. */
	void run(const Common::Bytes *savegame = nullptr, bool ask = false, bool intro = false);

	/** Starts with the animations switched off. */
	void setStill(bool still) { _still = still; }

	GameState &state() { return _state; }
	World &world() { return _world; }
	Logic &logic() { return *_logic; }
	MainScreen &screen() { return *_screen; }
	Random &random() { return _random; }

private:
	bool fail(const std::string &what);
	/** The first room, as a new game shows it. */
	void start();
	/** As after restoring a game, or, without the description of the room, after an undo. */
	void show(bool describe);

	Host &_host;
	std::string _folder, _error;
	Common::GameFiles _files;
	Legend::MessageFile _messages;
	ObjectDat _names;
	ProgramText _program;
	GameState _state;
	World _world;
	Text _text;
	Random _random;
	bool _still;
	std::unique_ptr<MainScreen> _screen;
	std::unique_ptr<Logic> _logic;
};

} // namespace DGate

#endif
