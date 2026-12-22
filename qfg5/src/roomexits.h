/*
 * The ways out of a room that its own code offers (doors, building entrances): the engine only knows the exit polygons of the region data
 * (rgd.h), everything else is a ChangeRoom in the room DLL.  The tables are read out of the DLLs by tools/room_exits.py.
 */
#ifndef QFG5_ROOMEXITS_H
#define QFG5_ROOMEXITS_H

#include <vector>

struct RoomExit {
	int from;     ///< DLL number of the room left (qgRoomDllNumber)
	int room;     ///< destination; 900 = the world map
	int view;     ///< destination panorama = room * 10 + view
	int entry;    ///< entry point in the destination's region data, -1 if not known
};

enum RoomSpotKind {
	kSpotTrigger,    ///< a type 2 trigger polygon (id = RgdTrigger::id)
	kSpotNoun        ///< a noun acted on (id = noun)
};

/// A spot or noun that is known (from running the room's handler) to lead somewhere.
struct RoomSpot {
	int room;     ///< room number of the view
	RoomSpotKind kind;
	int id;
	RoomExit exit;
};

/// Every destination the code of this room can change to.
std::vector<const RoomExit *> qgRoomExits(int room);
/// Where a trigger spot or noun of this room leads, NULL if nothing is known.
const RoomExit *qgRoomSpot(int room, RoomSpotKind kind, int id);

#endif
