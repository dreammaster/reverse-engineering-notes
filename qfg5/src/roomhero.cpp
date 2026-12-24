/*
 * The hero's statistics in RoomEngine (QGHeroChar, hero.h): the rooms ask for the class and the stat levels, and report skills used.
 *
 * A new hero's stats are the first row of each class in the executable's table of hero presets (0x547E50: per class, eight stages of the story,
 * sixteen stats each). ASSUMPTION: no code reading that table was found, so that the first row is what a new hero gets is inferred from it.
 * Health, Stamina and Mana are not in it; their limits follow from other stats (sub_4C2580, sub_4C25F0, sub_4C3420), and with no combat the
 * hero has all of them.
 */
#include "roomengine.h"

namespace {
enum {
	kHeroClass = 0x160,                                   // in the QGHeroChar object, which rooms also read directly
	kGameFlags = 0x90,
	kStatStrength = 0, kStatIntelligence = 1, kStatAgility = 2, kStatVitality = 3, kStatMagic = 8, kStats = 16,
	kStatHealth = 16, kStatStamina = 17, kStatMana = 18,
	kFlagWords = 24
};

// Strength, Intelligence, Agility, Vitality, Luck, Honor, Offense, Defense, Magic, Climbing, Acrobatics, Throwing, Stealth, Lock Picking,
// Pickpocket, Swimming
const int kFighterStart[kStats] = {350, 300, 320, 320, 300, 300, 350, 350, 0, 300, 0, 300, 0, 0, 0, 0};
const int kMageStart[kStats] = {250, 350, 300, 300, 300, 300, 300, 300, 350, 0, 0, 0, 0, 0, 0, 0};
const int kThiefStart[kStats] = {250, 300, 350, 250, 300, 250, 300, 320, 0, 350, 300, 300, 300, 300, 0, 0};
// the paladin's row is the fighter's
} // End of anonymous namespace

void RoomEngine::setHeroClass(uint32_t heroClass) {
	_heroClass = heroClass;
	_stats = Hero();
	_stats.classFlags = heroClass;
	const int *start = (heroClass & Hero::kMage) ? kMageStart : (heroClass & Hero::kThief) ? kThiefStart : kFighterStart;
	for (int i = 0; i < kStats; i++)
		_stats.value[i] = start[i];
	_stats.random = [](void *engine, uint32_t n) {
		return static_cast<RoomEngine *>(engine)->random(n);
	};
	_stats.randomCtx = this;
	write32(_hero + kHeroClass, heroClass);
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

int RoomEngine::heroStat(int stat) const {
	const int *v = _stats.value;
	switch (stat) {
	case kStatHealth:
		return (v[kStatStrength] + 2 * v[kStatVitality]) / 3;
	case kStatStamina:
		return (v[kStatAgility] + v[kStatVitality]) / 2;
	case kStatMana:
		return v[kStatMagic] ? (v[kStatIntelligence] + 2 * v[kStatMagic]) / 3 : 0;
	default:
		return stat >= 0 && stat < Hero::kNumStats ? v[stat] : 0;
	}
}

uint32_t RoomEngine::heroCall(int slot, int offset, const uint32_t *a) {
	switch (offset) {
	case 0x28:   // GetStat(n)
		return (uint32_t)heroStat((int)a[0]);
	case 0x50:   // is a[0] in a list a new hero has nothing in
	case 0x8C:   // busy
		return 0;
	case 0x58:   // the class word
		return _stats.classFlags;
	case 0x78:   // AwardStat(stat, amount)
		return _stats.awardStat((int)a[0], (int)a[1]) ? 1 : 0;
	case 0x80:   // AwardPoints(n): puzzle points
		_stats.awardPoints((int)a[0]);
		return 0;
	case 0x90:   // is the hero a paladin
		return (_stats.classFlags >> 3) & 1;
	case 0x98:   // UseSkill(id): true the first time
	case 0xC0:
		return useSkill((int)a[0]) ? 1 : 0;
	default:     // in good health, and nothing yet to tell the room
		return ignore(kVmHero, slot, 1);
	}
}
