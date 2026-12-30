/* See options.h. */
#include "options.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
// Strength, Intelligence, Agility, Vitality, Luck, Honor, Offense, Defense, Magic, Climbing, Acrobatics, Throwing, Stealth, Lock Picking,
// Pickpocket, Swimming: the starting figures of the three classes (0x5564D0; the first row of each in the table of hero presets, 0x547E50, is alike)
const int kClassStats[Options::kClasses][Options::kStats] = {
	{350, 300, 320, 320, 300, 300, 350, 350, 0, 300, 0, 300, 0, 0, 0, 0},
	{250, 350, 300, 300, 300, 300, 300, 300, 350, 0, 0, 0, 0, 0, 0, 0},
	{250, 300, 350, 250, 300, 250, 300, 320, 0, 350, 300, 300, 300, 300, 0, 0}
};

std::string trim(const std::string &s) {
	const size_t from = s.find_first_not_of(" \t\r\n");
	if (from == std::string::npos)
		return std::string();
	return s.substr(from, s.find_last_not_of(" \t\r\n") - from + 1);
}

/// A whole number from `least` to `most`, and nothing after it.
bool number(const std::string &s, int least, int most, int *out) {
	char *end;
	const long v = strtol(s.c_str(), &end, 10);
	if (end == s.c_str() || *end || v < least || v > most)
		return false;
	*out = (int)v;
	return true;
}

bool yesNo(const std::string &s, bool *out) {
	if (s == "yes" || s == "true" || s == "1")
		*out = true;
	else if (s == "no" || s == "false" || s == "0")
		*out = false;
	else
		return false;
	return true;
}

/// The sixteen figures of a class, separated by commas.
bool figures(const std::string &s, int *out) {
	int values[Options::kStats];
	size_t from = 0;
	for (int i = 0; i < Options::kStats; i++) {
		const size_t comma = s.find(',', from);
		if ((comma == std::string::npos) != (i == Options::kStats - 1))
			return false;
		if (!number(trim(s.substr(from, comma == std::string::npos ? comma : comma - from)), 0, 1000, &values[i]))
			return false;
		from = comma + 1;
	}
	memcpy(out, values, sizeof values);
	return true;
}
} // End of anonymous namespace

Options::Options() : creationPoints(150), learnCost(100), raiseCost(10), creationMax(400), keepImported(false), bankMoney(0),
	cutWeapons(false), skillCap(500), skillCapFavoured(550), unlimitedHealth(false), unlimitedStamina(false), unlimitedMana(false),
	clockSpeed(1.0), magnetRoom(300), magnetAnywhere(false), moreRings(false), magicLimits(true), deedsListed(0),
	deedsToDo(0), weight(true), hunger(true), saveBoth(false) {
	memcpy(baseStats, kClassStats, sizeof baseStats);
}

bool Options::set(const std::string &line, std::string *err) {
	const std::string text = trim(line);
	if (text.empty() || text[0] == '#')
		return true;
	const size_t equals = text.find('=');
	const std::string name = equals == std::string::npos ? text : trim(text.substr(0, equals));
	const std::string value = equals == std::string::npos ? std::string() : trim(text.substr(equals + 1));
	bool ok;
	if (name == "creation_points")
		ok = number(value, 0, 10000, &creationPoints);
	else if (name == "learn_cost")
		ok = number(value, 0, 10000, &learnCost);
	else if (name == "raise_cost")
		ok = number(value, 0, 10000, &raiseCost);
	else if (name == "creation_max")
		ok = number(value, 100, 1000, &creationMax);
	else if (name == "fighter")
		ok = figures(value, baseStats[0]);
	else if (name == "wizard")
		ok = figures(value, baseStats[1]);
	else if (name == "thief")
		ok = figures(value, baseStats[2]);
	else if (name == "keep_imported")
		ok = yesNo(value, &keepImported);
	else if (name == "bank_money")
		ok = number(value, 0, 1000000, &bankMoney);
	else if (name == "cut_weapons")
		ok = yesNo(value, &cutWeapons);
	else if (name == "skill_cap")
		ok = number(value, 100, 1000, &skillCap);
	else if (name == "skill_cap_favoured")
		ok = number(value, 100, 1000, &skillCapFavoured);
	else if (name == "unlimited_health")
		ok = yesNo(value, &unlimitedHealth);
	else if (name == "unlimited_stamina")
		ok = yesNo(value, &unlimitedStamina);
	else if (name == "unlimited_mana")
		ok = yesNo(value, &unlimitedMana);
	else if (name == "clock_speed") {
		char *end;
		const double v = strtod(value.c_str(), &end);
		ok = end != value.c_str() && !*end && v >= -1000 && v <= 1000;
		if (ok)
			clockSpeed = v;
	} else if (name == "magnet_room")
		ok = number(value, 100, 999, &magnetRoom);
	else if (name == "magnet_anywhere")
		ok = yesNo(value, &magnetAnywhere);
	else if (name == "more_rings")
		ok = yesNo(value, &moreRings);
	else if (name == "magic_limits")
		ok = yesNo(value, &magicLimits);
	else if (name == "deeds") {
		ok = value == "earned" || value == "all" || value == "none";
		if (ok)
			deedsListed = value == "all" ? 1 : value == "none" ? -1 : 0;
	} else if (name == "deeds_not_done") {
		ok = value == "won" || value == "always" || value == "never";
		if (ok)
			deedsToDo = value == "always" ? 1 : value == "never" ? -1 : 0;
	} else if (name == "weight")
		ok = yesNo(value, &weight);
	else if (name == "hunger")
		ok = yesNo(value, &hunger);
	else if (name == "save_both")
		ok = yesNo(value, &saveBoth);
	else {
		if (err)
			*err = "no option \"" + name + "\"";
		return false;
	}
	if (!ok && err)
		*err = "bad value for " + name + ": \"" + value + "\"";
	return ok;
}

bool Options::load(const std::string &path) {
	FILE *f = fopen(path.c_str(), "r");
	if (!f)
		return false;
	char line[256];
	for (int n = 1; fgets(line, sizeof line, f); n++) {
		std::string err;
		if (!set(line, &err))
			fprintf(stderr, "%s line %d: %s\n", path.c_str(), n, err.c_str());
	}
	fclose(f);
	return true;
}
