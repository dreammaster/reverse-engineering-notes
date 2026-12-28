#include "game.h"
#include <math.h>
#include <stdio.h>

Game::Game() : timeScale(1.0), walkSpeed(7.0), msPerChar(60.0), _clock(0), _timeOfDay(12 * 3600.0), _flagsAC(0), lineCycling(true), _inputLocks(0), _gameBusy(0) {
	for (int i = 0; i < 64; i++)
		_flags[i] = 0;
	_rng = 0x2545F491;
}

uint32_t Game::rnd(uint32_t n) {
	_rng = _rng * 1664525u + 1013904223u;
	return n ? (_rng >> 8) % n : 0;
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

void Game::playActorAnim(int h, uint32_t animId, GameActor::PlayMode mode) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	_actors[h - 1].anim = animId;
	_actors[h - 1].animStartMs = _clock;
	_actors[h - 1].mode = mode;
}

uint32_t Game::jitter(uint32_t spec) {
	uint32_t base = spec & 0xFFFFFF;
	uint32_t range = ((spec >> 24) * base) >> 8;
	if (!range)
		return base;
	uint32_t r = (rnd(256) * range) >> 8;
	return (rnd(256) & 1) ? base - r : base + r;
}

bool Game::postSeq(uint32_t objId, int state, int block, ScriptAtom *finish) {
	for (size_t i = 0; i < _actors.size(); i++)
		if (_actors[i].objId == objId && _actors[i].present)
			return postSeqActor((int)i + 1, state, block, finish);
	return false;
}

bool Game::postSeqActor(int h, int state, int block, ScriptAtom *finish) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].present)
		return false;
	GameActor &a = _actors[h - 1];
	if (a.seqWaiting) {   // a new command replaces the running one
		a.seqWaiting->time = ST_DONE;
		a.seqWaiting = nullptr;
	}
	if (!seqStart(h, state, block) || a.seq.speed == 0)
		return false;
	a.seqWaiting = finish;
	return true;
}

void Game::moveActor(int h, int entrySlot) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	GameActor &a = _actors[h - 1];
	a.entrySlot = entrySlot;
	a.walking = false;
	a.placed = false;
	if (a.walkDone) {
		a.walkDone->time = ST_DONE;
		a.walkDone = nullptr;
	}
}

bool Game::walkActor(int h, int entrySlot, ScriptAtom *finish) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId || !walkInfo)
		return false;
	GameActor &a = _actors[h - 1];
	uint32_t anim = 0;
	double speed = 0;
	NavPoint from, to;
	double orient;
	int region;
	if (!walkInfo(a.objId, &anim, &speed) || speed <= 0 || !_nav.getEntryPoint(entrySlot, &to, &orient, &region))
		return false;
	if (a.walking || a.placed) {
		from.x = a.pos[0];
		from.y = a.pos[1];
		from.z = a.pos[2];
	} else if (!_nav.getEntryPoint(a.entrySlot, &from, &orient, &region))
		return false;
	if (hypot(to.x - from.x, to.y - from.y) < 0.5)
		return false;
	if (a.walkDone)   // a new destination replaces the old one
		a.walkDone->time = ST_DONE;
	a.path.clear();
	if (!_nav.findPath(from, to, a.path) || a.path.empty())
		a.path.assign(1, to);   // rooms also send characters across closed regions: go straight
	a.pathPos = 0;
	a.pos[0] = from.x;
	a.pos[1] = from.y;
	a.pos[2] = from.z;
	a.yaw = atan2(a.path[0].y - from.y, a.path[0].x - from.x);
	a.walking = true;
	a.walkSpeed = speed;
	a.walkAnim = anim;
	a.walkStartMs = _clock;
	a.walkDone = finish;
	a.entrySlot = entrySlot;
	a.placed = false;
	return true;
}

bool Game::actorPlace(int h, double pos[3], double *yaw) const {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return false;
	const GameActor &a = _actors[h - 1];
	if (a.walking || a.placed) {
		for (int i = 0; i < 3; i++)
			pos[i] = a.pos[i];
		*yaw = a.yaw;
		return true;
	}
	NavPoint p;
	double orient = 0;
	if (!_nav.getEntryPoint(a.entrySlot, &p, &orient, 0))
		return false;
	pos[0] = p.x;
	pos[1] = p.y;
	pos[2] = p.z;
	*yaw = orient;
	return true;
}

bool Game::walkActorTo(int h, const double to[3], ScriptAtom *finish) {
	double from[3], yaw, speed = 0;
	uint32_t anim = 0;
	if (!walkInfo || !actorPlace(h, from, &yaw))
		return false;
	GameActor &a = _actors[h - 1];
	if (!walkInfo(a.objId, &anim, &speed) || speed <= 0 || hypot(to[0] - from[0], to[1] - from[1]) < 0.5)
		return false;
	if (a.walkDone)   // a new destination replaces the old one
		a.walkDone->time = ST_DONE;
	NavPoint start, end;
	start.x = from[0];
	start.y = from[1];
	start.z = from[2];
	end.x = to[0];
	end.y = to[1];
	end.z = to[2];
	a.path.clear();
	if (!_nav.findPath(start, end, a.path) || a.path.empty())
		a.path.assign(1, end);
	a.pathPos = 0;
	for (int i = 0; i < 3; i++)
		a.pos[i] = from[i];
	a.yaw = atan2(a.path[0].y - from[1], a.path[0].x - from[0]);
	a.walking = a.placed = true;   // it stays where it arrives
	a.walkSpeed = speed;
	a.walkAnim = anim;
	a.walkStartMs = _clock;
	a.walkDone = finish;
	return true;
}

void Game::turnActor(int h, double yaw) {
	double pos[3], was;
	if (h < 1 || h > (int)_actors.size() || _actors[h - 1].walking || !actorPlace(h, pos, &was))
		return;
	placeActor(h, pos, yaw);
}

void Game::placeActor(int h, const double pos[3], double yaw) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	GameActor &a = _actors[h - 1];
	for (int i = 0; i < 3; i++)
		a.pos[i] = pos[i];
	a.yaw = yaw;
	a.placed = true;
	a.walking = false;
}

void Game::approach(int h, const double to[3], double speed, uint32_t over) {
	double from[3], yaw;
	if (speed <= 0 || !actorPlace(h, from, &yaw))
		return;
	GameActor &a = _actors[h - 1];
	uint32_t anim = a.anim;
	double cycle = 0;
	if (walkInfo)
		walkInfo(a.objId, &anim, &cycle);
	if (!a.walking)
		a.walkStartMs = _clock;
	for (int i = 0; i < 3; i++)
		a.pos[i] = from[i];
	NavPoint p;
	p.x = to[0];
	p.y = to[1];
	p.z = to[2];
	a.path.assign(1, p);
	a.pathPos = 0;
	a.walkSpeed = speed;
	a.walkAnim = over ? over : anim;
	a.walking = a.placed = true;
}

void Game::stopActor(int h) {
	if (h >= 1 && h <= (int)_actors.size())
		_actors[h - 1].walking = false;
}

void Game::standActor(int h) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	GameActor &a = _actors[h - 1];
	a.walking = false;
	if (a.walkDone)
		a.walkDone->time = ST_DONE;
	if (a.seqWaiting)
		a.seqWaiting->time = ST_DONE;
	a.walkDone = a.seqWaiting = nullptr;
	setActorRest(h, a.objId * 100, 0);
}

void Game::stepWalk(uint32_t dt) {
	for (GameActor &a : _actors) {
		if (!a.objId || !a.walking)
			continue;
		double budget = a.walkSpeed * dt / 1000.0;
		while (budget > 0 && a.pathPos < a.path.size()) {
			const NavPoint &t = a.path[a.pathPos];
			const double dx = t.x - a.pos[0], dy = t.y - a.pos[1], d = hypot(dx, dy);
			if (d > 1e-6)
				a.yaw = atan2(dy, dx);
			if (d <= budget) {
				a.pos[0] = t.x;
				a.pos[1] = t.y;
				a.pos[2] = t.z;
				budget -= d;
				a.pathPos++;
			} else {
				a.pos[0] += dx / d * budget;
				a.pos[1] += dy / d * budget;
				a.pos[2] += (t.z - a.pos[2]) * budget / d;
				budget = 0;
			}
		}
		if (a.pathPos >= a.path.size()) {
			a.walking = false;
			if (a.walkDone) {
				a.walkDone->time = ST_DONE;
				a.walkDone = nullptr;
			}
		}
	}
}

void Game::setActorClass(int h, int cls) {
	if (h >= 1 && h <= (int)_actors.size() && _actors[h - 1].objId)
		_actors[h - 1].seq.states = npcSeqStates(cls);
}

void Game::setActorPosture(int h, int posture) {
	seqStart(h, 0, posture);
}

/* Rest pose = state 0 of the class sequences. */
void Game::setActorRest(int h, uint32_t anim, uint32_t frame) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	if (!seqStart(h, 0, 0)) {
		_actors[h - 1].restFrame = frame;
		playActorAnim(h, anim, GameActor::kHold);
	}
}

void Game::setActorIdleCycle(int h, uint32_t waitSpec, uint32_t activeSpec, uint32_t, uint32_t) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId)
		return;
	GameActor &a = _actors[h - 1];
	a.waitSpec = waitSpec;
	a.activeSpec = activeSpec;
	a.cyclePhase = 1;
	a.cycleNextMs = _clock + jitter(waitSpec);
}

void Game::endIdleCycle(int h) {
	if (h >= 1 && h <= (int)_actors.size())
		_actors[h - 1].cyclePhase = 0;
}

/* Idle timer of the character tick (sub_421210): wait -> command 6 (state 0x17) -> command 7 (state 0x18) -> wait. */
void Game::stepIdle() {
	for (size_t i = 0; i < _actors.size(); i++) {
		GameActor &a = _actors[i];
		if (!a.objId || !a.present || !a.cyclePhase || _clock < a.cycleNextMs)
			continue;
		int h = (int)i + 1;
		if (a.cyclePhase == 1) {
			seqStart(h, 23, 0);
			a.cyclePhase = 2;
			a.cycleNextMs = _clock + jitter(a.activeSpec);
		} else {
			seqStart(h, 24, 0);
			a.cyclePhase = 1;
			a.cycleNextMs = _clock + jitter(a.waitSpec);
		}
	}
}

void Game::deleteActor(int h) {
	if (h >= 1 && h <= (int)_actors.size())
		_actors[h - 1] = GameActor();
}

/* Command 0x1A, QGAnimController::Execute case 26 (sub_439BC0 at 0x43A599): state 0x8000 (dead), effect 0xC8 at the body, sound 0xEBBF, and one fragment object per model part (sub_4386A0 -> sub_4B5710):
   start 3 + 0.004 * rand(255) feet above the body, heading rand(255) steps of a circle at 0.015 - 0.0001 * rand(63) ft/ms, upward speed 0.02 - 0.00015 * rand(127) ft/ms, random initial tumble,
   lifetime 5000 + rand(2048) ms; stepFragments does the flight. */
int Game::killActor(int h) {
	if (h < 1 || h > (int)_actors.size() || !_actors[h - 1].objId || !_actors[h - 1].present)
		return 0;
	GameActor a = _actors[h - 1];
	_actors[h - 1].present = false;
	double at[3], orient = 0;
	if (a.walking || a.placed) {
		for (int i = 0; i < 3; i++)
			at[i] = a.pos[i];
		orient = a.yaw;
	} else {
		NavPoint entry;
		if (!_nav.getEntryPoint(a.entrySlot, &entry, &orient, 0))
			return 0;
		at[0] = entry.x;
		at[1] = entry.y;
		at[2] = entry.z;
	}
	const NavPoint p = {at[0], at[1], at[2]};
	if (effectHook)
		effectHook(0xC8, at);
	{
		static const double kBlue[3] = {0.1, 0.4, 1.0};
		double centre[3] = {p.x, p.y, p.z + 3.0};   // the original centres it on half the model height
		spawnBurst(centre, (a.objId >= 0x53 && a.objId <= 0x55) ? kBlue : 0, 200);
	}
	if (soundHook)
		soundHook(0xEBBF, at);
	int n = partCount ? partCount(a.objId) : 16;
	const double kTwoPi = 6.283185307179586;
	for (int i = 0; i < n; i++) {
		GameFragment f;
		f.objId = a.objId;
		f.part = i;
		f.anim = a.anim;
		f.animStartMs = a.animStartMs;
		f.poseMs = _clock;
		f.pos[0] = p.x;
		f.pos[1] = p.y;
		f.pos[2] = p.z + 3.0 + 0.004 * rnd(255);
		double dir = kTwoPi * rnd(255) / 255.0, speed = 0.015 - 0.0001 * rnd(63);
		f.vel[0] = cos(dir) * speed;
		f.vel[1] = sin(dir) * speed;
		f.vel[2] = 0.02 - 0.00015 * rnd(127);
		f.yaw = orient;
		f.tumble = kTwoPi * rnd(255) / 255.0;
		f.spin = 0.02;
		f.lifeMs = 5000 + (int32_t)rnd(0x7FF);
		f.blue = a.objId >= 0x53 && a.objId <= 0x55;
		_fragments.push_back(f);
	}
	return n;
}

/* Fragment flight (sub_4B5A30 / sub_4B0B80): lifetime counts down; it is removed when it runs out, or when it has nearly stopped (|vz| < 0.005) within 0.05 ft of the floor. In the air the vertical speed gets the nav region's
   gravity (RGD region record +0x28, -3.2152e-05 ft/ms^2) times the frame time; touching the floor puts the physics step into its 'on the floor' state (it slides along the plane and stops), so the fragment is removed on landing
   (there is no bounce: the 0.8 stored at fragment +0xE8 is never read by the step). */
bool Game::addParticle(const GameParticle &p) {
	if (_particles.size() >= 0x400)
		return false;
	_particles.push_back(p);
	return true;
}

/* sub_4A2360 / sub_4A26E0: count/2 rounds of three particles at the emitter: two single pixels of the colour (0.8, 0, 0 by default) and one dark blob (0.375 of it: 0.3, 0, 0) of radius 0.08 + 0.0005 * r(255) feet.
   Each flies off in a random direction: horizontal speed r(255) * 4e-5 ft/ms (sin/cos of r(255) steps of a circle), vertical (r(511) - 256) * 4e-5, acceleration (0, 0, -2e-5) ft/ms^2, lifetime 500 + r(255) ms. */
void Game::spawnBurst(const double pos[3], const double *rgb, int count) {
	static const double kRed[3] = {0.8, 0.0, 0.0};
	const double *c = rgb ? rgb : kRed;
	const double kTwoPi = 6.283185307179586;
	for (int i = 0; i < count / 2; i++) {
		for (int k = 0; k < 3; k++) {
			GameParticle p;
			for (int j = 0; j < 3; j++)
				p.pos[j] = pos[j];
			double dir = kTwoPi * rnd(256) / 256.0, speed = rnd(256) * 4e-5;
			p.vel[0] = sin(dir) * speed;
			p.vel[1] = cos(dir) * speed;
			p.vel[2] = ((int)rnd(512) - 256) * 4e-5;
			p.acc[2] = -2e-5;
			p.lifeMs = 500 + (int32_t)rnd(256);
			p.type = k == 2 ? 2 : 0;
			double scale = k == 2 ? 0.375 : 1.0;
			for (int j = 0; j < 3; j++)
				p.color[j] = c[j] * scale;
			if (k == 2)
				p.size = 0.08 + 0.0005 * rnd(256);
			if (!addParticle(p))
				return;
		}
	}
}

/* sub_4A75A0 / sub_4A7970: ms/2 rounds of two particles (one pixel, one blob) per frame, placed behind the moving object (pos - vel * r(31) * dt * 0.03) with a +-0.15 ft jitter, drifting down at 1 ft/s, lifetime 160 + r(511) ms. */
void Game::spawnTrail(const double pos[3], const double vel[3], uint32_t ms, const double *rgb) {
	static const double kRed[3] = {0.8, 0.0, 0.0};
	const double *c = rgb ? rgb : kRed;
	for (uint32_t i = 0; i < ms / 2; i++) {
		for (int k = 0; k < 2; k++) {
			GameParticle p;
			double back = rnd(32) * (double)(ms * 2) * 0.03;
			for (int j = 0; j < 3; j++)
				p.pos[j] = pos[j] - vel[j] * back + ((int)rnd(32) - 15) * 0.01;
			p.vel[2] = -0.001;
			p.lifeMs = 160 + (int32_t)rnd(512);
			p.type = k ? 2 : 0;
			for (int j = 0; j < 3; j++)
				p.color[j] = c[j] * (k ? 0.375 : 1.0);
			if (k)
				p.size = 0.08 + 0.0005 * rnd(256);
			if (!addParticle(p))
				return;
		}
	}
}

void Game::stepParticles(uint32_t dt) {
	for (size_t i = 0; i < _particles.size();) {
		GameParticle &p = _particles[i];
		p.lifeMs -= (int32_t)dt;
		if (p.lifeMs < 0) {
			_particles.erase(_particles.begin() + i);
			continue;
		}
		for (int k = 0; k < 3; k++) {
			p.vel[k] += p.acc[k] * dt;
			p.pos[k] += p.vel[k] * dt;
		}
		i++;
	}
}

void Game::stepFragments(uint32_t dt) {
	for (size_t i = 0; i < _fragments.size();) {
		GameFragment &f = _fragments[i];
		f.lifeMs -= (int32_t)dt;
		bool dead = f.lifeMs < 0;
		if (!dead) {
			static const double kBlue[3] = {0.1, 0.4, 1.0};
			spawnTrail(f.pos, f.vel, dt / 2, f.blue ? kBlue : 0);
			f.tumble += f.spin * dt;
			int r = _nav.findRegion(f.pos[0], f.pos[1], f.pos[2] + 2.0);
			f.vel[2] += (r >= 0 ? _nav.gravity(r) : -3.2152e-05) * dt;
			for (int k = 0; k < 3; k++)
				f.pos[k] += f.vel[k] * dt;
			if (r >= 0 && f.pos[2] <= _nav.floorHeight(r, f.pos[0], f.pos[1]) && f.vel[2] < 0)
				dead = true;   // landed
		}
		if (dead)
			_fragments.erase(_fragments.begin() + i);
		else
			i++;
	}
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

void Game::graphicPlay(int h, bool reverse) {
	if (h < 1 || h > (int)_graphics.size() || !_graphics[h - 1].id)
		return;
	GameGraphic &g = _graphics[h - 1];
	g.attached = g.shown = g.once = g.animate = true;
	g.reverse = reverse;
	g.startMs = _clock;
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

int Game::nextSeq(int tree, int noun, int verb, int cond) {
	std::map<int, QgmTree>::iterator t = _trees.find(tree);
	const QgmNode *n = t == _trees.end() ? 0 : qgmFind(t->second, noun, verb, cond, 1);
	if (!n)
		return -1;
	if (!lineCycling)
		return 1;
	std::vector<int> key(4);
	key[0] = tree;
	key[1] = noun;
	key[2] = verb;
	key[3] = cond;
	std::map<std::vector<int>, int>::iterator c = _seqCursor.find(key);
	int cur = c == _seqCursor.end() ? 1 : c->second;
	int count = n->subCount;
	int res = cur;
	if (n->mode == 2) {
		res = cur = 1 + (int)rnd(count > 0 ? count : 1);
	} else if (n->mode == 1) {
		cur++;
		if (cur > count)
			cur = 1;
	} else {
		cur++;
		if (cur > count)
			cur = 0;
	}
	_seqCursor[key] = cur;
	return res;
}

bool Game::queueLine(int tree, int noun, int verb, int cond, ScriptAtom *atom, std::function<void()> onDone) {
	int seq = nextSeq(tree, noun, verb, cond);
	if (seq < 0)
		return false;
	if (seq == 0) {   /* a silent turn: the engine resets the talk manager and finishes the line at once (sub_47DC00) */
		if (onDone)
			onDone();
		return false;
	}
	std::map<int, QgmTree>::iterator t = _trees.find(tree);
	const QgmNode *n = qgmFind(t->second, noun, verb, cond, seq);
	if (!n)
		return false;
	DialogLine d;
	d.tree = tree;
	d.noun = noun;
	d.verb = verb;
	d.cond = cond;
	d.seq = seq;
	d.startMs = _clock;
	d.text = n->text;
	d.voice = qgmVoiceName('a', tree, noun, verb, cond, seq);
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

bool Game::clickNoun(int tree, int noun, int verb) {
	if (noun <= 0)
		return false;
	ClickEvent event = verb == 1 ? kEventLook : verb == 4 ? kEventAct : kEventItem;
	if (roomClickHandler && roomClickHandler(noun, verb, event))
		return true;
	return say(tree, noun, verb, 0);
}

bool Game::enterRoom(int tree) {
	return say(tree, 0, 209, 0);
}

int Game::execute(ScriptAtom &a) {
	char buf[64];
	switch (a.type) {
	case STEP_SAY:
		return say(a) ? ST_PENDING : ST_DONE;      /* the engine also reports a missing line */
	case 0x00:   /* PostCmd1B: p48 = target object, p50 = controller state, p58 = block (-1 = current) */
		return postSeq(a.p48, (int)a.p50, (int)a.p58, &a) ? ST_PENDING : ST_DONE;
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
	stepFragments(dt);
	stepParticles(dt);
	stepIdle();
	stepSeq(dt);
	stepWalk(dt);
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
