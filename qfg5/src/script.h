/*
 * QGScript interpreter (port of QGScript / QGScriptAtom, see docs/classes.md and docs/script_step_types.tsv).
 *
 * A script is a list of timed 0x78-byte atoms.  Atom fields (offsets in the original record):
 *   +0x08 time/status, +0x0C delay (or a pointer to the atom waited for), +0x18 flags/timing code (first AddAtom argument), +0x3C type, +0x48 p48, +0x50 p50, +0x58 p58, +0x68 p68, +0x70 p70.
 * `time` >= 0 counts down by the elapsed milliseconds; negative values are status/timing codes (below).  Update() (QGScript_Update, 0x4B73C0) walks the atoms in order, fires every due atom
 * and stops at the first atom that is still waiting unless that atom has flag 0x04000000 (runs in parallel with the next one).
 */
#ifndef QFG5_SCRIPT_H
#define QFG5_SCRIPT_H

#include <stdint.h>
#include <vector>
#include <deque>
#include <functional>

enum {
	ST_DONE = (int32_t)0x80000000,      /* finished */
	ST_POS0 = (int32_t)0x88000000,      /* waits for QGScript_EvalPosition(0) (movie/sound position), unverified */
	ST_HOLD = (int32_t)0x90000000,      /* held until the script rewrites the time */
	ST_POS1 = (int32_t)0x98000000,
	ST_WAIT_ATOM = (int32_t)0xA0000000, /* waits until atom `link` is done */
	ST_POS2 = (int32_t)0xA8000000,
	ST_PENDING = (int32_t)0xB0000000,   /* an action was posted; finished by stepDone() */
	ST_CHAIN = (int32_t)0xC0000000,     /* waits for the first atom of the preceding parallel chain, then delay `delay` */
	ST_RELDELAY = (int32_t)0xE0000000,
	ST_ACCUM = 0x20000000,              /* accumulates time without firing */
	FLAG_PARALLEL = 0x04000000
};

enum {   /* step types the interpreter executes itself (QGScriptAtom_Execute cases); the rest go to ScriptHost::execute */
	STEP_SAY = 0x28, STEP_LOCK_CONTROLS = 0x31, STEP_UNLOCK_CONTROLS = 0x32, STEP_GAME_LOCK = 0x33, STEP_CALLFN1 = 0x37, STEP_CALLFN2 = 0x38,
	STEP_SCRIPT_CANCEL = 0x3A, STEP_SCRIPT_REWIND = 0x3B, STEP_SET_FLAG = 0x3D, STEP_CLEAR_FLAG = 0x3E, STEP_TOGGLE_FLAG = 0x3F, STEP_SET_VAR = 0x40, STEP_SET_REGION_STATE = 0x5E,
	NUM_STEP_TYPES = 0x63
};

class Script;

struct ScriptAtom {
	int32_t time;
	uint32_t delay;       /* +0x0C */
	int link;             /* index of the atom referenced by ST_WAIT_ATOM (the original stores a pointer in +0x0C) */
	uint32_t flags;       /* +0x18 */
	uint32_t type;        /* +0x3C */
	uint32_t p48, p50, p58, p68, p70;
	Script *owner;
	bool done() const {
		return (uint32_t)time == 0x80000000u;
	}
};

/* What the engine provides to atoms.  Methods return the new atom status: ST_DONE (finished) or ST_PENDING (the host completes it later with Script::stepDone). */
class ScriptHost {
public:
	virtual ~ScriptHost() {}
	virtual bool flagTest(uint32_t n) = 0;
	virtual void flagSet(uint32_t n, bool v) = 0;
	virtual void flagToggle(uint32_t n) {
		flagSet(n, !flagTest(n));
	}
	virtual void setVar(uint32_t addrOrId, uint32_t addr2, uint32_t value) = 0;   /* SetVar: *(char*)p48 = p58; if p50 *(int*)p50 = p58 */
	virtual void lockControls(int delta) = 0;                                      /* +1 / -1, clamped at 0 */
	virtual void gameLock(bool on) = 0;
	virtual void setRegionState(int region, int param) = 0;                        /* param > 0 enable, < 0 flag 0x1000, == 0 disable */
	virtual int callFn(uint32_t fn, uint32_t a, uint32_t b) = 0;                   /* room function pointer ids; 1 = done */
	virtual int execute(ScriptAtom &a) = 0;                                        /* everything else (Say, character commands, effects ...): ST_DONE or ST_PENDING */
	virtual int evalPosition(int mode, ScriptAtom &a) {
		(void)mode;
		(void)a;
		return 1;
	}
};

class Script {
public:
	typedef std::function<int(ScriptAtom &)> Callback;   /* room callback: 1 = done, else a status code */

	explicit Script(ScriptHost *host) : _host(host), _cb(), _elapsedDone(false) {}

	/* QGScript_AddAtom(timeCode, delay, type, p48, p50, p58, p68, p70).  timeCode 0: time = delay (the original adds random jitter from the delay's top byte; not applied). */
	ScriptAtom &addAtom(uint32_t timeCode, uint32_t delay, uint32_t type, uint32_t p48 = 0, uint32_t p50 = 0, uint32_t p58 = 0, uint32_t p68 = 0, uint32_t p70 = 0);
	void setCallback(const Callback &cb) {
		_cb = cb;
	}
	void setCompletion(const std::function<void(Script &)> &f) {
		_onComplete = f;
	}

	/* QGScript_Update(relative): elapsedMs of game time since the last call.  Returns true while the script is still running; false once all atoms are done. */
	bool update(uint32_t elapsedMs, bool relative = true);
	/* QGScript_StepDone: the host (or a finished action) completes a pending atom. */
	void stepDone(ScriptAtom &a);
	void cancel() {
		_atoms.clear();
		_cancelled = true;
	}
	void rewind(uint32_t a, uint32_t b);   /* QGScript_Rewind: re-times all atoms (semantics unverified) */

	/* QGScriptAtom_Execute: the type switch.  Room callbacks call this for atoms they do not handle themselves. */
	int executeAtom(ScriptAtom &a);

	size_t size() const {
		return _atoms.size();
	}
	ScriptAtom &atom(size_t i) {
		return _atoms[i];
	}
	bool cancelled() const {
		return _cancelled;
	}

private:
	void setStatus(ScriptAtom &a, int32_t s) {
		a.time = s;
	}
	ScriptHost *_host;
	Callback _cb;
	std::function<void(Script &)> _onComplete;
	std::deque<ScriptAtom> _atoms;   /* deque: atom pointers stay valid when atoms are added while the script runs */
	bool _elapsedDone;
	bool _cancelled = false;
};

#endif
