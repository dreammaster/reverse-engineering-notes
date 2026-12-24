/*
 * The rules of combat, ported from QfG5.exe: what a monster is made of (sub_429C30), what a weapon adds, how a blow is built (sub_4C1F50) and
 * what is left of it when it lands (sub_4C2190). No state and no engine here; see docs/combat.md, and roomcombat.cpp for the fights themselves.
 */
#ifndef QFG5_COMBAT_H
#define QFG5_COMBAT_H

#include <functional>
#include <stdint.h>

namespace combat {

enum {
	kDefaultDifficulty = 50,       ///< QGGame+0x100, percent. ASSUMPTION: the setting's default was not traced
	kNoRoll = 10000,               ///< an attack roll that defence does not reduce
	kBareWeapon = 0x18BB4,         ///< what a monster without a weapon hits with
	// the spells that can be cast here (names by matching the manual's descriptions to their cost and damage: inferred)
	kForceBolt = 0x18C7F, kFlameDart = 0x18C80, kLightningBall = 0x18C82, kProtection = 0x18C8A,
	// kinds of blow
	kStrike = 1, kFire = 2, kElemental = 4, kMissile = 0x80
};

/// Random(n) of the engine: 0..n-1.
typedef std::function<uint32_t(uint32_t)> Random;

struct WeaponData {
	int item, bonus, power;
};

/// The animation class's record: how big it is, how far it reaches, how fast it goes and how many attacks it has.
struct ClassData {
	double radius, reach;          ///< feet
	double run, walk;              ///< feet per millisecond
	int attacks, guardAttacks, hitVariants;
	int skilled;                   ///< guards and dodges like a swordsman
};

struct SpellData {
	int spell, cost;
	int factor;                    ///< divides the level into damage, or multiplies it into milliseconds
	int mageLevel;                 ///< what a new mage knows it at, 0 not at all
};

/// The statistics combat uses; stats by the hero's numbers (0 Strength, 1 Intelligence, 2 Agility, 3 Vitality, 4 Luck, 6 Offense, 7 Defense).
struct Stats {
	int value[16];
};

struct Monster {
	int number;                    ///< 0: not a monster
	int side;                      ///< the record's first word: 1 for the townsfolk and arena fighters
	Stats stats;
	int health;                    ///< the limit
	int armour;                    ///< taken from half of every blow
	int weapon;                    ///< item id
	int blockChance, dodgeChance;  ///< out of 255 at each choice between attacks, the second including the first
	uint32_t attackSpec;           ///< packed ms | jitter << 24 between attacks
};

struct Blow {
	int kind;                      ///< 1 a strike, 0x80 a missile, 0x20 exhaustion
	int damage;
	int attack;                    ///< the roll that defence works against
	int weapon;                    ///< item id, 0 bare hands
};

/// The monster number of a character model, 0 none.
int monsterNumber(int model);
/// The skill that killing this character teaches the hero, 0 none.
int killSkill(int model);
/// The record of an animation class (npcSeqClass()).
const ClassData &classData(int cls);
/// A weapon's or armour's attack bonus and power; 0 and 0 if it is not in the table.
void weaponData(int item, int *bonus, int *power);

/// A spell's record, NULL if it is not a spell.
const SpellData *spellData(int spell);
/// A blow of one of the attack spells cast at `level`; its damage is 0 for any other spell.
Blow spellBlow(int spell, int level, const Random &random);
/// What a creature's immunities leave of a spell's blow.
int resistSpell(int model, const Blow &blow);
/// The monster a model makes, of animation class `cls`. `dodges`: it can step aside. `thiefHero`: a thief meets weaker monsters.
Monster makeMonster(int model, int cls, int difficulty, bool dodges, bool thiefHero);

/// A blow from `by` with `weapon`, `strength` being what the animation's strike carries.
Blow makeBlow(const Stats &by, int weapon, int strength, int kind);
/// A monster's strength as the difficulty scales it.
int scaledStrength(int strength, int difficulty);
/// Some creatures are only hurt by certain weapons.
bool canBeHurtBy(int model, int weapon);
/// What a blow does to `by`. `armour` is taken off first (half of it, an eighth for a missile); `guarded` quarters what is left.
int receiveBlow(const Stats &by, const Blow &blow, int armour, bool guarded, const Random &random);
/// A time in the engine's packed form (ms | jitter << 24).
uint32_t jitterTime(uint32_t spec, const Random &random);

} // namespace combat

#endif
