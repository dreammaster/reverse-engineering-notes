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

#include "effects.h"
#include "particles.h"
#include "nav.h"
#include "npcseq.h"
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
	bool hasVoice;   /* a recording exists and set the duration */
};

/* A QGGraphic created by a room (QGGame slot +0x14 NewQGGraphic): a GRA resource id plus the state the room drives through the panorama view
 * (slot +0x1C AddGraphic = attached) and QGGraphic slot +0x14 Draw(1) = shown. Multi-frame graphics loop through their sub-frames while shown. */
struct GameGraphic {
	uint32_t id;
	bool attached, shown;
	uint32_t startMs;     /* clock value when it was last shown (animation phase) */
	uint32_t sub;         /* fixed sub-frame when `animate` is off */
	bool animate;
	bool once, reverse;   /* played once and left on its last sub-frame; from the last to the first */
	GameGraphic() : id(0), attached(false), shown(false), startMs(0), sub(0), animate(true), once(false), reverse(false) {}
};

/* A 3-D character placed in the room by NewCharacterD4(objId, ..., entrySlot, handler): the model number is the object id and its animations are id*100 + n (docs/formats.md). */
struct GameActor {
	uint32_t objId;
	int entrySlot;        /* nav entry point that gives the position and facing */
	bool present;         /* spawned and visible */
	uint32_t anim;        /* current animation id (objId * 100 + n) */
	uint32_t animStartMs; /* clock value when `anim` started */
	enum PlayMode {
		kLoop,            /* repeat */
		kOnce,            /* play once, then hold the last frame */
		kHold             /* hold the first frame (the rest pose) */
	};
	PlayMode mode;
	/* The rest pose is the controller's state 0: one animation held at a frame. */
	uint32_t restFrame;
	/* Idle timer (character tick sub_421210, configured by net message 7): waits `waitSpec`, then runs the active sequence (state 0x17) for `activeSpec`, then the end sequence (state 0x18). Specs are the engine's packed ms | jitter<<24. */
	uint32_t waitSpec, activeSpec;
	uint32_t activeAnim, endAnim, restAnim;
	uint32_t cyclePhase;  /* 0 = none, 1 = waiting, 2 = active, 3 = ending */
	bool seqOn;           /* the sequence player drives the animation frame */
	SeqPlayer seq;
	ScriptAtom *seqWaiting; /* script step (PostCmd1B) finished when the sequence stops */
	uint32_t cycleNextMs; /* clock value of the next phase change */
	/* Walking (walkActor): while `walking` the actor is at `pos` facing `yaw` and shows `walkAnim`, not `anim`; on arrival it stands at `entrySlot`,
	   which is the destination from the start. */
	bool walking;
	double pos[3], yaw;
	std::vector<NavPoint> path;
	size_t pathPos;
	double walkSpeed;          /* feet per second */
	uint32_t walkAnim, walkStartMs;
	ScriptAtom *walkDone;      /* script step finished on arrival */
	bool placed;               /* `pos` and `yaw` say where it is, not the entry point (fighters move freely) */
	GameActor() : objId(0), entrySlot(0), present(false), anim(0), animStartMs(0), mode(kLoop), restFrame(0), waitSpec(0), activeSpec(0), activeAnim(0), endAnim(0), restAnim(0), cyclePhase(0), seqOn(false), seqWaiting(nullptr), cycleNextMs(0), walking(false), yaw(0), pathPos(0), walkSpeed(0), walkAnim(0), walkStartMs(0), walkDone(nullptr), placed(false) {
		pos[0] = pos[1] = pos[2] = 0;
	}
};

/* A body part flung out when a character dies (QGCharacter command 0x1A, class at 0x50EFD8 built by sub_4B5710): a copy of the character showing a single model part. */
struct GameFragment {
	uint32_t objId;       /* model of the dead character (0 = free slot) */
	int part;             /* the one model part this fragment shows */
	uint32_t anim;        /* pose the part is frozen in */
	uint32_t poseMs;      /* clock value the pose is taken at (animation phase when it died) */
	uint32_t animStartMs;
	double pos[3];        /* feet origin of the copy, feet (x, y, up) */
	double vel[3];        /* feet per ms */
	double yaw, tumble;   /* heading and tumble angle (radians) */
	double spin;          /* tumble rate, radians per ms */
	int32_t lifeMs;       /* remaining lifetime */
	bool blue;            /* object classes 0x53..0x55 bleed blue (0.1, 0.4, 1.0) */
	GameFragment() : objId(0), part(0), anim(0), poseMs(0), animStartMs(0), yaw(0), tumble(0), spin(0), lifeMs(0), blue(false) {
		for (int i = 0; i < 3; i++)
			pos[i] = vel[i] = 0;
	}
};

/* A model that is not a character: a thrown or shot thing in the air (the class at 0x50EF78), or the dragon a spell calls up. */
struct GameFlyer {
	uint32_t objId;
	double pos[3];
	double yaw, tumble;   /* heading and how far it has turned over (radians) */
	uint32_t frame;       /* of animation objId * 100; past the end, the last */
	double unitsPerFoot;
	double clear;         /* how far it shows through, 0 solid */
	bool atOrigin;        /* placed by its model's origin, not by its lowest point */
};

/* Event types of a click message (+0x14, sub_4585F0). The special item cases (giving, fighting, key items: 10, 12, 15, 16) are not modelled. */
enum ClickEvent {
	kEventLook = 9,
	kEventAct = 13,
	kEventItem = 14
};

class Game : public ScriptHost {
public:
	Game();

	void setNav(const uint8_t *rgd, size_t size);
	void addTree(int id, const QgmTree &t) {
		_trees[id] = t;
	}
	/// A line of a loaded tree, 0 if there is none.
	const QgmNode *node(int tree, int noun, int verb, int cond, int seq) const {
		const std::map<int, QgmTree>::const_iterator t = _trees.find(tree);
		return t == _trees.end() ? 0 : qgmFind(t->second, noun, verb, cond, seq);
	}
	/// The text of a line of a loaded tree, empty if there is none.
	std::string lineText(int tree, int noun, int verb, int cond, int seq = 1) const {
		const std::map<int, QgmTree>::const_iterator t = _trees.find(tree);
		const QgmNode *n = t == _trees.end() ? 0 : qgmFind(t->second, noun, verb, cond, seq);
		return n ? n->text : std::string();
	}
	Nav &nav() {
		return _nav;
	}
	const Nav &nav() const {
		return _nav;
	}

	WorldObject &createObject(uint32_t id, int entryPoint = -1);     /* NewCharacter*: place at an entry point (or the origin) */
	WorldObject *findObject(uint32_t id);                            /* QGGame_FindObject */
	bool placeAtEntry(uint32_t obj, int entry);
	bool walkTo(uint32_t obj, const NavPoint &to, ScriptAtom *finish = 0);   /* path through enabled regions (Nav::findPath); false if unreachable */

	/* Room host API for graphics (what Room200/Room210 do: NewQGGraphic, view->AddGraphic, graphic->Draw(1), graphic destructor). Handles are stable indexes (>= 1). */
	int newGraphic(uint32_t id);
	void viewAddGraphic(int handle);
	void graphicDraw(int handle, bool on);
	/* Shows a graphic and plays it once, forward or backward. */
	void graphicPlay(int h, bool reverse);
	void graphicSetSub(int handle, uint32_t sub);   /* freeze on one sub-frame */
	void deleteGraphic(int handle);                 /* destructor: detaches and forgets it */
	const std::vector<GameGraphic> &graphics() const {
		return _graphics;
	}

	/* Actors (characters spawned by the room). Handles are stable indexes (>= 1). */
	int spawnActor(uint32_t objId, int entrySlot);
	void setActorPresent(int handle, bool present);
	void playActorAnim(int handle, uint32_t animId, GameActor::PlayMode mode = GameActor::kLoop);   /* restarts the animation */
	/* Starts the idle director for an actor (see GameActor). */
	void setActorRest(int handle, uint32_t anim, uint32_t frame);   /* hold `frame` of `anim` */
	void setActorIdleCycle(int handle, uint32_t waitSpec, uint32_t activeSpec, uint32_t activeAnim, uint32_t endAnim);
	void endIdleCycle(int handle);
	bool seqStart(int handle, int state, int block);
	/// Run the sequence the actor is in to its end at once, unheard: for one found as it was left, a creature lying dead.
	void seqSkip(int handle);
	/// postSeq for one actor by handle (several may share a model).
	bool postSeqActor(int handle, int state, int block, ScriptAtom *finish);
	/// Where an actor is and which way it faces (radians). False if it has no place.
	bool actorPlace(int handle, double pos[3], double *yaw) const;
	/// Turn a standing actor to face `yaw`; one that is walking faces where it goes.
	void turnActor(int h, double yaw);
	/// Put an actor somewhere, facing `yaw`.
	void placeActor(int handle, const double pos[3], double yaw);
	/// Let an actor head for a point at `speed` feet per second, straight; call again to change the point. Without walkInfo it keeps its pose.
	void approach(int handle, const double to[3], double speed, uint32_t anim = 0);   /* anim: instead of the walk */
	void stopActor(int handle);
	/// Command 0x1C: drop the walk or sequence under way, finishing whatever waits on it, and rest.
	void standActor(int handle);
	/// The strikes sequences have made since they were last taken: actor handle and the strength the animation gives the blow, -1 for the moment
	/// a spell leaves the hand.
	std::vector<std::pair<int, int> > strikes;
	/// The things in the air, put there by whoever runs the fight.
	std::vector<GameFlyer> flyers;
	/// Put an actor at another entry point.
	void moveActor(int handle, int entrySlot);
	/// Let an actor walk to an entry point, finishing `finish` when it is there. False, with nothing changed, if there is no way to show it
	/// walking (walkInfo), or nowhere to go.
	bool walkActor(int handle, int entrySlot, ScriptAtom *finish);
	/// The same to a point, where it then stays.
	bool walkActorTo(int handle, const double to[3], ScriptAtom *finish);
	/// The walk cycle of a model and the speed (feet per second) it covers ground at, supplied by the view layer; without it actors do not walk.
	std::function<bool(uint32_t objId, uint32_t *anim, double *speed)> walkInfo;
	/// The message sequence cursors (nextSeq), so that a later room can carry them on.
	std::map<std::vector<int>, int> &seqCursors() {
		return _seqCursor;
	}
	bool postSeq(uint32_t objId, int state, int block, ScriptAtom *finish);   /* script step PostCmd1B: command 0x1B, state | block << 16 */   /* start block of a controller state of the actor's class sequences */
	void setActorClass(int handle, int cls);
	void setActorPosture(int handle, int posture);   /* net message 6 (SetState): the posture is the block of the state-0 chain */
	uint32_t jitter(uint32_t spec);   /* Time_ApplyJitter: base ms +- (spec>>24)/256 of it */
	std::function<uint32_t(uint32_t animId)> animFrames;     /* frame count of an animation */
	std::function<uint32_t(uint32_t animId)> animLengthMs;   /* supplied by the view layer: duration of one pass of an animation */
	void deleteActor(int handle);
	const std::vector<GameActor> &actors() const {
		return _actors;
	}

	/* QGCharacter command 0x1A (die): the actor is removed and its body flies apart - one GameFragment per model part (partCount(objId), supplied by the view layer; 16 if not set), plus the death effect 0xC8 and sound 0xEBBF
	   reported through effectHook/soundHook at the actor's position. Returns the number of fragments. */
	int killActor(int handle);
	const std::vector<GameFragment> &fragments() const {
		return _fragments;
	}
	/* The particles (particles.h): the bursts of blood and spell flashes, what trails behind flying things, and the spells that pour them. */
	void spawnBurst(const double pos[3], const double *rgb, int count);                      /* effect 0xC8 uses count 200 */
	void spawnTrail(const double pos[3], const double vel[3], uint32_t ms, const double *rgb);   /* ms = half the frame time, as the caller passes it */
	/// The other emitters, by vtable slot (particles::emit); `frameMs` is the last frame's time where the emitter asks for it.
	void emitParticles(int slot, const double *a, const double *b = 0, const double *c = 0, int n = 0, double d = 0, double frameMs = 33);
	const particles::Pool &particles() const {
		return _particles;
	}
	/// Things that go on making particles (effects.h), stepped each frame. `tag` is the room's object for one it put up, 0 for the rest.
	void addEffect(effects::Ptr effect, uint32_t tag = 0) {
		_running.push_back(std::make_pair(tag, std::move(effect)));
	}
	void removeEffects(uint32_t tag);
	void restartEffects(uint32_t tag, double from, double high, double rate, int flags);
	void clearEffects();
	/// What those hold in place for this frame.
	const particles::Pool &heldParticles() const {
		return _held;
	}
	particles::Pool &particlePool() {
		return _particles;
	}
	particles::Random particleRandom() {
		return [this](uint32_t n) {
			return rnd(n + 1);
		};
	}
	/// Shown each burning particle every frame.
	std::function<void(const Particle &, uint32_t dt)> burnHook;
	/// Where a point of part `part` of a model is now, `offset` being in the model's own units (QGModel +0x1C): of a character, of a flyer.
	std::function<bool(int actor, int part, const double offset[3], double out[3])> actorPoint;
	std::function<bool(const GameFlyer &flyer, int part, const double offset[3], double out[3])> flyerPoint;
	std::function<int(uint32_t objId)> partCount;
	std::function<void(uint32_t id, const double pos[3])> effectHook, soundHook;

	/* QGGame slot +0x134 Say(tree, noun, verb, cond, onDone, ...) called by room code: speaks the line with key noun/verb/cond/1 of the message tree (loaded with addTree) and calls `onDone` when its time is up.
	   Returns false if the tree or key is missing (the engine reports that too; onDone is then not called). The line appears in dialog() with its voice file name. */
	bool say(int tree, int noun, int verb, int cond, std::function<void()> onDone = std::function<void()>());
	/* A click on a panorama noun (sub_4585F0): the room's handler gets it first; when it does not take it, the context tree's line (noun, verb,
	   cond 0) is spoken. `tree` is the room context tree (qgRoomContextTree), loaded with addTree; `verb` is 1 (look), 4 (act) or the noun of the
	   used item. Returns true when the room took the click or a line was spoken. */
	bool clickNoun(int tree, int noun, int verb);
	std::function<bool(int noun, int verb, ClickEvent event)> roomClickHandler;   /* returns true when the room takes the click */
	/* The arrival narration of QGGame_SetRoomContext: noun 0, verb 209 of the context tree (only some rooms have one). The engine speaks it only
	   when bit 12 of QGGame+0xB8 is set; the caller decides that. */
	bool enterRoom(int tree);
	/* Which sub-message (seq) the next Say of a key speaks: QGMessageTree_NextIndex. The key's first node holds the mode (0 = 1..n then one silent turn, 1 = 1..n looping, 2 = random)
	   and n (subCount); the cursor per key starts at 1 and lives as long as the Game (the original keeps it in the tree node). Returns 0 for a silent turn, -1 if the key does not exist.
	   With `lineCycling` off every Say speaks seq 1. */
	int nextSeq(int tree, int noun, int verb, int cond);
	bool lineCycling;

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

	/* time of day in seconds (0..86400), the double at QGGame+0xF8 that Room200 compares with 23400 and 64800; advances with the clock at timeScale game seconds per real second (the original ratio is not known) */
	double timeOfDay() const {
		return _timeOfDay;
	}
	void setTimeOfDay(double seconds);
	double timeScale;

	/* QGGame+0xAC: a word of session flags the rooms test and set directly (Room200: one bit per market NPC = "already met"; 0x800000 = override set by character command 0x45). Not saved here. */
	uint32_t sessionFlagsAC() const {
		return _flagsAC;
	}
	void setSessionFlagsAC(uint32_t mask, bool on) {
		_flagsAC = on ? (_flagsAC | mask) : (_flagsAC & ~mask);
	}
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

	/* Voice lookup supplied by the host (see roomview.h VoiceBank): duration in ms of the recorded voice file for a line, or 0 if the line has no recording; used instead of the msPerChar estimate. */
	std::function<uint32_t(const std::string &voice)> voiceDurationMs;

	/* tunables (assumptions, feet per second and ms per character) */
	double walkSpeed;
	double msPerChar;

private:
	bool say(ScriptAtom &a);
	bool queueLine(int tree, int noun, int verb, int cond, ScriptAtom *atom, std::function<void()> onDone);
	Nav _nav;
	std::map<int, QgmTree> _trees;
	std::map<uint32_t, WorldObject> _objects;
	std::vector<std::unique_ptr<Script> > _scripts;
	std::vector<DialogLine> _dialog;
	std::vector<GameFragment> _fragments;
	particles::Pool _particles, _held;
	std::vector<std::pair<uint32_t, effects::Ptr> > _running;
	uint32_t _effectsCleared = 0;
	void stepEffects(uint32_t dt);
	void stepIdle();
	void stepWalk(uint32_t dt);
	void stepSeq(uint32_t dt);
	void seqSetAnim(GameActor &a, int anim, int speed, int start);
	void seqEntries(GameActor &a, int *frame);
	uint32_t _rng;
	std::map<std::vector<int>, int> _seqCursor;
	uint32_t rnd(uint32_t n);
	void stepFragments(uint32_t dt);
	std::vector<GameActor> _actors;       /* index = handle - 1; deleted ones have objId 0 */
	std::vector<GameGraphic> _graphics;   /* index = handle - 1; deleted ones have id 0 */
	std::vector<std::string> _unhandled;
	std::map<uint32_t, uint32_t> _vars;
	struct Speaking {
		uint32_t endMs;
		ScriptAtom *atom;             /* script Say step to complete, or 0 */
		std::function<void()> onDone; /* room Say callback (QGGame_Say onDone), or empty */
	};
	std::vector<Speaking> _speaking;
	uint32_t _flags[64];
	uint32_t _clock;
	double _timeOfDay;
	uint32_t _flagsAC;
	int _inputLocks, _gameBusy;
};

#endif
