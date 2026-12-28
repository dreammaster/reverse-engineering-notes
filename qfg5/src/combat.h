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
	kDefaultDifficulty = 35,       ///< QGGame+0x100, percent: the preferences' default (QGPrefs_SetDefaults)
	kNoRoll = 10000,               ///< an attack roll that defence does not reduce
	kBareWeapon = 0x18BB4,         ///< what a monster without a weapon hits with
	// spells (the names are the game's own item names): first those with no part in fighting
	kOpen = 0x18C7C, kFetch = 0x18C7D, kTrigger = 0x18C7E, kGlide = 0x18C86, kDetectMagic = 0x18C87, kLevitate = 0x18C88,
	kJugglingLights = 0x18C8D, kSummonStaff = 0x18C8E,
	kForceBolt = 0x18C7F, kFlameDart = 0x18C80, kFrostBite = 0x18C81, kLightningBall = 0x18C82, kDazzle = 0x18C83, kCalm = 0x18C84,
	kHide = 0x18C85, kReversal = 0x18C89, kProtection = 0x18C8A, kResistance = 0x18C8B, kAura = 0x18C8C, kZap = 0x18C8F,
	kWhirlwind = 0x18C90, kAugment = 0x18C91, kBoom = 0x18C93, kFascination = 0x18C94, kThermonuclear = 0x18C95, kDragonFire = 0x18C96,
	kFirstAid = 0x18C97, kShrink = 0x18C98,
	// the paladin's abilities
	kHeal = 0x18CE0, kHonorShield = 0x18CE1, kMagicWard = 0x18CE2, kDestroyUndead = 0x18CE3, kPeace = 0x18CE4, kHolyStrength = 0x18CE6,
	kAwe = 0x18CE7,
	// potions whose effect lasts
	kPoisonCure = 0x18B0A, kFireProofing = 0x18B10,
	// kinds of blow
	kStrike = 1, kFire = 2, kElemental = 4, kPoison = 8, kWind = 0x10, kExhaust = 0x20, kMissile = 0x80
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
	double back;                   ///< how far an attack behind it reaches, feet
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
	/** Thresholds out of 256 for what it does between attacks: guard below the first, circle below the second, hold below the third, else pause. */
	int blockChance, dodgeChance, holdChance;
	uint32_t attackSpec;           ///< packed ms | jitter << 24 between attacks
	int thrown;                    ///< item id of what it throws or shoots from afar, 0 nothing
	bool searchable;               ///< there is something to find on its body
	int shrinks;                   ///< what Shrink does: 0 it is resisted, 1 it puts it to flight, 2 it shrinks it, and the next does
};

/// What a monster casts.
struct MonsterSpell {
	int spell, level;
};

struct MonsterMagic {
	int number;                    ///< the monster number
	int reversal;                  ///< above 0, the hero's bolts come back off it
	int count;
	MonsterSpell spells[3];
};

/// What a spell cast at some level carries (damage, healing or the like) and how long its effect lasts.
struct SpellStrength {
	int value, durationMs;
};

/// A paladin's ability: the story flag that says he has it and the least stamina it asks for.
struct Ability {
	int spell, flag, minStamina;
};

struct Blow {
	int kind;                      ///< 1 a strike, 0x80 a missile, 0x20 exhaustion
	int damage;
	int attack;                    ///< the roll that defence works against
	int weapon;                    ///< item id, 0 bare hands
};

/// The monster number of a character model, 0 none.
int monsterNumber(int model);
/// A room's order to a monster to stand and fight (sub_426370), by its sequence class.
void standFast(Monster &monster, int cls);
/**
 * How a character behaves in a fight (+0x2EC, set in sub_425970 by its model). kFighter trades blows (QGMonster_ThinkFight);
 * the hit-and-run kinds keep their distance and run in to strike.
 */
enum MonsterKind { kPerson = 0, kGuardian = 3, kFighter = 4, kAreaCaster = 6, kHighHitAndRun = 7, kLowHitAndRun = 8 };
int monsterKind(int model);
/// The skill that killing this character teaches the hero, 0 none.
int killSkill(int model);
/// The record of an animation class (npcSeqClass()).
const ClassData &classData(int cls);
/// A weapon's or armour's attack bonus and power; 0 and 0 if it is not in the table.
void weaponData(int item, int *bonus, int *power);

/// A spell's record, NULL if it is not a spell.
const SpellData *spellData(int spell);
/// QGHeroChar_SpellStrength (sub_4C4B90).
SpellStrength spellStrength(int spell, int level, int difficulty, const Random &random);
/// The blow of an attack spell of that strength.
Blow spellBlow(int spell, int value);
/// Spells that need nobody to be picked: they reach everyone around.
bool isAreaSpell(int spell);
/// Spells cast on the caster himself.
bool isSelfSpell(int spell);
/// Levitate and Juggling Lights: cast at a thing they are the room's business, cast at nothing they work on the hero.
bool isBodySpell(int spell);
/// A spell that does nothing by itself: it is for the room to say what comes of casting it at something.
bool isUtilitySpell(int spell);
/// What a creature's immunities leave of a spell's blow.
int resistSpell(int model, const Blow &blow);
/// Resistance works against these.
bool resistanceCovers(int spell);
/// What a model casts, NULL nothing.
const MonsterMagic *monsterMagic(int model);
/// A paladin's ability, NULL if `spell` is none.
const Ability *ability(int spell);
/// The stamina an ability takes (sub_4C48F0), -1 if there is not enough.
int abilityCost(int spell, int stamina, int missingHealth, int honor);
/// What the ability then does: the healing, the damage, and how long it lasts.
SpellStrength abilityStrength(int spell, int cost, int stamina, int honor);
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
