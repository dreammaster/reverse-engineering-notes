/*
 * The hero's statistics in RoomEngine (QGHeroChar, hero.h): the rooms ask for the class and the stat levels, and report skills used.
 *
 * ASSUMPTION: what a new hero starts with has not been found in the executable. Every stat the class has starts at 100, the lowest a stat in use
 * can fall to; Magic is the magic user's alone, and Stealth, Lock Picking and Pickpocket the thief's.
 */
#include "roomengine.h"

namespace {
enum {
	kHeroClass = 0x160,                                   // in the QGHeroChar object, which rooms also read directly
	kGameFlags = 0x90,
	kStatMagic = 8, kStatStealth = 12, kStatLockPicking = 13, kStatPickpocket = 14, kStats = 19,
	kFlagWords = 24
};
} // End of anonymous namespace

void RoomEngine::setHeroClass(uint32_t heroClass) {
	_heroClass = heroClass;
	_stats = Hero();
	_stats.classFlags = heroClass;
	for (int i = 0; i < kStats; i++)
		_stats.value[i] = 100;
	if (!(heroClass & Hero::kMage))
		_stats.value[kStatMagic] = 0;
	if (!(heroClass & Hero::kThief))
		_stats.value[kStatStealth] = _stats.value[kStatLockPicking] = _stats.value[kStatPickpocket] = 0;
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

uint32_t RoomEngine::heroCall(int slot, int offset, const uint32_t *a) {
	switch (offset) {
	case 0x28:   // GetStat(n)
		return a[0] < (uint32_t)Hero::kNumStats ? _stats.value[a[0]] : 0;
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
