/*
 * The hero's statistics in RoomEngine (QGHeroChar, hero.h): the rooms ask for the class and the stat levels, and report skills used.
 *
 * A new hero's stats are the first row of each class in the executable's table of hero presets (0x547E50: per class, eight stages of the story,
 * sixteen stats each). ASSUMPTION: no code reading that table was found, so that the first row is what a new hero gets is inferred from it.
 * Health, Stamina and Mana are not in it; their limits follow from other stats (sub_4C2580, sub_4C25F0, sub_4C3420) and a new hero has all of
 * them. Skill checks, spending and resting are those of QGHeroChar (slots +0x04..+0x20 and +0x68). What worn equipment adds to a stat (slot 0)
 * is left out.
 */
#include "qfg5_flags.h"
#include "combat.h"
#include "roomengine.h"
#include <algorithm>
#include <string.h>
#include <utility>
#include <vector>

namespace {
enum {
	// in the QGHeroChar object, which rooms also read directly
	kHeroClass = 0x160, kHeroStats = 0x08, kHeroMaxHealth = 0x48, kHeroHealth = 0x4C, kHeroStamina = 0x50, kHeroMana = 0x54,
	kGameFlags = 0x90,
	kStatStrength = 0, kStatIntelligence = 1, kStatAgility = 2, kStatVitality = 3, kStatLuck = 4, kStatOffense = 6, kStatDefense = 7,
	kStatHonor = 5, kStatMagic = 8, kStatLockPicking = 13, kStatPickpocket = 14, kStats = 16,
	kStatHealth = 16, kStatStamina = 17, kStatMana = 18,
	kFlagWords = 24,
	kPoisonedFlag = 0x172, kDesertFlag = 0x227, kPoisonedLine = 0x38
};

/// A full rest gives this many times (Agility + Vitality) / 2 back (dbl_510798, negated).
const int kStaminaPerRest = 8;

/// How hard a skill tires: a check costs difficulty * 3 / (2 * this) + 1 stamina, nothing for 0 (the switch of the check).
const int kEffort[kStats] = {100, 0, 400, 100, 0, 0, 200, 400, 400, 100, 100, 200, 400, 100, 100, 200};

/// What practising a skill teaches besides itself: pairs of stat and experience.
struct Practice {
	int stat, stat1, amount1, stat2, amount2;
};
const Practice kPractice[] = {
	{6, 0, 20, 2, 12}, {7, 2, 20, 1, 6}, {9, 0, 20, 3, 15}, {10, 0, 15, 2, 25}, {10, 3, 8, -1, 0}, {11, 2, 30, 0, 15},
	{12, 2, 20, 1, 6}, {13, 2, 25, 1, 10}, {14, 2, 25, 1, 10}, {15, 0, 20, 3, 15}
};

/// Experience in the stat checked.
int ownPractice(int stat) {
	switch (stat) {
	case kStatLuck:
	case kStatDefense:
		return 30;
	case kStatOffense:
	case kStatMagic:
		return 20;
	case kStatLockPicking:
		return 100;
	case kStatPickpocket:
		return 60;
	default:
		return 40;
	}
}
} // End of anonymous namespace

void RoomEngine::setHeroClass(uint32_t heroClass) {
	_heroClass = heroClass;
	_gameOver = false;
	_stats = Hero();
	_stats.classFlags = heroClass;
	// the paladin's figures are the fighter's
	const int *start = _options.baseStats[(heroClass & Hero::kMage) ? 1 : (heroClass & Hero::kThief) ? 2 : 0];
	_stats.cap = _options.skillCap;
	_stats.capFavoured = _options.skillCapFavoured;
	for (int i = 0; i < kStats; i++)
		_stats.value[i] = start[i];
	_stats.random = [](void *engine, uint32_t n) {
		return static_cast<RoomEngine *>(engine)->random(n);
	};
	_stats.randomCtx = this;
	_health = maxStat(kStatHealth);
	_stamina = maxStat(kStatStamina);
	_mana = maxStat(kStatMana);
	syncHeroStats();
	write32(_hero + kHeroClass, heroClass);
	giveStartingKit();
	paladinGifts(false);   // the port's choice: a new paladin has at once what its Honor entitles it to
}

void RoomEngine::setHeroFigures(const int *stats) {
	const bool hadMagic = _stats.value[kStatMagic] != 0;
	for (int i = 0; i < kStats; i++)
		_stats.value[i] = stats[i];
	_health = maxStat(kStatHealth);
	_stamina = maxStat(kStatStamina);
	_mana = maxStat(kStatMana);
	syncHeroStats();
	if (_stats.classFlags & Hero::kPaladin)
		paladinGifts(false);
	if (!hadMagic && stats[kStatMagic] && !(_stats.classFlags & Hero::kMage)) {
		// Magic bought by another class brings spells with it (g_startSpellsOther, 0x556710: the spells with a level there)
		static const int kSpells[] = {3, 4, 5, 6, 8, 11, 14, 16, 19};
		for (int spell : kSpells)
			_inventory.add(combat::kOpen + spell, 1);   // the table counts from Open
	}
}

void RoomEngine::awardPoints(int points) {
	_stats.awardPoints(points);
	paladinGifts(true);
}

/* The part of QGHeroChar_AwardPoints after the Honor: what a paladin is given at each step of Honor, and forfeits on falling below it (the
 * table at 0x510468). The abilities are items. The first step is the sword. */
void RoomEngine::paladinGifts(bool announce) {
	struct Gift {
		int item, honor, flag, earned, forfeited;   // the last two: which line says so
	};
	static const Gift kGifts[] = {
		{0, 250, 0x145, 10, 12}, {0x18CE0, 275, 0x146, 13, 14}, {0, 300, 0x14C, 29, 30}, {0x18CE1, 325, 0x148, 15, 16},
		{0x18CE2, 350, 0x149, 17, 18}, {0x18CE3, 375, 0x144, 19, 20}, {0x18CE4, 400, 0x14A, 21, 22}, {0x18CE5, 425, 0x14B, 23, 24},
		{0x18CE6, 450, 0x147, 25, 26}, {0x18CE7, 475, 0x143, 27, 28}
	};
	enum { kSwordFlag = 0x145, kSword = 0x18B01, kPaladinSword = 0x18B03 };
	if (!(_stats.classFlags & Hero::kPaladin))
		return;
	auto has = [this](int item) {
		for (const ItemStack &s : _inventory.items())
			if (s.id == item)
				return true;
		return false;
	};
	for (const Gift &g : kGifts) {
		const bool due = _stats.value[kStatHonor] >= g.honor;
		if (due == flag(g.flag))
			continue;
		setFlag(g.flag, due);
		if (g.item && due != has(g.item)) {
			if (due)
				_inventory.add(g.item, 1);
			else
				_inventory.remove(g.item);      // abilities do not stack, and AddItem would not take them away
		}
		if (g.flag == kSwordFlag) {        // the paladin's sword takes the plain one's place, and back
			const int from = due ? kSword : kPaladinSword, to = due ? kPaladinSword : kSword;
			if (has(from))
				_inventory.add(from, -1);
			if (!has(to))
				_inventory.add(to, 1);
		}
		if (announce)
			systemLine(due ? g.earned : g.forfeited);
	}
}

/// One of the engine's own lines about the hero (tree 0, noun 1, verb 8).
void RoomEngine::systemLine(int cond) {
	const QgmTree *t = _client->tree(0);
	const QgmNode *line = t ? qgmFind(*t, 1, 8, cond, 1) : 0;
	if (line)
		_combatLog.push_back(line->text);
}

/* sub_4C5F00: `amount` of poison, coming out `dose` at a time. Poison Cure taken beforehand is used up instead. */
bool RoomEngine::poisonHero(int amount, int dose) {
	if (amount > 0) {
		if (heroHas(combat::kPoisonCure)) {
			_effects.erase(combat::kPoisonCure);
		} else {
			setFlag(kPoisonedFlag, true);
			_poison += amount;
			_poisonDose = std::max(_poisonDose, dose);
			systemLine(kPoisonedLine);
		}
	}
	return flag(kPoisonedFlag);
}

/* What a new hero carries (sub_4305C0): money, and arms by class. */
void RoomEngine::giveStartingKit() {
	_inventory = Inventory();
	addWorldStock();
	_inventory.add(Inventory::kDrachmas, 200);
	setBankMoney(_options.bankMoney);
	std::vector<std::pair<int, int> > kit;
	if (_heroClass & Hero::kMage)
		kit = {{0x18AF6, 1}};                                              // dagger
	else if (_heroClass & Hero::kThief)
		kit = {{0x18AF6, 1}, {0x18AF2, 1}};                                // dagger, leather armour
	else if (_heroClass & Hero::kPaladin)
		kit = {{0x18B03, 1}, {0x18AEE, 1}, {0x18AF0, 1}};                  // sword, shield, armour
	else
		kit = {{0x18B01, 1}, {0x18AED, 1}, {0x18AF0, 1}};
	// a bow, a shield and a staff that are in the item table but that no room sells or gives
	if (_options.cutWeapons)
		for (int item : {
		            0x18AFA, 0x18B74, 0x18B75
		        })
			kit.push_back(std::make_pair(item, 1));
	for (const std::pair<int, int> &item : kit)
		_inventory.add(item.first, item.second);
}

/// The skill bookkeeping lives in the story flags.
void RoomEngine::syncHeroFlags(bool toHero) {
	for (int i = 0; i < kFlagWords; i++) {
		if (toHero)
			_stats.flags[i] = read32(_game + kGameFlags + 4 * i);
		else
			write32(_game + kGameFlags + 4 * i, _stats.flags[i]);
	}
}

bool RoomEngine::useSkill(int id) {
	syncHeroFlags(true);
	const bool first = _stats.useSkill(id);
	syncHeroFlags(false);
	return first;
}

int RoomEngine::maxStat(int stat) const {
	const int *v = _stats.value;
	switch (stat) {
	case kStatHealth:
		return (v[kStatStrength] + 2 * v[kStatVitality]) / 3;
	case kStatStamina:
		return (v[kStatAgility] + v[kStatVitality]) / 2;
	case kStatMana:
		return v[kStatMagic] ? (v[kStatIntelligence] + 2 * v[kStatMagic]) / 3 : 0;
	default:
		return 0;
	}
}

int RoomEngine::heroStat(int stat) const {
	switch (stat) {
	case kStatHealth:
		return _health;
	case kStatStamina:
		return _stamina;
	case kStatMana:
		return _mana;
	default:
		return stat >= 0 && stat < Hero::kNumStats ? _stats.value[stat] : 0;
	}
}

void RoomEngine::syncHeroStats() {
	for (int i = 0; i < kStatHealth; i++)   // rooms read them in place: the one in Hades works out a revived hero's health from them
		write32(_hero + kHeroStats + 4 * i, _stats.value[i]);
	write32(_hero + kHeroMaxHealth, maxStat(kStatHealth));
	write32(_hero + kHeroHealth, _health);
	write32(_hero + kHeroStamina, _stamina);
	write32(_hero + kHeroMana, _mana);
}

void RoomEngine::setHeroStat(int stat, int value) {
	switch (stat) {
	case kStatHealth:
		_health = _options.unlimitedHealth ? maxStat(stat) : std::max(0, std::min(value, maxStat(stat)));
		break;
	case kStatStamina:
		_stamina = _options.unlimitedStamina ? maxStat(stat) : std::max(0, std::min(value, maxStat(stat)));
		break;
	case kStatMana:
		_mana = _options.unlimitedMana ? maxStat(stat) : std::max(0, std::min(value, maxStat(stat)));
		break;
	default:
		if (stat >= 0 && stat < kStats)
			_stats.value[stat] = value;
		break;
	}
	syncHeroStats();
}

/// Effort: it builds Vitality, and what the stamina cannot pay, up to 5 points, comes out of the health.
void RoomEngine::useStamina(int amount) {
	if (amount > 0)
		_stats.awardStat(kStatVitality, (amount + 4) / 8);
	const int left = _stamina - amount;
	setHeroStat(kStatStamina, left);
	if (left < 0 && !_options.unlimitedStamina)
		setHeroStat(kStatHealth, _health - std::min(-left, 5));
}

void RoomEngine::useMana(int amount) {
	setHeroStat(kStatMana, _mana - amount);
	const int moved = amount < 0 ? -amount : amount;
	_stats.awardStat(kStatIntelligence, moved / 8);
	_stats.awardStat(kStatMagic, moved / 4);
}

/// A wound (or, negative, a cure).
void RoomEngine::hurtHero(int amount) {
	_stats.awardStat(kStatVitality, ((amount < 0 ? -amount : amount) + 7) / 8);
	setHeroStat(kStatHealth, _health - amount);
}

/// Rest, as a fraction of a full night.
void RoomEngine::restHero(double part) {
	setHeroStat(kStatStamina, _stamina + (int)(maxStat(kStatStamina) * part * kStaminaPerRest));
	setHeroStat(kStatHealth, _health + (int)(maxStat(kStatHealth) * part));
	setHeroStat(kStatMana, _mana + (int)(maxStat(kStatMana) * part));
}

/* QGHeroChar slot +0x68: does the hero manage what calls for `stat`? A difficulty of 0 or less is drawn from 100..499, less that much. The
   attempt tires, teaches, and from Magic on may be helped by luck. */
bool RoomEngine::skillCheck(int stat, int difficulty, int bonus) {
	if (stat < 0 || stat >= kStats || !_stats.value[stat])
		return false;
	int skill = _stats.value[stat] + bonus;
	if (difficulty <= 0)
		difficulty += (int)random(400) + 100;
	if (kEffort[stat])
		useStamina(difficulty * 3 / (2 * kEffort[stat]) + 1);
	if (stat > kStatDefense && skillCheck(kStatLuck, 0, 0))
		skill += (int)random(50);
	const bool made = skill >= difficulty;
	for (const Practice &p : kPractice) {
		if (p.stat != stat)
			continue;
		_stats.awardStat(p.stat1, p.amount1);
		if (p.stat2 >= 0)
			_stats.awardStat(p.stat2, p.amount2);
	}
	_stats.awardStat(stat, ownPractice(stat));
	return made;
}

uint32_t RoomEngine::heroCall(int slot, int offset, const uint32_t *a) {
	switch (offset) {
	case 0x94:   // QGActor_HasSize: the hero has a picture loaded
		return 1;
	case 0x04:   // SetHealth
		setHeroStat(kStatHealth, (int)a[0]);
		return _health;
	case 0x08:   // GetMana
		return _mana;
	case 0x0C:   // SetMana
		setHeroStat(kStatMana, (int)a[0]);
		return _mana;
	case 0x10:   // UseMana
		useMana((int)a[0]);
		return _mana;
	case 0x14:   // SetStamina
		setHeroStat(kStatStamina, (int)a[0]);
		return 0;
	case 0x18:   // UseStamina(amount, how it shows)
		useStamina((int)a[0]);
		return _stamina;
	case 0x1C:   // a blow: the amount is the second word of what is passed
		hurtHero((int)read32(a[0] + 4));
		return _health;
	case 0x20: { // Rest(part of a night), a double
		uint64_t bits = a[0] | (uint64_t)a[1] << 32;
		double part;
		memcpy(&part, &bits, sizeof part);
		restHero(part);
		return 0;
	}
	case 0x24:   // the stored stat
	case 0x28:   // GetStat(n)
		return (uint32_t)heroStat((int)a[0]);
	case 0x2C:   // SetStat(n, value)
		setHeroStat((int)a[0], (int)a[1]);
		return 0;
	case 0x68:   // the skill check (stat, difficulty, bonus)
		return skillCheck((int)a[0], (int)a[1], (int)a[2]) ? 1 : 0;
	case 0x4C:   // a timed effect(spell or item, milliseconds; 0 ends it)
		if (a[1])
			_effects[(int)a[0]] = _clock + a[1];
		else
			_effects.erase((int)a[0]);
		return 0;
	case 0x50:   // is it in effect
		return heroHas((int)a[0]) ? 1 : 0;
	case 0x8C:   // busy
		return 0;
	case 0x58:   // the class word
		return _stats.classFlags;
	case 0x78:   // AwardStat(stat, amount)
		return _stats.awardStat((int)a[0], (int)a[1]) ? 1 : 0;
	case 0x80:   // AwardPoints(n): puzzle points
		awardPoints((int)a[0]);
		return 0;
	case 0x90:   // is the hero a paladin
		return (_stats.classFlags >> 3) & 1;
	case 0x9C:   // what the hero may carry
		return (uint32_t)carryCapacity();
	case 0xC4:   // as after a good night
		fullyRested();
		return 0;
	case 0xC8:   // sleep(hours, announce)
		sleep((int)a[0], a[1] != 0);
		return 0;
	case 0xD0:   // may the hero sleep
		return canSleep(a[0] != 0) ? 1 : 0;
	case 0x98:   // UseSkill(id): true the first time
	case 0xC0: {
		const bool first = useSkill((int)a[0]);
		// Room 570 marks whoever the price was paid for as alive this way; the other follows if both are to be saved
		if (_options.saveBoth && (a[0] == QG_fEranaAlive || a[0] == QG_fKatrinaAlive))
			setFlag(a[0] == QG_fEranaAlive ? QG_fKatrinaAlive : QG_fEranaAlive, true);
		return first ? 1 : 0;
	}
	case 0xDC:     // be poisoned(amount, dose)
		return poisonHero((int)a[0], (int)a[1]) ? 1 : 0;
	default:     // in good health, and nothing yet to tell the room
		return ignore(kVmHero, slot, 1);
	}
}
