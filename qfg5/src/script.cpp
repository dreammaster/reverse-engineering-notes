#include "script.h"

ScriptAtom &Script::addAtom(uint32_t timeCode, uint32_t delay, uint32_t type, uint32_t p48, uint32_t p50, uint32_t p58, uint32_t p68, uint32_t p70) {
	ScriptAtom a = ScriptAtom();
	a.owner = this;
	a.flags = timeCode;
	a.time = timeCode ? (int32_t)timeCode : (int32_t)(delay & 0xFFFFFF);   /* jitter (delay >> 24) ignored */
	a.delay = delay;
	a.link = -1;
	a.type = type;
	a.p48 = p48;
	a.p50 = p50;
	a.p58 = p58;
	a.p68 = p68;
	a.p70 = p70;
	_atoms.push_back(a);
	return _atoms.back();
}

int Script::executeAtom(ScriptAtom &a) {
	switch (a.type) {
	case STEP_LOCK_CONTROLS:
		_host->lockControls(+1);
		return ST_DONE;
	case STEP_UNLOCK_CONTROLS:
		_host->lockControls(-1);
		return ST_DONE;
	case STEP_GAME_LOCK:
		_host->gameLock(a.p48 != 0);
		return ST_DONE;
	case STEP_CALLFN1:
		return _host->callFn(a.p48, a.p50, 0) == 1 ? ST_DONE : ST_PENDING;
	case STEP_CALLFN2:
		return _host->callFn(a.p48, a.p50, a.p58) == 1 ? ST_DONE : ST_PENDING;
	case STEP_SCRIPT_CANCEL:
		cancel();
		return ST_DONE;
	case STEP_SCRIPT_REWIND:
		rewind(a.p48, a.p50);
		return ST_DONE;
	case STEP_SET_FLAG:
		_host->flagSet(a.p48, true);
		return ST_DONE;
	case STEP_CLEAR_FLAG:
		_host->flagSet(a.p48, false);
		return ST_DONE;
	case STEP_TOGGLE_FLAG:
		_host->flagToggle(a.p48);
		return ST_DONE;
	case STEP_SET_VAR:
		_host->setVar(a.p48, a.p50, a.p58);
		return ST_DONE;
	case STEP_SET_REGION_STATE:
		_host->setRegionState((int)a.p48, (int)a.p50);
		return ST_DONE;   /* param = the atom's second value (unverified: p50) */
	default:
		if (a.type >= NUM_STEP_TYPES)
			return ST_DONE;   /* the engine throws "Undefined Script Action" */
		return _host->execute(a);
	}
}

void Script::stepDone(ScriptAtom &a) {
	setStatus(a, ST_DONE);
}

void Script::rewind(uint32_t, uint32_t) {
	for (size_t i = 0; i < _atoms.size(); i++)
		if (!_atoms[i].done())
			_atoms[i].time = (int32_t)(_atoms[i].delay & 0xFFFFFF);
}

/* Port of QGScript_Update (0x4B73C0).  Every atom is looked at in order; an atom that is not due does NOT stop the script: it only makes the atoms chained to it
   (timing codes with bit 0x40000000: ST_CHAIN / ST_RELDELAY) be skipped, unless the atom itself has FLAG_PARALLEL. */
bool Script::update(uint32_t elapsedMs, bool relative) {
	for (size_t i = 0; i < _atoms.size() && !_cancelled; i++) {
		ScriptAtom &a = _atoms[i];
		int32_t t = a.time, newTime = t;
		bool wait = false;
		if (t < 0) {
			uint32_t m = (uint32_t)t & 0xFBFFFFFFu;
			switch (m) {
			case 0x80000000u:
				continue;                                   /* done */
			case 0x88000000u:
				wait = !_host->evalPosition(0, a);
				break;
			case 0x98000000u:
				wait = !_host->evalPosition(1, a);
				break;
			case 0xA8000000u:
				wait = !_host->evalPosition(2, a);
				break;
			case 0x90000000u:
				wait = true;
				break;
			case 0xA0000000u:
				wait = !(a.link >= 0 && a.link < (int)_atoms.size() && _atoms[a.link].done());
				break;
			case 0xB0000000u:
				continue;                                   /* pending: completes through stepDone */
			case 0xC0000000u: {                                           /* chain: wait for the first atom of the parallel run before this one */
				size_t j = i ? i - 1 : 0;
				if (_atoms[j].flags & FLAG_PARALLEL)
					while (j > 0 && (_atoms[j - 1].flags & FLAG_PARALLEL))
						j--;
				wait = i > 0 && !_atoms[j].done();
				newTime = (int32_t)(a.delay & 0xFFFFFF);
				break;
			}
			case 0xE0000000u:
				newTime = (int32_t)(a.delay & 0xFFFFFF);
				break;
			default:
				continue;
			}
			if (m != 0xC0000000u && m != 0xE0000000u)
				newTime = t;
		}
		if (!wait && newTime >= 0 && newTime != ST_ACCUM) {
			if (relative) {
				newTime -= (int32_t)elapsedMs;
				if (newTime < 0)
					newTime = 0;
			}
			a.time = newTime;
			wait = newTime > 0;
		}
		if (!wait) {
			int32_t before = a.time, status;
			if (_cb) {
				int r = _cb(a);
				status = r == 1 ? ST_DONE : r;
			} else
				status = executeAtom(a);
			if (a.time == before)
				a.time = status;
		}
		if (wait && !(a.flags & FLAG_PARALLEL)) {
			while (i + 1 < _atoms.size() && (_atoms[i + 1].time & 0x40000000))
				i++;   /* skip atoms chained to this one */
		}
	}
	if (_cancelled)
		return false;
	bool all = !_atoms.empty();
	for (size_t i = 0; i < _atoms.size(); i++)
		all = all && _atoms[i].done();
	if (all) {
		if (_onComplete)
			_onComplete(*this);
		return false;
	}
	return !_atoms.empty();
}
