#include "hero.h"
#include <algorithm>

namespace {

struct SkillEntry {
	int id;
	int points;
	uint32_t mask;
	int name;       // the line (1, 8, n) of tree 161 that names the deed
};

const SkillEntry kSkills[] = {
#include "hero_skills.inc"
};

} // namespace

Hero::Hero() : random(0), randomCtx(0), classFlags(0), statTotal(0), skillTotal(0), specialUses(0), cap(500), capFavoured(550) {
	for (int i = 0; i < kNumStats; i++)
		value[i] = experience[i] = 0;
	for (int i = 0; i < kNumFlagWords; i++)
		flags[i] = 0;
}

uint32_t Hero::rnd(uint32_t n) {
	return random ? random(randomCtx, n) : 0;
}

bool Hero::flag(int bit) const {
	return (flags[bit >> 5] >> (bit & 31)) & 1;
}

void Hero::setFlag(int bit, bool on) {
	if (on)
		flags[bit >> 5] |= 1u << (bit & 31);
	else
		flags[bit >> 5] &= ~(1u << (bit & 31));
}

bool Hero::awardStat(int stat, int amount) {
	if (stat < 0 || stat >= kNumStats)
		return false;
	int level = value[stat];
	if (!level)
		return false;
	amount *= 2;
	int mag = amount < 0 ? -amount : amount;
	statTotal += (mag + 19) / 20;
	experience[stat] += amount;
	if (experience[stat] >= level) {
		uint32_t c = classFlags;
		int most = cap;
		bool fav = false;
		if ((c & 1) && !(c & 0x28))
			fav = stat == 0 || stat == 6;
		if (!fav && (c & 2))
			fav = stat == 1 || stat == 8;
		if (!fav && (c & 4) && !(c & 0x10))
			fav = stat == 2 || stat == 12;
		if (!fav && (c & 0x10))
			fav = stat == 0 || stat == 11;
		if (!fav && (c & 0x20))
			fav = stat == 0 || stat == 3;
		if (!fav && (c & 8))
			fav = stat == 0 || stat == 3 || stat == 5;
		if (fav)
			most = capFavoured;
		do {
			experience[stat] -= value[stat];
			value[stat] += rnd(5);
			if (value[stat] > most)
				value[stat] = most;
		} while (experience[stat] >= value[stat]);
	}
	while (experience[stat] < 0) {
		experience[stat] += value[stat];
		value[stat] -= rnd(5);
		if (value[stat] < 100)
			value[stat] = 100;
	}
	return value[stat] != level;
}

void Hero::deeds(std::vector<int> &done, std::vector<int> &todo) const {
	for (const SkillEntry &s : kSkills) {
		if (classFlags & 0xF & ~s.mask)
			continue;
		std::vector<int> &list = flag(s.id) ? done : todo;
		if (std::find(list.begin(), list.end(), s.name) == list.end())
			list.push_back(s.name);
	}
}

bool Hero::useSkill(int id) {
	const SkillEntry *e = 0;
	bool listed = false;
	for (const SkillEntry &s : kSkills) {
		if (s.id != id)
			continue;
		listed = true;
		if (!(classFlags & 0xF & ~s.mask)) {
			e = &s;
			break;
		}
	}
	if (!listed || flag(id))
		return false;
	if (!e) {   // another class's: the hero has done it all the same, and gets nothing for it
		setFlag(id, true);
		return true;
	}
	int bonus = 0;
	if (id == 0xF5 || id == 0xEA || id == 0x138 || id == 0x14D || id == 0x203) {
		specialUses++;
		if (specialUses == 1)
			bonus = 10;
		else if (specialUses == 5)
			bonus = 40;
	}
	setFlag(id, true);
	skillTotal += e->points + bonus;
	if (skillTotal > 1000)
		skillTotal = 1000;
	awardStat(1, e->points * 3);
	return true;
}

void Hero::awardPoints(int n) {
	int amount = n * 5;
	if (amount < 0)
		amount *= 2;
	awardStat(5, amount);
}

bool Hero::isSkillId(int id) {
	for (const SkillEntry &s : kSkills) {
		if (s.id == id)
			return true;
	}
	return false;
}

bool Hero::useSkillId(int id) {
	if (!isSkillId(id))
		return false;
	useSkill(id);
	return true;
}
