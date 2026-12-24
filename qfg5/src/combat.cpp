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
	kRecArmour = 10, kRecWeapon = 13
};

/// Creatures that only enchanted steel touches (the weapons that do are generated: kWardBreakers).
const int kWarded[] = {67, 77, 83, 84, 85};

} // namespace

int monsterNumber(int model) {
	return model >= 0 && model < (int)(sizeof kMonsterOf) ? kMonsterOf[model] : 0;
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
Blow spellBlow(int spell, int level, const Random &random) {
	Blow b = {spell == kFlameDart ? kFire : kElemental, 0, kNoRoll, spell};
	const SpellData *d = spellData(spell);
	if (d && d->factor && (spell == kForceBolt || spell == kFlameDart || spell == kLightningBall))
		b.damage = (int)random(20) + level * 1000 / d->factor / 1000;
	return b;
}

/* The second half of sub_4C2190, for the kinds that are neither a strike nor a missile. */
int resistSpell(int model, const Blow &blow) {
	const bool fire = blow.kind == kFire || blow.weapon == kFlameDart;
	switch (model) {
	case 67:
	case 77:
		return 0;
	case 100:
		return fire ? 0 : blow.damage / 2;
	case 114:
		return fire ? 0 : blow.damage;
	default:
		return blow.damage;
	}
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
	const int skill = r[kRecIntelligence] + 2 * r[kRecAgility], caution = r[kRecCaution];
	// the choices and the pace (sub_429C30): swordsmen by their wits, the others mostly by whether they can get out of the way
	if (classData(cls).skilled) {
		m.blockChance = std::max(0, r[kRecIntelligence] / 4 - caution / 4 + 40);
		m.dodgeChance = dodges ? skill / 8 / 8 + m.blockChance + 10 : m.blockChance;
		m.attackSpec = 0x80000000u | (uint32_t)std::max(300, 2100 - 4 * caution);
	} else if (dodges) {
		m.dodgeChance = skill / 16;
		m.attackSpec = 0x80000000u | (uint32_t)std::max(300, 1600 - 4 * caution);
	} else {
		m.attackSpec = model == 100 ? 0x55000578 : 0x660004B0;
	}
	return m;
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
