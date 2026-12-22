#include "roomcast.h"
#include "rooms.h"
#include <stddef.h>

#include "room_cast_data.inc"

std::vector<const RoomCharacter *> qgRoomCast(int room) {
	const int dll = qgRoomDllNumber(room);
	std::vector<const RoomCharacter *> list;
	for (size_t i = 0; i < sizeof(kRoomCast) / sizeof(kRoomCast[0]); i++)
		if (kRoomCast[i].room == dll)
			list.push_back(&kRoomCast[i]);
	return list;
}
