/*
 * What the player may change about the game, after the choices of the fan-made QFG5Patcher (github.com/ubipred/QFG5Patcher). Every value
 * defaults to what the original does. They are read from a file of "name=value" lines (docs/options.md).
 */
#ifndef QFG5_OPTIONS_H
#define QFG5_OPTIONS_H

#include <string>

struct Options {
	enum { kStats = 16, kClasses = 3 };

	Options();

	/* new characters */
	int creationPoints;                     ///< to spend when a character is made
	int learnCost;                          ///< points to learn a skill the class lacks
	int raiseCost;                          ///< points for each step of 10
	int creationMax;                        ///< how far a figure can be raised then
	int baseStats[kClasses][kStats];        ///< fighter, wizard, thief
	bool keepImported;                      ///< a character brought over keeps its own figures and gets no points
	int bankMoney;                          ///< in the bank at the start
	bool cutWeapons;                        ///< start with the arms no shop or room of the game hands out

	/* play */
	int skillCap, skillCapFavoured;         ///< how far a skill can grow by use
	bool unlimitedHealth, unlimitedStamina, unlimitedMana;
	double clockSpeed;                      ///< times the normal pace of the game's clock; below 0 it runs backwards
	int magnetRoom;                         ///< where the Mystic Magnet takes the hero
	bool magnetAnywhere;                    ///< it needs no partner left in the bedroom chest
	bool moreRings;                         ///< the jeweller sells Hera's ring however often
	bool magicLimits;                       ///< some rooms are warded against magic
	int deedsListed;                        ///< the deeds page: 0 as earned, 1 every deed done, -1 none done
	int deedsToDo;                          ///< the list of deeds not done: 0 once the game is won, 1 always, -1 never
	bool weight, hunger;                    ///< a heavy load tires; meals are missed
	bool saveBoth;                          ///< the life given in Hades brings back Erana and Katrina both

	/// Take one "name=value"; a line that is empty or begins with '#' is nothing. False, with `err` saying why, for anything else.
	bool set(const std::string &line, std::string *err);
	/// Read the file at `path`, reporting bad lines on stderr. False if there is no such file.
	bool load(const std::string &path);
};

#endif
