/*
 * The rules of combat. See combat.h.
 */
#include "combat.h"
#include <algorithm>
#include <iterator>
#include <string.h>

namespace combat {
namespace {

struct KillSkill {
	int model, skill;
};

#include "combat_data.inc"

enum {
	kStrength = 0, kIntelligence = 1, kAgility = 2, kVitality = 3, kLuck = 4, kOffense = 6, kDefense = 7,
	// words of a monster's record
	kRecSide = 0, kRecHealth = 1, kRecIntelligence = 2, kRecAgility = 3, kRecVitality = 4, kRecCaution = 5, kRecOffense = 8, kRecDefense = 9,
	kRecArmour = 10, kRecShrink = 12, kRecWeapon = 13, kRecThrown = 15, kRecSearchable = 16
};

/// Creatures that only enchanted steel touches (the weapons that do are generated: kWardBreakers).
const int kWarded[] = {67, 77, 83, 84, 85};

/// g_milestoneTable's abilities (0x510468): the flag and the least stamina.
const Ability kAbilities[] = {
	{kHeal, 0x146, 10}, {kHonorShield, 0x148, 65}, {kMagicWard, 0x149, 10}, {kDestroyUndead, 0x144, 15}, {kPeace, 0x14A, 20},
	{kHolyStrength, 0x147, 10}, {kAwe, 0x143, 100}
};

} // namespace

int monsterNumber(int model) {
	return model >= 0 && model < (int)(sizeof kMonsterOf) ? kMonsterOf[model] : 0;
}

int monsterKind(int model) {
	switch (model) {
	case 69:
		return kGuardian;
	case 81:
	case 82:
		return kHighHitAndRun;
	case 95:
	case 96:
	case 114:
		return kLowHitAndRun;
	case 100:
		return kAreaCaster;
	default:
		return model < 30 ? kPerson : kFighter;
	}
}

int killSkill(int model) {
	for (const KillSkill &k : kKillSkills)
		if (k.model == model)
			return k.skill;
	return 0;
}

const ClassData &classData(int cls) {
	static const ClassData none = {0, 0, 0, 0, 0, 0, 0, 0};
	return cls >= 0 && cls < (int)(sizeof kCombatClasses / sizeof kCombatClasses[0]) ? kCombatClasses[cls] : none;
}

void weaponData(int item, int *bonus, int *power) {
	*bonus = *power = 0;
	for (const WeaponData &w : kWeapons)
		if (w.item == item) {
			*bonus = w.bonus;
			*power = w.power;
		}
}

const SpellData *spellData(int spell) {
	for (const SpellData &d : kSpells)
		if (d.spell == spell)
			return &d;
	return nullptr;
}

/* sub_4C4B90: the attack spells' strength is the level over the spell's factor, and up to 19 more. ASSUMPTION: which kind of blow each is. */
SpellStrength spellStrength(int spell, int level, int difficulty, const Random &random) {
	const SpellData *d = spellData(spell);
	// (sic) the creatures' own spells have no record there: the original takes the first one's factor, 50
	const int factor = d && d->factor ? d->factor : 50;
	SpellStrength s = {0, 1000};
	switch (spell) {
	case kForceBolt:
	case kFlameDart:
	case kLightningBall:
	case 0x18CDF:
	case 0x18D4A:
		s.value = level / factor + (int)random(20);
		break;
	case kFrostBite:
		s.durationMs = (level + 100) * 10;
		s.value = ((int)random(100) + level) * 100 / factor;
		break;
	case kAugment:
		s.durationMs = level * 100;
		s.value = level / 10 + (int)random(20);
		break;
	case kZap:
		s.value = level / 10 + (int)random(20);
		break;
	case kWhirlwind:
	case 0x18D4B:
		s.durationMs = level * 20;
		s.value = level * s.durationMs / factor / 1000 + (int)random(20);
		break;
	case 0x18D47:
		s.durationMs = level * 10;
		s.value = 30 * (difficulty + 50);
		break;
	case 0x18D44:
	case 0x18D45:
	case 0x18D46:
	case 0x18D4C:
	case 0x18D4D:
	case 0x18D4E:
		s.durationMs = level * 10;
		s.value = ((int)random(100) + level) * (difficulty + 125) / factor;
		break;
	case kFirstAid:
		s.durationMs = 2000;
		s.value = level / factor;
		break;
	case kDragonFire:
	case 0x18D48:
		s.durationMs = s.value = 5000;
		break;
	case kThermonuclear:
		s.value = 20000;
		break;
	case 0x18C88:       // Levitate
	case kShrink:
		s.durationMs = 1000000;
		break;
	default:
		s.durationMs = factor * level;
		if (spell == kBoom)
			s.value = level / 5 + (int)random(20);
		break;
	}
	return s;
}

Blow spellBlow(int spell, int value) {
	const int kind = spell == 0x18D47 || spell == 0x18D4E ? kFire : kElemental;
	const Blow b = {kind, value, kNoRoll, spell};
	return b;
}

bool isAreaSpell(int spell) {
	// dword_510288, and Boom, which takes everyone close by
	return spell == kFrostBite || spell == kDazzle || spell == kFascination || spell == kThermonuclear || spell == kDragonFire ||
	       spell == kPeace || spell == kAwe || spell == kBoom;
}

bool isUtilitySpell(int spell) {
	return spell == kOpen || spell == kFetch || spell == kTrigger || spell == kGlide || spell == kDetectMagic || spell == kLevitate ||
	       spell == kJugglingLights || spell == kSummonStaff;
}

bool isBodySpell(int spell) {
	return spell == kLevitate || spell == kJugglingLights;
}

bool isSelfSpell(int spell) {
	switch (spell) {
	case kHide:
	case kReversal:
	case kProtection:
	case kResistance:
	case kAura:
	case kZap:
	case kAugment:
	case kFirstAid:
	case kHeal:
	case kHonorShield:
	case kMagicWard:
	case kHolyStrength:
		return true;
	default:
		return false;
	}
}

/* The second half of sub_4C2190, for the kinds that are neither a strike nor a missile. */
int resistSpell(int model, const Blow &blow) {
	const bool fire = blow.kind == kFire || blow.weapon == kFlameDart || blow.weapon == 0x18D4E || blow.weapon == kDragonFire;
	switch (model) {
	case 67:
	case 77:
		return 0;
	case 81:
		return blow.weapon == 0x18D4A ? 0 : blow.damage;
	case 100:
		if (fire)
			return 0;
		return blow.weapon == kFrostBite ? blow.damage : blow.damage / 2;
	case 114:
		return fire ? 0 : blow.damage;
	default:
		return blow.damage;
	}
}

bool resistanceCovers(int spell) {
	return spell == kFlameDart || spell == kFrostBite || spell == kLightningBall || spell == kWhirlwind || spell == kThermonuclear ||
	       spell == kDragonFire || spell == 0x18CDF || (spell >= 0x18D44 && spell <= 0x18D48);
}

const MonsterMagic *monsterMagic(int model) {
	const int number = monsterNumber(model);
	for (const MonsterMagic &m : kMonsterMagic)
		if (number && m.number == number)
			return &m;
	return nullptr;
}

const Ability *ability(int spell) {
	for (const Ability &a : kAbilities)
		if (a.spell == spell)
			return &a;
	return nullptr;
}

int abilityCost(int spell, int stamina, int missingHealth, int honor) {
	const Ability *a = ability(spell);
	if (!a || stamina < a->minStamina)
		return -1;
	switch (spell) {
	case kHeal:             // half of what is missing, as far as the stamina goes
		return std::max(0, std::min(missingHealth / 2, stamina));
	case kHonorShield:
		return stamina >= honor / 10 ? honor / 10 : -1;
	case kDestroyUndead:
		return std::min(a->minStamina, stamina / 2);
	case kHolyStrength:
		return stamina / 10;
	default:
		return a->minStamina;
	}
}

SpellStrength abilityStrength(int spell, int cost, int stamina, int honor) {
	SpellStrength s = {0, 250 * honor};
	switch (spell) {
	case kHeal:
		s.value = 2 * cost;
		break;
	case kHonorShield:
		s.value = 4 * cost;
		break;
	case kDestroyUndead:
		s.value = 15 * cost;
		break;
	case kPeace:
		s.durationMs = 50 * honor;
		break;
	case kHolyStrength:
		s.value = 20 * stamina;
		break;
	default:                // Magic Ward and Awe
		s.durationMs = 150 * honor;
		break;
	}
	return s;
}

Monster makeMonster(int model, int cls, int difficulty, bool dodges, bool thiefHero) {
	Monster m;
	memset(&m, 0, sizeof m);
	m.number = monsterNumber(model);
	if (!m.number)
		return m;
	const int *r = kMonsterRecords[m.number];
	const int scale = difficulty + 40 - (thiefHero ? 20 : 0);
	m.side = r[kRecSide];
	m.stats.value[kStrength] = r[kRecHealth] * (scale + 75) >> 7;
	m.stats.value[kVitality] = scale * r[kRecVitality] >> 6;
	m.stats.value[kIntelligence] = r[kRecIntelligence];
	m.stats.value[kAgility] = r[kRecAgility];
	m.stats.value[kLuck] = 200;
	m.stats.value[kOffense] = r[kRecOffense];
	m.stats.value[kDefense] = r[kRecDefense];
	m.health = (m.stats.value[kStrength] + 2 * m.stats.value[kVitality]) / 3;
	const int d = difficulty >= 50 ? difficulty / 2 + 25 : difficulty;
	m.armour = (d + 20) * r[kRecArmour] >> 6;
	m.weapon = r[kRecWeapon] ? r[kRecWeapon] : (int)kBareWeapon;
	m.thrown = r[kRecThrown];
	m.searchable = r[kRecSearchable] != 0;
	m.shrinks = r[kRecShrink];
	const int skill = r[kRecIntelligence] + 2 * r[kRecAgility], caution = r[kRecCaution];
	// the choices and the pace (sub_429C30): swordsmen by their wits, the others mostly by whether they can get out of the way
	if (classData(cls).skilled) {
		m.blockChance = r[kRecIntelligence] / 4 - caution / 4 + 40;
		m.dodgeChance = skill / 8 / 8 + m.blockChance + 10;
		m.holdChance = std::min(250, m.dodgeChance + skill / 8);
		m.attackSpec = 0x80000000u | (uint32_t)std::max(300, 2100 - 4 * caution);
	} else if (dodges) {
		m.dodgeChance = skill / 16;
		m.holdChance = 2 * m.dodgeChance + 60 - caution / 4;
		m.attackSpec = 0x80000000u | (uint32_t)std::max(300, 1600 - 4 * caution);
	} else {
		m.holdChance = model == 100 ? 0 : 100;
		m.attackSpec = model == 100 ? 0x55000578 : 0x660004B0;
	}
	return m;
}

/* QGMonster_SetupStats with +0x530 set (QGCharacter_StandFast): a swordsman guards more often than not and does nothing else between attacks; the others only wait. */
void standFast(Monster &m, int cls) {
	m.blockChance = classData(cls).skilled ? 160 : 0;
	m.dodgeChance = 0;
	m.holdChance = 0;
	m.attackSpec = 0x660004B0;
}

Blow makeBlow(const Stats &by, int weapon, int strength, int kind) {
	int bonus, power;
	weaponData(weapon, &bonus, &power);
	Blow b;
	b.kind = kind;
	b.weapon = weapon;
	b.attack = by.value[kOffense] + (by.value[kIntelligence] + 2 * by.value[kStrength] + 4 * by.value[kAgility]) / 7;
	b.damage = strength + power + by.value[kStrength] / 30;
	return b;
}

int scaledStrength(int strength, int difficulty) {
	return strength ? (difficulty + 100) * strength >> 7 : 0;
}

bool canBeHurtBy(int model, int weapon) {
	if (std::find(std::begin(kWarded), std::end(kWarded), model) == std::end(kWarded))
		return true;
	return std::find(std::begin(kWardBreakers), std::end(kWardBreakers), weapon) != std::end(kWardBreakers);
}

int receiveBlow(const Stats &by, const Blow &blow, int armour, bool guarded, const Random &random) {
	int damage = blow.damage;
	if (damage <= 0)
		return 0;
	if (armour) {
		damage -= blow.kind == 0x80 ? (armour >> 1) >> 2 : armour >> 1;
		damage = std::max(1, damage);
	}
	if (blow.attack < kNoRoll) {
		const int defence = (13 * by.value[kAgility] + 3 * by.value[kIntelligence] + 16 * by.value[kDefense]) / 32;
		const int margin = std::max(0, std::min(550, blow.attack - defence + 250));
		damage = std::max(1, damage * (margin + 430) >> 10);
	}
	// twice the figure, give or take up to half of it, less half the figure
	const int twice = 2 * damage;
	int spread = twice * 128 >> 8, shift = 0;
	if (spread) {
		int r = (spread * (int)random(256)) >> 8;
		if (r & 1)
			r = -r;
		shift = r >> random(4);
	}
	damage = twice + shift - twice / 4;
	return guarded ? damage / 4 : damage;
}

uint32_t jitterTime(uint32_t spec, const Random &random) {
	const int base = (int)(spec & 0xFFFFFF), spread = (int)(spec >> 24) * base >> 8;
	if (!spread)
		return base;
	int r = (spread * (int)random(256)) >> 8;
	if (r & 1)
		r = -r;
	return base + r;
}

} // namespace combat
