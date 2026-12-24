// A character saved for carrying over by Quest for Glory IV (the file the game's Import button reads).
#ifndef QFG5_IMPORT_H
#define QFG5_IMPORT_H

#include <cstdint>
#include <string>
#include <vector>

struct ImportedHero {
	std::string name;
	uint32_t heroClass;          ///< Hero::kFighter and so on; a paladin is kPaladin | kFighter, as in the original
	int stats[16];
	std::vector<int> spells;     ///< the combat and field spells known, as indices from Force Bolt's item
};

/// Read an export of Quest for Glory IV: a title line, the character's name and 208 characters of figures (sub_4642A0, sub_464BC0), then
/// raise what is below the new game's least (sub_4653E0). False if the file is something else or its sums are wrong. The exports of the
/// earlier games, which the original also reads, are not.
bool importHero(const std::string &path, ImportedHero *out);

#endif
