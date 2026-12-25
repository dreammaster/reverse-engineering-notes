#ifndef ULTIMA6_ULTIMA6_CREATURES_H
#define ULTIMA6_ULTIMA6_CREATURES_H

#include <functional>
#include "engine/random.h"
#include "ultima6/actors.h"
#include "ultima6/combat.h"
#include "ultima6/movement.h"
#include "ultima6/text_window.h"
#include "ultima6/world.h"

#include <vector>

namespace Ultima6 {
namespace Ultima6 {

/**
 * The monsters and animals of the world. They are hatched from eggs (objects of type 335 whose contents are the creatures to
 * make): when the party comes within 20 squares of an egg that is not yet active it becomes active and, if the hour suits its
 * quality (below 10 always, 10-19 daytime, 20-29 night, 30 and up always) and a random 1-100 is within its quantity (or the
 * quantity is 100), creates 1 to n creatures of each kind it holds, as temporary actors with numbers from 0xE0 up. An egg
 * becomes inactive again when the party is 20 or more squares away. Creatures that are evil or chaotic hunt the party:
 * they walk towards the nearest member and fight it when next to it; the others wander. Temporary actors far from the party
 * disappear.
 */
class Creatures {
public:
	enum { FIRST_TEMP_ACTOR = 0xE0, EGG = 335, SPAWN_RANGE = 20, HUNT_RANGE = 12, DESPAWN_RANGE = 40, FIRST_CREATURE = 342 };

	Creatures(World &world, const Movement &movement, ActorManager &actors, Combat &combat, BorlandRandom &rng, TextWindow &scroll)
		: _world(world), _movement(movement), _actors(actors), _combat(combat), _rng(rng), _scroll(scroll) {
	}

	/** The party has been put somewhere else at once (sub_18668): the cache is made again and the eggs near it are looked at too. */
	void arrived(int px, int py, int pz, int hour);
	int struck = 0; // byte_404C1 of Ultima VI: the hour that has just come (1 to 12) and that the bell ringer has yet to ring
	int tolls = 0;  // byte_4010D: the strokes of the bell still to come
	/** Checks the eggs around the party (call after the party moved). */
	void checkEggs(int px, int py, int pz, int hour);
	void noteCache(int px, int py, int pz) { _cacheX = (px - 16) & 0x3F8; _cacheY = (py - 16) & 0x3F8; _cacheZ = pz; } // a loaded game's map cache: its eggs are not looked at until it is made again
	/** The disappearing of far creatures. */
	void despawn(int px, int py, int pz);
	/** One action of a creature the turn scheduler picked. */
	void act(int actor, int px, int py, int pz);
	/** A slime that has been hurt and lives divides. */
	void divide(int actor);
	/** sub_2A4B6: where the two sides stand, worked out once at the start of every round of turns. */
	void formation(int px, int py, int pz);

	/** The person who walked up to the party to speak to it (worktypes 0x96, 0x97), or -1; asking clears it. */
	int takeTalkRequest() {
		int r = _talkRequest;
		_talkRequest = -1;
		return r;
	}

	/** sub_29C22: a person asks to speak to the party (asked for with takeTalkRequest). */
	void requestTalk(int actor) {
		_talkRequest = actor;
	}
	/** sub_1B69D / sub_2C491: whom the actor goes for (-1 if nobody). */
	int targetFor(int actor) {
		return pickTarget(actor, false);
	}
	/** wt_work (sub_29508): one turn in eight a step towards the place of its schedule, else 5 moves passed. */
	void workTurn(int actor) {
		work(actor);
	}

	void attackForTest(int actor, int target, int weaponObj) { // perform_attack as the turns call it, for the tests
		performAttack(actor, target, weaponObj);
	}
	int count() const; // living temporary actors
	/** For the tests that run the original beside the engine: what each try of an egg's thing at a square about the egg found (whether the thing may stand there), in order. */
	std::vector<int> *placeLog = nullptr;
	/** The looking at one egg of Ultima VI with the party at (px, py), for the tests that run the original beside the engine. */
	void hatchForTest(int egg, int hour, int px, int py) {
		_eggPx = px;
		_eggPy = py;
		_heardThisRound = false; // (a round of its own)
		hatch(egg, hour);
	}

	/** The worktypes of Martian Dreams that its own code acts on (actor_worktype_act, sub_29CE2): called first, true when it did the turn. */
	std::function<bool(int)> ownTurn;
	/** perform_attack for the spell charges (0x150) and spellbooks (0x39) held in the hands: casts spell `spell` of `caster` on `target` (at tx, ty); true when it worked. Set by the game. */
	std::function<bool(int, int, int, int, int)> castCharge;
	/** Martian Dreams: whether the party is in a dream (no "You hear something" there). */
	std::function<bool()> dreaming;
	int spawn(int type, int worktype, int x, int y, int z, bool exact = false);
	/**
	 * sub_363E9 (after the actor itself is made): a creature of Ultima VI gets the numbers of its kind (each one by sub_35FD8: 1 to the half less or more), its side, its level, its magic
	 * and 100 experience, the pieces of the big ones, and what it carries (sub_3600E). `typeWord` has 0x8000 set for the egg's things marked 0x40.
	 */
	void makeU6Creature(int actor, int typeWord);
	int makeCreatureAt(int typeWord, int x, int y, int z); // sub_363E9 whole: an actor of the temporary ones, exactly on the square
	/** One step of an actor towards a square (sub_29317); true if it moved. */
	bool walkTo(int actor, int x, int y) {
		return stepToward(actor, x, y);
	}
	bool ambush(int px, int py, int pz);
	/** The party's place for the steps that follow (the turns set it themselves). */
	void setPartyPlace(int px, int py) {
		_turnPx = px;
		_turnPy = py;
	}
	/** byte_40512: the party is in combat mode (set by the game). */
	std::function<bool()> combatMode;
	/** sub_29301: one step in a direction (0 north .. 7 north-west); true if it moved. */
	bool step(int actor, int dir) {
		return stepDir(actor, dir);
	}
	bool lineOfFire(int actor, int tx, int ty, int range) const;

private:
	bool stepDir(int actor, int dir);
	/** perform_attack (2D13D) as the turns of the fighters call it: `weaponObj` is what sub_2DC33 chose (-1 for the bare hands). Returns at once, silently, when the shot cannot be made. */
	void performAttack(int actor, int target, int weaponObj);
	int pickWeapon(int actor, int target) { // sub_2DC33 (Ultima VI only; the spin-offs fight with the best weapon of the attack itself)
		return _world.game == GameId::Ultima6 ? _combat.chooseWeapon(actor, target) : -1;
	}
	int weaponReach(int actor, int weaponObj) { // weapon_range of what was chosen
		return Combat::rangeOf(_world.game == GameId::Ultima6 ? _combat.typeOfWeapon(actor, weaponObj) : _combat.weaponType(actor));
	}
	bool vineGrow(int actor, int dir);
	bool stepDiag(int actor, int vertical, int horizontal);
	bool stepToward(int actor, int tx, int ty);
	int pickTarget(int actor, bool strongest = false);
	void turn(int actor, int px, int py);
	void turnInner(int actor, int px, int py);
	void assault(int actor, int px, int py);
	void berserk(int actor, int px, int py);
	void wander(int actor, int px, int py);
	void work(int actor);
	int workApproach(int actor);
	void wake(int actor);
	void combatFront(int actor, int px, int py);
	void combatRear(int actor, int px, int py);
	void combatFlank(int actor, int px, int py);
	bool formationWalk(int actor, int px, int py);
	int actorAt(int x, int y) const;
	bool validTarget(int actor, int target) const;
	void scan();
	void hatch(int egg, int hour);
	void hatchU6(int egg, int hour);                           // egg_used_up (sub_366B0)
	bool placeNear(int object, bool avoidParty, bool isActor); // sub_2B2CC
	int rollR(int lo, int hi) {
		return lo + (int)(_rng.next() % (unsigned)(hi - lo + 1));
	}
	int randomiseStat(int v); // sub_35FD8
	/** sub_1A968: a thing made in what an actor (or a container object) holds, the bits of status as written (0x20 added); returns its object index. */
	int giveThing(int owner, bool ownerIsActor, int quantityWord, int status, int typeWord);
	/** sub_1A867: a thing made on a square. */
	int makeThingOn(int x, int y, int z, int quantityWord, int status, int typeWord);
	void creatureLoot(int actor, int cls, const std::vector<uint8_t> &lists); // sub_3600E

	World &_world;
	const Movement &_movement;
	ActorManager &_actors;
	Combat &_combat;
	BorlandRandom &_rng;
	TextWindow &_scroll;
	/** word_4C435..4C44B: the sides' centres and the actors at the ends of the lines */
	struct Formation {
		int partyX = 0, partyY = 0, enemyX = 0, enemyY = 0;
		int partyFront = 0, partyRight = 0, partyLeft = 0;
		int enemyRight = -1, enemyLeft = -1, lead = -1;
		int enemies = 0;
	} _f;
	int _winX = 0, _winY = 0, _fz = 0; // terrain_cache_x/y and the party's level
	int _talkRequest = -1;
	int _turnPx = 0, _turnPy = 0; // the party's place during a turn
	int _eggPx = 0, _eggPy = 0; // where the party stood when the eggs were looked at
	bool _revealed = true; // word_3F1B8 (dw 1 to begin with)
	bool _heardThisRound = false; // word_3F006: a hostile thing has already hatched in this round (reset by `formation`)
	bool _shuffle = false;             // word_3F002: party members may share a square while the line forms
	std::vector<int> _eggs;
	std::vector<bool> _active;
	bool _scanned = false;
	int _cacheX = -1, _cacheY = -1, _cacheZ = -1; // the origin of the map cache the eggs were last looked at for (word_3DE2A, word_3DE2C, word_3DE2E)
	void checkEggsU6(int px, int py, int pz, int hour);
	bool _arrival = false; // word_400F0: the party has just been put somewhere (the eggs near it hatch too)
	void unloadDistant(int px, int py, int pz);
};

} // namespace Ultima6
} // namespace Ultima6

#endif
