/*
 * The Quest for Glory IV export. The file is three lines: a title, the character's name, and 52 figures of four characters each, two
 * hexadecimal bytes (hundreds and units, sub_465320). Each figure is stored XORed with the one before it, the first with 0x53. Two sums
 * over the first 44 are kept in figures 46 and 47.
 */
#include "import.h"
#include "hero.h"
#include <stdio.h>
#include <string.h>

namespace {

enum { kFigures = 52, kLineLength = 4 * kFigures, kFirst = 4, kStats = 16, kSpells = 29, kMost = 400, kPaladinHonor = 345, kHonor = 5,
       kMagic = 8
     };

/// Where each figure from the fifth on goes (0x50A5B0): a stat, or 16 + a spell, or nowhere.
const int kTargets[34] = {0, 1, 2, 3, 4, 6, 7, 7, 12, 13, 11, 9, 8, -1, 5, -1, -1, -1, -1, 16, 27, 18, 23, 35, 24, 20, 17, 19, 28, 29, 33,
                          34, 22, -1
                         };

struct Least {
	int what, value;   ///< what as in kTargets
};
// the least a character brought over has, by class (0x50A6E0 mage, 0x50A810 thief, 0x50A880 others) and with magic (0x50A7C0)
const Least kMageLeast[] = {{0, 250}, {1, 350}, {2, 300}, {3, 300}, {4, 300}, {8, 350}, {5, 300}, {6, 300}, {7, 300}, {24, 200},
	{23, 200}, {27, 300}, {17, 200}, {20, 300}, {33, 200}, {28, 200}, {22, 250}, {19, 250}, {16, 250}, {29, 200}, {18, 200}, {35, 300},
	{21, 200}, {25, 200}, {30, 200}, {32, 200}, {31, 200}, {-1, 0}
};
const Least kThiefLeast[] = {{0, 250}, {1, 300}, {2, 350}, {3, 250}, {4, 300}, {5, 250}, {6, 300}, {7, 320}, {11, 300}, {12, 300},
	{13, 300}, {9, 350}, {10, 300}, {-1, 0}
};
const Least kFighterLeast[] = {{0, 350}, {1, 300}, {2, 320}, {3, 320}, {4, 300}, {5, 300}, {6, 350}, {7, 350}, {9, 300}, {11, 300},
	{-1, 0}
};
const Least kMagicLeast[] = {{24, 100}, {27, 200}, {20, 200}, {22, 150}, {19, 200}, {35, 200}, {21, 150}, {30, 150}, {32, 150}, {-1, 0}};

int digit(char c) {
	if (c == ' ' || !c)
		return 0;
	return c >= '0' && c <= '9' ? c - '0' : c - 'a' + 10;
}

bool readLine(FILE *f, std::string *line) {
	char text[512];
	if (!fgets(text, sizeof text, f))
		return false;
	*line = text;
	while (!line->empty() && (unsigned char)(*line)[line->size() - 1] < ' ')
		line->erase(line->size() - 1);
	return true;
}

} // End of anonymous namespace

bool importHero(const std::string &path, ImportedHero *out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	std::string title, name, data;
	const bool read = readLine(f, &title) && readLine(f, &name) && readLine(f, &data);
	fclose(f);
	if (!read || data.size() != kLineLength)
		return false;

	uint32_t v[kFigures];
	for (int i = 0; i < kFigures; i++) {
		const char *c = &data[4 * i];
		v[i] = (uint32_t)((digit(c[0]) * 16 + digit(c[1])) * 100 + digit(c[2]) * 16 + digit(c[3]));
	}
	for (int i = kFigures - 1; i >= 0; i--)
		v[i] ^= i ? v[i - 1] : 0x53;
	uint32_t even = kLineLength, odd = 0;
	for (int i = 0; i < 44; i += 2) {
		even += v[i];
		odd += v[i + 1];
	}
	if (even != v[46] || odd != v[47] || v[0] > 3)
		return false;

	int stats[kStats] = {0}, spells[kSpells] = {0};
	for (int j = 0; j < 34; j++) {
		const int value = v[kFirst + j] < 50 ? 0 : (int)v[kFirst + j] * 4 / 3;
		const int t = kTargets[j];
		if (t >= kStats)
			spells[t - kStats] = value;
		else if (t >= 0 && (t != 7 || stats[7] < value))
			stats[t] = value;
	}
	static const uint32_t kClasses[4] = {Hero::kFighter, Hero::kMage, Hero::kThief, Hero::kPaladin | Hero::kFighter};
	uint32_t heroClass = kClasses[v[0]];
	if (heroClass == Hero::kFighter && spells[0x200 / 4 - 0x1B4 / 4] && spells[0x1E8 / 4 - 0x1B4 / 4])
		heroClass = Hero::kMage;   // a fighter with these spells is a wizard

	const Least *least = (heroClass & 0xF) == Hero::kMage ? kMageLeast : (heroClass & 0xF) == Hero::kThief ? kThiefLeast : kFighterLeast;
	const auto raise = [&](const Least * l) {
		for (; l->what >= 0; l++) {
			int &figure = l->what < kStats ? stats[l->what] : spells[l->what - kStats];
			if (figure < l->value)
				figure = l->value;
		}
	};
	raise(least);
	if ((heroClass & Hero::kPaladin) && stats[kHonor] < kPaladinHonor)
		stats[kHonor] = kPaladinHonor;
	if (stats[kMagic] > 0)
		raise(kMagicLeast);

	out->name = name;
	out->heroClass = heroClass;
	for (int i = 0; i < kStats; i++)
		out->stats[i] = stats[i] > kMost ? kMost : stats[i];
	out->spells.clear();
	for (int i = 0; i < kSpells; i++)
		if (stats[kMagic] > 0 && spells[i] > 0)
			out->spells.push_back(i);
	return true;
}
