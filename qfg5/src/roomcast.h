/*
 * The characters a room places when it is entered for the first time (tables read from the room DLLs by tools/room_cast.py).
 */
#ifndef QFG5_ROOMCAST_H
#define QFG5_ROOMCAST_H

#include <vector>

struct RoomCharacter {
	int room;     ///< DLL number (qgRoomDllNumber)
	int model;    ///< character id = model number; its animations are model * 100 + n
	int entry;    ///< entry point of the region data: position and facing
	int noun;     ///< noun of the name in message tree 199, 0 if the room gives none
};

std::vector<const RoomCharacter *> qgRoomCast(int room);

#endif
