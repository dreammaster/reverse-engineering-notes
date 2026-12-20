/* The command layer: what happens when the player (or a script) issues "verb dobj [prep iobj]".
 * Port of run_command? (0x1B7B0): the command is put in the current-command registers, then offered, in this order, to
 *   mode 1: the handler of the current room, then of the leader (word 0xADEB0) when the acting character (word 0xADE98) is somebody else, then of the
 *           acting character's location when that is not the room;
 *   mode 2: the room's handler again;
 *   the engine-wide special cases (sub_1E110: verbs that need the actor to hold or carry something);
 *   mode 3: the handler of the indirect object's location, mode 4: the indirect object's own handler;
 *   mode 5: the handler of the direct object's location, mode 6: the direct object's own handler;
 *   at last the verb's default handler.
 * The first stage to return non-zero ends the command, and that value is the result.
 * The 637 object handlers and the 78 verb defaults are registered by index; the ones not written yet are simply absent (= "not handled"). */
#ifndef SHANNARA_GAME_H
#define SHANNARA_GAME_H

#include <map>
#include <string>
#include <vector>

#include "shannara/world.h"

namespace Shannara {

class Game;

/** An object handler: `mode` is the stage (1..6, see above); returns non-zero when it dealt with the command. */
typedef int (*ObjectHandler)(Game &game, int mode);
/** A verb's default handler. */
typedef int (*VerbHandler)(Game &game);

class Game {
public:
	explicit Game(GameState &state) : _gs(state), _world(state), _depth(0), _repeat(0), _verb(0), _dobj(0), _iobj(0), _lastVerb(0), _lastDobj(0), _lastIobj(0), _commonCheck(0) {}

	World &world() { return _world; }
	GameState &state() const { return _gs; }

	/** Registers the handler with the 1-based index an object record carries (ObjectRecord::handlerIndex). */
	void setObjectHandler(int index, ObjectHandler fn) { _objectHandlers[index] = fn; }
	void setVerbDefault(int verb, VerbHandler fn) { _verbDefaults[verb] = fn; }
	/** The engine-wide pre-check between mode 2 and mode 3 (sub_1E110); optional. */
	void setCommonCheck(VerbHandler fn) { _commonCheck = fn; }

	/** run_command?: returns the stage result (0 = nothing handled it, 2 = refused because the same command was repeated from inside a handler). */
	int command(int verb, int dobj, int iobj);

	// the current command (_verb at 0xCD918, the direct object at 0xCD92C, the indirect object at 0xCD924), as handlers see it
	int verb() const { return _verb; }
	int dobj() const { return _dobj; }
	int iobj() const { return _iobj; }

	/** The player-visible text a command produced (wprintf calls), in order; the oracle comparison reads this. */
	void say(const std::string &text) { _output.push_back(text); }
	const std::vector<std::string> &output() const { return _output; }
	void clearOutput() { _output.clear(); }

	int currentRoom() const { return state().currentRoom(); }
	/** The character who acts (word 0xADE98, Jak at the start) and the leader (word 0xADEB0). */
	int actor() const { return word(0xADE98); }
	int leader() const { return word(0xADEB0); }
	/** call_object_handler?: runs the handler of `obj` (0 / unregistered = 0). */
	int callObjectHandler(int obj, int mode);

private:
	int word(uint32 addr) const { const byte *p = _gs.at(addr); return p ? p[0] | (p[1] << 8) : 0; }
	GameState &_gs;
	World _world;
	int _depth, _repeat, _verb, _dobj, _iobj, _lastVerb, _lastDobj, _lastIobj;
	std::map<int, ObjectHandler> _objectHandlers;
	std::map<int, VerbHandler> _verbDefaults;
	VerbHandler _commonCheck;
	std::vector<std::string> _output;
};

} // namespace Shannara

#endif
