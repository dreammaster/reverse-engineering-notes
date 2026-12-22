#include "roomexits.h"
#include "rooms.h"
#include <stddef.h>

#include "room_exits_data.inc"

std::vector<const RoomExit *> qgRoomExits(int room) {
	const int dll = qgRoomDllNumber(room);
	std::vector<const RoomExit *> list;
	for (size_t i = 0; i < sizeof(kRoomExits) / sizeof(kRoomExits[0]); i++)
		if (kRoomExits[i].from == dll)
			list.push_back(&kRoomExits[i]);
	return list;
}

const RoomExit *qgRoomSpot(int room, RoomSpotKind kind, int id) {
	for (size_t i = 0; i < sizeof(kRoomSpots) / sizeof(kRoomSpots[0]); i++)
		if (kRoomSpots[i].room == room && kRoomSpots[i].kind == kind && kRoomSpots[i].id == id)
			return &kRoomSpots[i].exit;
	return NULL;
}
