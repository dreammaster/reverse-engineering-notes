/* Small tables of the rules: messages in a row, texts of the program by address. */
#ifndef DGATE_LOGIC_DATA_H
#define DGATE_LOGIC_DATA_H

#include "common/types.h"

#include "dgate/tables/names.h"

namespace DGate {

/** A text of ENGLISH.*, or whatever the language is: block and number. */
inline uint32 msg(int block, int number) { return 0xF0000000u | (uint32)block << 16 | (uint32)number; }
/** A picture: number of the file, and which of its entries. */
constexpr int pic(int file, int entry) { return file << 8 | entry; }

// Addresses for Logic::text()
static const uint32 kContinentNames[] = {0, 0x813C0, 0x813C9, 0x813D1, 0x813D8, 0x813E1};
static const uint32 kRhymeTitles[] = {0, 0x814E4, 0x814F3, 0x81502, 0x81512, 0x8151A, 0x81529};
static const uint32 kOrdinals[] = {0, 0x815CF, 0x815D5, 0x815DC, 0x815E2, 0x815E9, 0x815EF, 0x815F5, 0x815FD, 0x81604, 0x8160A, 0x81610, 0x81619,
		0x81621, 0x8162C, 0x81637, 0x81641, 0x815CF};
static const uint32 kStormNames[] = {0, 0x81855, 0x8185F, 0xF01A007A, 0x8186F};
static const uint32 kSixteen = 0x81080;

// Moves that open the locks of the merchant's house and the tower: the verbs Push (23), Turn (29) ... in this order
static const int kHouseLockMoves[] = {0, Verb::Push, Verb::Jiggle, Verb::Turn, Verb::Shake};
static const int kTowerLockMoves[] = {Verb::Turn, Verb::Shake, Verb::Pull, Verb::Tilt, 0};

static const uint32 kDogGrowls[] = {0xF0150070, 0xF0150071, 0xF0150072, 0xF0150073};
static const uint32 kPoisonMessages[] = {0xF01800FD, 0xF01800FE, 0xF01800FF, 0xF0180100, 0xF0180101, 0xF0180102};
static const uint32 kEdmundPoisonMessages[] = {0xF0180104, 0xF0180105, 0xF0180106, 0xF0180107, 0xF0180108};
static const uint32 kDogMealMessages[] = {0xF0180109, 0xF018010A, 0xF018010B};
static const uint32 kPursuitMessages[] = {0xF01E002C, 0xF01E002D, 0xF01E002E, 0xF01E002F};

/** Control Room: the dwarfs at work, one animation each. */
struct DwarfAnimation {
	int picture, count;
	uint32 callback;             // of the original
};
static const int kDwarfAnimationCount = 16;
static const DwarfAnimation kDwarfAnimations[kDwarfAnimationCount] = {
	{0x3613, 2, 0x27552}, {0x3615, 8, 0x27566}, {0x361D, 8, 0x2757D}, {0x3625, 8, 0x27594}, {0x3677, 11, 0x275AB}, {0x3682, 6, 0x275C2},
	{0x3688, 40, 0x275D4}, {0x36B0, 7, 0x275EB}, {0x36C4, 12, 0x27602}, {0x36D0, 6, 0x27619}, {0x36D6, 4, 0x27630}, {0x36DA, 6, 0x27647},
	{0x33E0, 28, 0x2765E}, {0x360B, 8, 0}, {0x362D, 74, 0}, {0x36B7, 13, 0}
};

/** The pieces for the broken pipe. */
static const int kPipeCount = 5;
static const int kPipes[kPipeCount] = {55, 28, 34, 13, 86};

/** The double carries a copy of each of these that the player holds: {thing, copy}. */
static const int kDoubledThings[12][2] = {{483, 484}, {147, 148}, {342, 343}, {355, 356}, {278, 279}, {335, 336}, {109, 110}, {104, 433}, {456, 457},
		{375, 376}, {475, 476}, {169, 170}};

/** The ways out of a cell of the catacombs: direction, bit in SavedVars::mazeMap, name. */
struct MazeWay {
	int direction, bit;
	uint32 name;
};
static const MazeWay kMazeWays[4] = {{1, 8, 0x81940}, {5, 4, 0x81946}, {3, 2, 0x8194C}, {7, 1, 0x81951}};

} // namespace DGate

#endif
