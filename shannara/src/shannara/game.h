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
#include <stdint.h>
#include <string>
#include <vector>

#include "shannara/exeimage.h"
#include "shannara/text.h"
#include "shannara/world.h"
#include "legend/messages.h"

namespace Shannara {

class Game;

/** An object handler: `mode` is the stage (1..6, see above); returns non-zero when it dealt with the command. */
typedef int (*ObjectHandler)(Game &game, int mode);
/** A verb's default handler. */
typedef int (*VerbHandler)(Game &game);

class Game {
public:
	/** `text` builds the sentences (print_obj), `messages` is SHANSTR.DAT, `exe` the user's SHANNARA.EXE (the engine's own strings). */
	Game(GameState &state, Text &text, const Legend::MessageFile &messages, const ExeImage &exe)
	    : _gs(state), _text(text), _messages(messages), _exe(exe), _subject(3), _world(state), _depth(0), _repeat(0), _verb(0), _dobj(0), _iobj(0), _lastVerb(0), _lastDobj(0), _lastIobj(0), _commonCheck(0) {}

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

	// ---- text: what handlers print -------------------------------------------------------------------------------------------------------------
	/** print_obj with its flags (form in the low bits, see Text::Flags) for object `obj`; "(null)" where the original returns NULL and printf shows (null). */
	std::string po(uint32 flags, int obj, const char *verb = NULL) {
		std::string s;
		return _text.printObj(flags, obj, verb, s) ? s : std::string("(null)");
	}
	/** SHANSTR message (block, index), and a string constant of the exe by address (tables/engine_names.h). */
	std::string msg(int block, int index) const { return _messages.string((size_t)block, (size_t)index); }
	std::string exe(unsigned address) const { return _exe.cstring(address); }
	/** wprintf: `format` with its %s / %d replaced by the arguments in order, then printed. */
	void print(const std::string &format, const std::string &a = std::string(), const std::string &b = std::string(), const std::string &c = std::string(), const std::string &d = std::string(), const std::string &e = std::string(), const std::string &f = std::string());
	/** A decimal number as printf would show it. */
	static std::string num(int v);
	/** The character the command is about (word 0xCD92C of the original: the speaker whose verbs conjugate: print_obj's subject); the UI sets it before each command. */
	int subject() const { return _subject; }
	void setSubject(int obj) { _subject = obj; }
	Text &text() { return _text; }

	/** The player-visible text a command produced (wprintf calls), in order; the oracle comparison reads this. */
	void say(const std::string &text) { _output.push_back(text); }
	const std::vector<std::string> &output() const { return _output; }
	void clearOutput() { _output.clear(); }

	/** A byte of the original's saved data. */
	int byteAt(uint32 addr) const { const byte *p = _gs.at(addr); return p ? p[0] : 0; }
	int currentRoom() const { return state().currentRoom(); }
	/** The character who acts (word 0xADE98, Jak at the start) and the leader (word 0xADEB0). */
	int actor() const { return word(0xADE98); }
	int leader() const { return word(0xADEB0); }
	// ---- helpers the verbs share (named for what they do; the original's name in brackets) -------------------------------------------------------
	/** [sub_21EEC] How many things `obj` holds in `slot`; none for a room. */
	int childCount(int obj, int slot);
	/** [sub_1C94C] Prints what `obj` holds in `slot` as a list ("a, b and c", every item as print_obj form 0x83), without the party leader when `obj` is a room; returns the count. */
	int listContents(int obj, int slot);
	/** [sub_1B3F0] Whether `obj` may be put into `container`'s `slot`: 2 = the container is inside the object, 1 = over the weight limit, 0 = fits. */
	int canTake(int obj, int container, int slot);
	/** [object_carrier?] The party member carrying `obj` (its location, if that is a member) or 0. */
	int carrier(int obj);
	/** [sub_1B59C] `obj` is directly in `parent` (and in `slot` unless slot < 0). */
	int inSlot(int obj, int parent, int slot);
	/** [add_score?] Adds points and prints "[n point(s)]" (leading space when `space`, a line break after when `lineBreak`). */
	void addScore(int points, int space, int lineBreak);
	/** [sub_1F0E4] The exit of the current room for the direction `dir` (the movement system, not written yet). */
	int goDirection(int dir) { (void)dir; return 0; }
	/** [sub_1F3C0] If `door` is a door of the current room, goes through it (the movement system, not written yet); returns whether it did. */
	int goDoor(int door) { (void)door; return 0; }
	/** [update_room_light?] Re-evaluates the room's light (not written yet). */
	void updateRoomLight(int announce) { (void)announce; }
	/** [delay?] A pause of the animation timing; the text-only logic ignores it. */
	void delay(int a, int b, int c) { (void)a; (void)b; (void)c; }
	/** [sub_1E110] The checks every verb makes before the objects' own handlers (you must hold what you use ...); registered with setCommonCheck. */
	/** [advance_time?] */
	void advanceTime(int amount, int unit) { (void)amount; (void)unit; }
	/** party_has_member?: Jak always, else the object is in the party table (24 entries of 8 bytes from 0xADB84, member in the dword at +4) and inside the party (object 2). */
	int party_has_member_(int obj);
	/** object_move?(obj, parent, slot) */
	void object_move_(int obj, int parent, int slot) { _world.move(obj, parent, slot); }
	/** call_object_handler?: runs the handler of `obj` (0 / unregistered = 0). */
	int callObjectHandler(int obj, int mode);

private:
	int word(uint32 addr) const { const byte *p = _gs.at(addr); return p ? p[0] | (p[1] << 8) : 0; }
	GameState &_gs;
	Text &_text;
	const Legend::MessageFile &_messages;
	const ExeImage &_exe;
	int _subject;
	World _world;
	int _depth, _repeat, _verb, _dobj, _iobj, _lastVerb, _lastDobj, _lastIobj;
	std::map<int, ObjectHandler> _objectHandlers;
	std::map<int, VerbHandler> _verbDefaults;
	VerbHandler _commonCheck;
	std::vector<std::string> _output;
};

} // namespace Shannara

#endif
