/* The game: the turn code with the translated logic behind it. What is left to the front end - the screen, sound, input and the parts not translated -
 * is asked of a LogicHost.
 */
#ifndef HOBOKEN_GAME_H
#define HOBOKEN_GAME_H

#include "hoboken/logic/logic.h"
#include "hoboken/turn.h"

namespace Hoboken {

class Game : private TurnHost, private LogicHost {
public:
	/** The state must have the program loaded (GameState::loadProgram). */
	Game(GameState &state, const GameText &text, LogicHost &host);

	/** A command of the player's and the end of the turn. */
	void execute(int verb, int direct, int indirect) { _turn.execute(verb, direct, indirect); }
	Turn &turn() { return _turn; }
	Logic &logic() { return _logic; }

private:
	int objectHandler(int object, int phase) override;
	int exitFunction(int function, int phase) override;
	int specialVerb(int verb) override;
	int defaultVerb(int verb) override;
	void cannotGo() override;
	void repeatedCommand() override;
	void roomEntered(int room) override;
	void advanceTime(int hours, int amount) override;
	void print(const std::string &text) override { _host.print(text); }
	int32 service(const char *name, const Words &args) override;
	void untranslated(const char *name) override { _host.untranslated(name); }

	LogicHost &_host;
	Logic _logic;
	Turn _turn;
};

} // namespace Hoboken

#endif
