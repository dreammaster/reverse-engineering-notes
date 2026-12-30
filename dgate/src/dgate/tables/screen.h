/* Tables of the original that only the screen needs. */
#ifndef DGATE_TABLES_SCREEN_H
#define DGATE_TABLES_SCREEN_H

#include "common/types.h"
#include "dgate/logic/data.h"

namespace DGate {
namespace Tables {

/** What a verb is called and how many objects it takes. */
struct VerbEntry {
	uint32 name, preposition;        // addresses in the program, 0 = none
	uint8 objects;
	int32 verb;
};
/** Commands that aren't in the menu of the object but make sense. */
struct SpecialCommand {
	int32 verb;
	int16 obj, obj2;
};
/** Rooms that are further apart on the map than others. */
struct MapDistance {
	int16 room, room2;
	uint8 x, y;
};
struct MazeIcon {
	int32 exits, picture;
};
/** In the coordinates of the VGA version. */
struct SmallBox {
	int32 x1, y1, x2, y2;
};
struct StudyStep {
	int32 frame, box;             // until this frame he is there; -1 = he stays
};
struct StudyAnimation {
	int32 picture, count;
};
/** Pictures that follow one after the other; count 0 = none. */
struct Sequence {
	int32 picture, count;
};
struct Talking {
	Sequence loop, before, after;
};
/** How a person in a conversation moves. */
struct Portrait {
	int32 picture;
	uint8 idleCount, talkCount;
	Sequence idle[4];
	Talking talk[4];
	Sequence opening, closing;
};

extern const VerbEntry kVerbs[];
extern const int kVerbCount;
extern const SpecialCommand kSpecialCommands[];
extern const int kSpecialCommandCount;
extern const MapDistance kMapDistances[];
extern const int kMapDistanceCount;
extern const MazeIcon kMazeIcons[8];
/** Where the worker and his snake are in each frame of their animation. */
extern const SmallBox kWorkerBoxes[58], kSnakeBoxes[58];
/** Limbeck's Study: for each animation of the dwarf, where he is and until when. */
extern const StudyStep kStudySteps[10][3];
extern const SmallBox kStudyBoxes[3];
extern const StudyAnimation kStudyAnimations[8];
extern const Portrait kPortraits[];
extern const int kPortraitCount;
/** Texts during which the person doesn't move. */
extern const int kStillTexts[11];

} // namespace Tables
} // namespace DGate

#endif
