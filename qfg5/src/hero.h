/* The hero's experience model (QGHeroChar): per-stat values that grow by use, the "learn by doing" skill table, and the
   puzzle-point award. Ports of QGHeroChar_AwardStat (0x4C3B20) and QGHeroChar_UseSkill (0x4C37E0). See docs/formats.md "The hero". */
#ifndef QFG5_HERO_H
#define QFG5_HERO_H

#include <stdint.h>
#include <vector>

class Hero {
public:
	enum { kNumStats = 128, kNumFlagWords = 64 };
	/* Hero class bits in QGHeroChar+0x160 (low nibble): fighter, mage, thief, paladin (thief = 4: the 'Pick the Lock' choice tests class & 4). Bits 0x10 / 0x20 are further class variants. */
	enum { kFighter = 1, kMage = 2, kThief = 4, kPaladin = 8 };

	Hero();

	/* Random(n) of the engine (0..n-1); set by the owner. */
	uint32_t (*random)(void *ctx, uint32_t n);
	void *randomCtx;

	uint32_t classFlags;               /* +0x160 */
	int value[kNumStats];              /* +0x08 + 4*stat: the stat's current level (0 = stat not available) */
	int experience[kNumStats];         /* +0x228 + 4*stat: accumulated experience towards the next level */
	int statTotal;                     /* +0x3A8: running total of experience awarded, in units of 20 */
	int skillTotal;                    /* +0x3A0: "learn by doing" points, capped at 1000 */
	uint32_t flags[kNumFlagWords];     /* QGGame+0x90 bitfield: skill first-use bits, milestone bits */
	int specialUses;                   /* QGGame+0x594: uses of skills 0xEA 0xF5 0x138 0x14D 0x203 */
	int cap, capFavoured;              /* how far use raises a stat: 500, and 550 for the class's own (options.h) */

	bool flag(int bit) const;
	void setFlag(int bit, bool on);

	/* QGHeroChar_AwardStat(stat, amount). Adds experience, raising the stat when it passes the stat's level (by Random(5) per level,
	   capped at 500, or 550 for the class's favourite stats) and lowering it (down to 100) when it goes negative.
	   Returns true if the stat's level changed. */
	bool awardStat(int stat, int amount);

	/* QGHeroChar_UseSkill(id). Returns true the first time a skill is used (and the hero's class may use it). */
	/// The deeds open to the hero's trade, as lines of tree 161: those done, and those still to do.
	void deeds(std::vector<int> &done, std::vector<int> &todo) const;
	bool useSkill(int id);
	/* sub_4C37B0: is `id` an id of the skill table? */
	static bool isSkillId(int id);
	/* Uses the skill when `id` is one, and returns whether it was. */
	bool useSkillId(int id);

	/* Slot +0x80 (n): puzzle points. Awards 5 * n experience (doubled when negative) to stat 5, Honor. (What a paladin gets for its Honor is
	   RoomEngine::paladinGifts.) */
	void awardPoints(int n);

private:
	uint32_t rnd(uint32_t n);
};

#endif
