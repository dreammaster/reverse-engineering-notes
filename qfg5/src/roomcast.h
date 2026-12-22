/*
 * The characters a room places when it is entered for the first time (tables read from the room DLLs by tools/room_cast.py).
 */
#ifndef QFG5_ROOMCAST_H
#define QFG5_ROOMCAST_H

#include <stdint.h>
#include <vector>

/// The key of a message line; tree 0 = none.
struct RoomLine {
	int tree, noun, verb, cond;
};

struct RoomCharacter {
	int room;     ///< DLL number (qgRoomDllNumber)
	int model;    ///< character id = model number; its animations are model * 100 + n
	int entry;    ///< entry point of the region data: position and facing
	int noun;     ///< noun of the name in message tree 199, 0 if the room gives none
	int posture;  ///< block of the resting sequence (net message 6)
	int state;    ///< sequence the room starts (PostCmd1B), -1 none
	int block;    ///< its block
	uint32_t wait, active;   ///< fidget timer (net message 7), 0 none
	RoomLine look, talk;     ///< what a click says first
};

std::vector<const RoomCharacter *> qgRoomCast(int room);

#endif
