#include "game.h"
#include <math.h>
#include <stdio.h>

Game::Game() : timeScale(1.0), walkSpeed(7.0), msPerChar(60.0), _clock(0), _timeOfDay(12 * 3600.0), _flagsAC(0), _inputLocks(0), _gameBusy(0) {
	for (int i = 0; i < 64; i++)
		_flags[i] = 0;
}

void Game::setNav(const uint8_t *rgd, size_t size) {
	_nav.load(rgd, size);
}

int Game::spawnActor(uint32_t objId, int entrySlot) {
	GameActor a;
	a.objId = objId;
	a.entrySlot = entrySlot;
	a.anim = objId * 100;
	a.animStartMs = _clock;
	_actors.push_back(a);
	return (int)_actors.size();
}

void Game::setActorPresent(int h, bool present) {
	if (h >= 1 && h <= (int)_actors.size() && _actors[h - 1].objId)
		_actors[h - 1].present = present;
}

void Game::playActorAnim(int h, uint32_t animId) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	_actors[h - 1].anim = animId;
	_actors[h - 1].animStartMs = _clock;
}

void Game::deleteActor(int h) {
	if (h >= 1 && h <= (int)_actors.size())
		_actors[h - 1] = GameActor();
}

int Game::newGraphic(uint32_t id) {
	GameGraphic g;
	g.id = id;
	_graphics.push_back(g);
	return (int)_graphics.size();
}

void Game::viewAddGraphic(int h) {
	if (h >= 1 && h <= (int)_graphics.size() && _graphics[h - 1].id)
		_graphics[h - 1].attached = true;
}

void Game::graphicDraw(int h, bool on) {
	if (h < 1 || h > (int)_graphics.size() || !_graphics[h - 1].id)
		return;
	GameGraphic &g = _graphics[h - 1];
	if (on && !g.shown)
		g.startMs = _clock;
	g.shown = on;
}

void Game::graphicSetSub(int h, uint32_t sub) {
	if (h < 1 || h > (int)_graphics.size() || !_graphics[h - 1].id)
		return;
	_graphics[h - 1].animate = false;
	_graphics[h - 1].sub = sub;
}

void Game::deleteGraphic(int h) {
	if (h >= 1 && h <= (int)_graphics.size())
		_graphics[h - 1] = GameGraphic();
}

void Game::flagSet(uint32_t n, bool v) {
	if (n >= 32 * 64)
		return;
	if (v)
		_flags[n >> 5] |= 1u << (n & 31);
	else
		_flags[n >> 5] &= ~(1u << (n & 31));
}

void Game::setVar(uint32_t a, uint32_t b, uint32_t v) {
	_vars[a] = v & 0xFF;
	if (b)
		_vars[b] = v;
}

void Game::setTimeOfDay(double seconds) {
	_timeOfDay = fmod(fmod(seconds, 86400.0) + 86400.0, 86400.0);
}

void Game::setRegionState(int r, int p) {
	if (p > 0)
		_nav.enableRegion(r);
	else if (p < 0)
		_nav.setRegionFlag(r);
	else
		_nav.disableRegion(r);
}

int Game::callFn(uint32_t fn, uint32_t a, uint32_t b) {
	return onCallFn ? onCallFn(fn, a, b) : 1;
}

WorldObject &Game::createObject(uint32_t id, int entry) {
	WorldObject &o = _objects[id];
	o.id = id;
	if (entry >= 0)
		placeAtEntry(id, entry);
	return o;
}

WorldObject *Game::findObject(uint32_t id) {
	std::map<uint32_t, WorldObject>::iterator i = _objects.find(id);
	return i == _objects.end() ? 0 : &i->second;
}

bool Game::placeAtEntry(uint32_t obj, int entry) {
	WorldObject *o = findObject(obj);
	NavPoint p;
	double orient;
	int region;
	if (!o || !_nav.getEntryPoint(entry, &p, &orient, &region))
		return false;
	o->pos = p;
	o->orient = orient;
	o->region = region;
	o->path.clear();
	o->pathPos = 0;
	return true;
}

bool Game::walkTo(uint32_t obj, const NavPoint &to, ScriptAtom *finish) {
	WorldObject *o = findObject(obj);
	if (!o)
		return false;
	std::vector<NavPoint> wp;
	if (!_nav.findPath(o->pos, to, wp))
		return false;
	o->path = wp;
	o->pathPos = 0;
	o->waiting = finish;
	return true;
}

Script &Game::newScript() {
	_scripts.push_back(std::unique_ptr<Script>(new Script(this)));
	return *_scripts.back();
}

bool Game::queueLine(int tree, int noun, int verb, int cond, ScriptAtom *atom, std::function<void()> onDone) {
	std::map<int, QgmTree>::iterator t = _trees.find(tree);
	const QgmNode *n = t == _trees.end() ? 0 : qgmFind(t->second, noun, verb, cond, 1);
	if (!n)
		return false;
	DialogLine d;
	d.tree = tree;
	d.noun = noun;
	d.verb = verb;
	d.cond = cond;
	d.seq = 1;
	d.startMs = _clock;
	d.text = n->text;
	d.voice = qgmVoiceName('a', tree, noun, verb, cond, 1);
	uint32_t voiceMs = voiceDurationMs ? voiceDurationMs(d.voice) : 0;
	d.endMs = _clock + (voiceMs ? voiceMs + 300 : (uint32_t)(msPerChar * (double)d.text.size() + 500));   /* recorded voice + a short pause, else a reading-time estimate */
	d.hasVoice = voiceMs != 0;
	_dialog.push_back(d);
	Speaking sp;
	sp.endMs = d.endMs;
	sp.atom = atom;
	sp.onDone = onDone;
	_speaking.push_back(sp);
	return true;
}

bool Game::say(ScriptAtom &a) {
	/* QGScriptAtom_Execute case 0x28: tree = p48, noun = p50 >> 24, verb = (p50 >> 12) & 0x3FF, cond = p50 & 0x3FF */
	return queueLine((int)a.p48, (int)(a.p50 >> 24), (int)((a.p50 >> 12) & 0x3FF), (int)(a.p50 & 0x3FF), &a, std::function<void()>());
}

bool Game::say(int tree, int noun, int verb, int cond, std::function<void()> onDone) {
	return queueLine(tree, noun, verb, cond, 0, onDone);
}

int Game::execute(ScriptAtom &a) {
	char buf[64];
	switch (a.type) {
	case STEP_SAY:
		return say(a) ? ST_PENDING : ST_DONE;      /* the engine also reports a missing line */
	case 0x03:   /* PostCmd107_EntryPoint (hypothesis: place the target at entry point p58) */
	case 0x06:   /* PostCmd102_EntryPoint */
		placeAtEntry(a.p48, (int)a.p58);
		return ST_DONE;
	case 0x04: { /* PostCmd100_Nav (hypothesis: walk the target to entry point p58) */
		NavPoint p;
		double o;
		int r;
		if (_nav.getEntryPoint((int)a.p58, &p, &o, &r) && walkTo(a.p48, p, &a))
			return ST_PENDING;
		return ST_DONE;
	}
	default:
		snprintf(buf, sizeof(buf), "type 0x%02X at %u ms", a.type, _clock);
		_unhandled.push_back(buf);
		return ST_DONE;
	}
}

void Game::update(uint32_t dt) {
	_clock += dt;
	setTimeOfDay(_timeOfDay + dt * timeScale / 1000.0);
	/* walking */
	for (std::map<uint32_t, WorldObject>::iterator it = _objects.begin(); it != _objects.end(); ++it) {
		WorldObject &o = it->second;
		double budget = walkSpeed * dt / 1000.0;
		while (budget > 0 && o.pathPos < o.path.size()) {
			const NavPoint &t = o.path[o.pathPos];
			double dx = t.x - o.pos.x, dy = t.y - o.pos.y, d = hypot(dx, dy);
			if (d <= budget) {
				o.pos = t;
				budget -= d;
				o.pathPos++;
			} else {
				o.pos.x += dx / d * budget;
				o.pos.y += dy / d * budget;
				o.pos.z = t.z;
				budget = 0;
			}
			if (d > 1e-6)
				o.orient = atan2(dy, dx);
		}
		if (o.pathPos >= o.path.size() && !o.path.empty()) {
			o.path.clear();
			o.pathPos = 0;
			o.region = _nav.findRegion(o.pos.x, o.pos.y, o.pos.z, 1.0);
			if (o.waiting) {
				o.waiting->time = ST_DONE;
				o.waiting = 0;
			}
		}
	}
	/* speech */
	for (size_t i = 0; i < _speaking.size();) {
		if (_clock >= _speaking[i].endMs) {
			Speaking sp = _speaking[i];
			_speaking.erase(_speaking.begin() + i);
			if (sp.atom)
				sp.atom->time = ST_DONE;
			if (sp.onDone)
				sp.onDone();
		} else
			i++;
	}
	for (size_t i = 0; i < _scripts.size(); i++)
		_scripts[i]->update(dt);
}
