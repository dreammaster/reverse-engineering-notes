#ifndef ULTIMA6_ULTIMA6_COMBAT_H
#define ULTIMA6_ULTIMA6_COMBAT_H

#include "engine/random.h"
#include "ultima6/text_window.h"
#include "ultima6/world.h"

#include <functional>
#include <string>

namespace Ultima6 {
namespace Ultima6 {

struct CreatureStats {
	int type, str, dex, intel, hp, dmg, align, flags, exp;

	enum Flag { // bits of `flags`: the original's flag number minus 7
		CAN_TALK = 1 << 0,
		BLEEDS = 1 << 1,
		FADES_AWAY = 1 << 2,
		LIVES_IN_WATER = 1 << 5,
		POISONOUS = 1 << 8,
		STRENGTH_BASED = 1 << 9,
		UNDEAD = 1 << 13
	};
	enum Alignment { GOOD, NEUTRAL, EVIL, CHAOTIC };
};

/**
 * Hand-to-hand fighting by the rules of the original's creature, weapon and armour tables (see combat_tables.inc):
 * a hit is decided by the attacker's strength (for clubs, maces and hammers and strength based creatures) or dexterity against the
 * defender's dexterity, the damage is a random 1..weapon damage (a creature's own damage when unarmed) less a random
 * 1..armour class of what the defender wears, and what is left comes off the hit points. Kills of evil creatures earn
 * experience. Ranged weapons, spells and the creatures' own turns are not done yet.
 */
class Combat {
public:
	Combat(World &world, BorlandRandom &rng, TextWindow &scroll) : _world(world), _rng(rng), _scroll(scroll) {
	}

	/** Called for an actor that has been hurt and lives (the slime divides). */
	std::function<void(int)> onHurt;
	/** Called for a sound effect (sub_36E85) the fight makes: the effect number and its parameter. */
	std::function<void(int, int)> onSfx;
	/** Called when a blow is struck with a weapon that is not a missile (perform_attack 2D63A), with the one it is struck at. */
	std::function<void(int)> onSwing;
	/** Ultima VI: missiles of shape `tile` fly on level z from (x, y) towards the squares given, as far as `reach` lets each (fly_missile); `flags` are FLIGHT_*. */
	std::function<void(int x, int y)> onBurst; // Martian Dreams: what explodes as it dies, at its square
	std::function<void(int x, int y)> onVanish; // a creature of the class flag 0x1000 that has died and is gone, at its square
	std::function<void(int tile, int flags, int z, int x, int y, const std::vector<std::pair<int, int>> &goals, int reach)> onFly;
	/** Savage Empire: a lit grenade or device goes off at (x, y) (explode_grenade, explode_device; the flag says device). */
	std::function<void(int, int, bool)> onExplode;
	/** Savage Empire: a thing (an object index) is struck for so much (sub_2A99B on a thing: trees, webs ...). */
	std::function<void(int, int)> onHurtThing;
	/** Savage Empire: a lit torch sets the web at (x, y) afire. */
	std::function<void(int, int)> onBurn;
	/** Called once an actor has died (the dream scenes of Martian Dreams count the deaths, sub_19300). */
	std::function<bool(int, int)> beforeHurt; // (attacker, defender): true when the blow is taken by the game (a person the story keeps alive)
	std::function<bool(int, int)> onShipHit; // (defender, damage): the blow at the leader's body when the party is aboard a ship; true when the ship took it (its hit points, its sinking)
	std::function<void(int)> onDying; // called as an actor is about to die (its body is still as it was)
	std::function<void(int)> onDeath;

	/** The death routine (sub_19300) for an actor the game kills outright. */
	void kill(int actor) {
		die(actor);
	}
	static const CreatureStats *stats(int type);
	static int weaponDamageOf(int type); // -1 if the object type is no weapon
	static int armourOf(int type);
	/** fire_missile: the tile that flies for a shot with `weapon`, 0 for nothing to see. */
	int missileShape(int attacker, int weapon, int weaponObj) const;
	/** sub_2AFFB: the distance between two squares that are dx and dy apart (a table; 8 and over for squares that are far). */
	static int distance(int dx, int dy);
	/** Martian Dreams' weapons that spend ammunition (sub_1ADCA): the type of the ammunition, 0 for the others. */
	static int mdAmmo(int weapon);
	/** Savage Empire's weapons that spend ammunition (sub_2B9E7): the type of the ammunition (0 for the others). */
	static int seAmmo(int weapon);
	/** The object word (type and frame << 10) a Savage Empire creature lies as, dead or asleep (ds:0EA3); -1 for none. */
	static int seBodyWord(int type);
	static int rangeOf(int type); // 1 for the weapons that are not in the range table

	/** byte_404B9 (the storm cloak is worn): no spell charge or spellbook is used in a fight. Set by the game. */
	std::function<bool()> noMagic; // byte_404B9 (Ultima VI): no magic at this time
	const int *timeStop = nullptr; // minutes of Time Stop left (byte_404BA)
	/**
	 * sub_2DC33 (Ultima VI): the weapon `attacker` fights `target` with, as an object index (-1 for its bare hands): of the things in its hands a spell charge (0x150) or spellbook (0x39) is
	 * chosen one time in four (when magic works and a number from 0 to its spell is below 16), else the one that does most damage (over none) among those that reach as far as the target is.
	 * `target` -1 only uses up the random numbers the same way.
	 */
	int chooseWeapon(int attacker, int target);
	/** The type of what chooseWeapon found: the object's, or the attacker's own when -1. */
	int typeOfWeapon(int attacker, int weaponObj) const;
	/** The weapon an actor fights with: the best readied weapon's type, or its own type when unarmed. */
	int weaponType(int actor) const;
	/** sub_1B4BF: the readied weapon that does most of those that reach `distance` squares; the actor's own kind when none does. */
	int weaponType(int actor, int distance) const;
	int armourClass(int actor) const;
	std::string nameOf(int actor) const;
	int adjustedStrength(int actor) const;
	int adjustedDexterity(int actor) const;
	/** sub_2B448: the intelligence, less 3 (at least 1) when cursed. */
	int adjustedIntelligence(int actor) const;
	/** sub_2B472: whether `target` resists a spell of `caster` (the roll 1-30 is below the target's half intelligence + 15 - the caster's). */
	bool resists(int target, int caster);

	/** Takes `damage` hit points off the defender (spells and traps too): prints how badly it is hurt, kills it and rewards the attacker. */
	bool applyDamage(int attacker, int defender, int damage);
	int randomBetween(int lo, int hi) {
		return roll(lo, hi);
	}
	/** One attack; prints what happened. True if the defender died. */
	bool attack(int attacker, int defender);
	/** The same with a chosen weapon type (the attacker's own type for bare hands, the ship for cannons). */
	/** With `defender` -1 the shot goes at the square (atX, atY), where nobody is (fire_missile): the ammunition is spent, a thrown thing lands there, whoever is in the way can be struck. */
	bool attackWith(int attacker, int defender, int weapon, bool commanded = false, int weaponObj = -1, int atX = 0, int atY = 0);
	/** Is a blow with `weapon` at a square dx and dy away one that flies? */
	static bool flies(int weapon, int dx, int dy);
	/** Savage Empire's attack_with_weapon (sub_2B47D) and the flight of sub_29B5A: `weapon` (a type; the attacker's own for bare hands) at the square (tx, ty): 2 out of range, 3 not possible, else 0. `aimed` is the actor a fighter has chosen (target_object); -1 takes what stands there. */
	int seAttack(int attacker, int weapon, int tx, int ty, bool commanded, int aimed = -1);
	int seTargetObject(int attacker, int x, int y, int &victim) const; // sub_28E5B: the living actor on a square, else the topmost thing (its object index); -1 for none
	/** sub_2CD10: a blow of `damage` (the most it can do: a number from 1 to it is rolled; -1 for 1) at a target by an attacker, with what comes of it. */
	bool strike(int attacker, int target, int damage, bool commanded);
	/** sub_2B827: whether `target` can be attacked by `actor` (visible, free, the same level). */
	bool validTarget(int actor, int target) const;
	/** sub_2B8E1: the actor on a square that `attacker` may attack, or -1. */
	int targetAt(int attacker, int x, int y) const;
	/** perform_attack: whether the blow is a missile (not next to the target, or a throwing or shooting weapon). */
	bool isMissile(int attacker, int defender, int weapon) const;
	/** sub_2BA3E: the actor next to `attacker` that remembers striking it and so stops its missiles, or -1. */
	int interferer(int attacker, bool timeStopped) const;
	/** sub_26D19: an actor dragged under (movement flag 0x10) struggles when its turn comes. True when it is still held (its turn is lost). */
	bool dragStruggle(int actor);
	/** sub_2CAFE: a person yells for help: karma falls by 5, the guards come and the others nearby fight or run. */
	void alertTownspeople();

	/** sub_2A6AD (Savage Empire's kill_actor) and the like: the actor dies, whatever may protect it from blows. */
	void die(int actor);

	/** wake_sleeper (2C20F) then status 4 and body_for_dead (2B5A4): the actor falls asleep and lies down (Ultima VI / Martian Dreams; Savage Empire's sleepers are its own). */
	void fallAsleep(int actor) {
		wakeSleeper(actor);
		_world.actors.status[actor] |= 0x04;
		lieDown(actor);
	}
	void wakeSleeper(int actor); // wake_sleeper (2C20F)
	void lieDown(int actor);     // body_for_dead (2B5A4) for someone alive

	/** react_to_attack (sub_2CC0E): what a person on no side does when hurt by `attacker` (Ultima VI). */
	void reactToAttack(int attacker, int target, int damage);
	/** sub_2AF13 / sub_1A0E5: whether a blow of `weapon` by `attacker` hits `defender`. */
	bool hitCheck(int attacker, int defender, int weapon);

private:
	bool seLostAt(int z, int x, int y) const;                          // sub_2F4CD: a thing that lands there is lost (water, a pit, an empty square of a hole)
	void dieInner(int actor);
	int roll(int lo, int hi) {
		return lo + _rng.next() % (hi - lo + 1);
	}

	World &_world;
	BorlandRandom &_rng;
	TextWindow &_scroll;
};

} // namespace Ultima6
} // namespace Ultima6

#endif
