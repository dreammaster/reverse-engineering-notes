/* A turn: who is asked about a command, and moving between rooms.
 *
 * Translated from run_command, execute_command, move_direction, room_exit_mask and go_to_room. Its variables are the original's, in memory, where the
 * handlers read and change them. Who is asked - the handlers, exit functions and default verbs - is a TurnHost: Game (game.h) in the game.
 */
#ifndef HOBOKEN_TURN_H
#define HOBOKEN_TURN_H

#include "hoboken/describe.h"

namespace Hoboken {

enum {
	kPlayer = 356,        // the player's own character
	kVerbWalk = 0x4E,     // "Walk": the direct object is a direction
	kMoveNow = 15         // the phase of a real move, as opposed to asking where an exit leads
};

class TurnHost : public SceneHost {
public:
	virtual ~TurnHost() {}
	/** An object's handler for a phase (0 if it has none): non-zero ends the command. */
	virtual int objectHandler(int object, int phase) = 0;
	/** An exit decided by a function: the target room, 0 if it has dealt with the move, or a value above the object count if there is no way. */
	virtual int exitFunction(int function, int phase) = 0;
	/** The verbs 0x12, 0x1A and 0x2F, which have a step of their own before the objects are asked. */
	virtual int specialVerb(int verb) = 0;
	virtual int defaultVerb(int verb) = 0;
	virtual void cannotGo() = 0;
	virtual void repeatedCommand() = 0;
	/** Text for the text window. */
	virtual void print(const std::string &text) { (void)text; }
	/** The current room has changed: draw it. */
	virtual void roomEntered(int room) { (void)room; }
	virtual void advanceTime(int hours, int amount) { (void)hours; (void)amount; }
};

class Turn {
public:
	Turn(GameState &state, const GameText &text, TurnHost &host);

	int room() const;
	/** The selected hero. */
	int actor() const;
	void setActor(int actor);
	/** Who carries out the command: the selected hero, until a verb hands it to another. */
	int actingAs() const;
	void setActingAs(int hero);
	/** The direction of the last move tried, 1 north clockwise to 8 northwest, 9 up, 10 down. */
	int direction() const;
	/** The command being carried out. */
	int verb() const;
	int directObject() const;
	int indirectObject() const;

	/** A whole command given by the player, with what happens at the end of every turn. */
	void execute(int verb, int direct, int indirect);
	/** Offers a command to everything concerned until one deals with it. Handlers may call it again. */
	int runCommand(int verb, int direct, int indirect);

	/** The room a direction leads to from the current room, 0 if none. */
	int moveDirection(int direction, int phase);
	/** The directions that can be taken, bit 0 = north. */
	int exitMask();
	/** Moves the party; false if the room refused. */
	bool goToRoom(int room);

	/** The message of a default verb handler that does nothing but print it; 0 for the other verbs. */
	static uint32 plainVerbMessage(int verb);

private:
	int askCommand();
	int typeOf(int object) const;
	void bringParty();
	void sayVehicle();

	GameState &_state;
	ObjectModel _objects;
	const GameText &_text;
	TurnHost &_host;
	Describer _describer;
};

} // namespace Hoboken

#endif
