/*
 * Game: the first slice of the engine host (QGGame + g_navMgr + world objects) that executes scripts (script.h).
 * It owns the story flags, room variables, lock counters, the world objects of the current room, a Nav, the room's message trees and the active scripts,
 * and implements ScriptHost for the steps that touch them.  Things the original does through character command codes (QGCharacter_ExecuteCommand) are only
 * modelled where the meaning is established; everything else is recorded in `unhandled()` and completes at once.
 *
 * ASSUMPTIONS (marked unverified): walking speed (7 ft/s ~ the hero WALK animation, see anmGroundSpeed), speech duration, and the meaning of the PostCmd step types 0x03/0x04/0x06 (see docs/classes.md).
 */
#ifndef QFG5_GAME_H
#define QFG5_GAME_H

#include "nav.h"
#include "qgm.h"
#include "script.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

struct WorldObject {
	uint32_t id;
	NavPoint pos;
	double orient;                 /* radians, as in the RGD entry points */
	int region;
	bool visible;
	std::vector<NavPoint> path;    /* waypoints still to walk */
	size_t pathPos;
	ScriptAtom *waiting;           /* script atom to finish when the walk ends */
	std::string state;
	WorldObject() : id(0), orient(0), region(-1), visible(true), pathPos(0), waiting(0) {
		pos.x = pos.y = pos.z = 0;
	}
};

struct DialogLine {
	std::string text, voice;
	int tree, noun, verb, cond, seq;
	uint32_t startMs, endMs;
};

class Game : public ScriptHost {
public:
	Game();

	void setNav(const uint8_t *rgd, size_t size);
	void addTree(int id, const QgmTree &t) {
		_trees[id] = t;
	}
	Nav &nav() {
		return _nav;
	}

	WorldObject &createObject(uint32_t id, int entryPoint = -1);     /* NewCharacter*: place at an entry point (or the origin) */
	WorldObject *findObject(uint32_t id);                            /* QGGame_FindObject */
	bool placeAtEntry(uint32_t obj, int entry);
	bool walkTo(uint32_t obj, const NavPoint &to, ScriptAtom *finish = 0);   /* path through enabled regions (Nav::findPath); false if unreachable */

	Script &newScript();                                              /* QGGame::NewScript + Start */
	void update(uint32_t elapsedMs);                                  /* advance the clock: scripts, walking, speech */
	uint32_t now() const {
		return _clock;
	}

	/* story flags: bit n of the dword at g_game+0x90+(n>>5)*4 */
	bool flagTest(uint32_t n) {
		return n < 32 * 64 && (_flags[n >> 5] >> (n & 31) & 1);
	}
	void flagSet(uint32_t n, bool v);
	void setVar(uint32_t a, uint32_t b, uint32_t v);
	void lockControls(int d) {
		_inputLocks += d;
		if (_inputLocks < 0)
			_inputLocks = 0;
	}
	void gameLock(bool on) {
		_gameBusy += on ? 1 : -1;
	}
	void setRegionState(int r, int p);
	int callFn(uint32_t fn, uint32_t a, uint32_t b);
	int execute(ScriptAtom &a);

	int inputLocks() const {
		return _inputLocks;
	}
	int gameBusy() const {
		return _gameBusy;
	}
	uint32_t var(uint32_t addr) const {
		std::map<uint32_t, uint32_t>::const_iterator i = _vars.find(addr);
		return i == _vars.end() ? 0 : i->second;
	}
	const std::vector<DialogLine> &dialog() const {
		return _dialog;
	}
	const std::vector<std::string> &unhandled() const {
		return _unhandled;
	}
	std::function<int(uint32_t fn, uint32_t a, uint32_t b)> onCallFn;   /* room DLL function table (translated rooms) */

	/* tunables (assumptions, feet per second and ms per character) */
	double walkSpeed;
	double msPerChar;

private:
	bool say(ScriptAtom &a);
	Nav _nav;
	std::map<int, QgmTree> _trees;
	std::map<uint32_t, WorldObject> _objects;
	std::vector<std::unique_ptr<Script> > _scripts;
	std::vector<DialogLine> _dialog;
	std::vector<std::string> _unhandled;
	std::map<uint32_t, uint32_t> _vars;
	std::vector<std::pair<uint32_t, ScriptAtom *> > _speaking;   /* endMs, atom */
	uint32_t _flags[64];
	uint32_t _clock;
	int _inputLocks, _gameBusy;
};

#endif
