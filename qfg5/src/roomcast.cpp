#include "roomcast.h"
#include "rooms.h"
#include <stddef.h>

#include "room_cast_data.inc"
#include "room_menu_data.inc"

std::vector<const RoomCharacter *> qgRoomCast(int room) {
	const int dll = qgRoomDllNumber(room);
	std::vector<const RoomCharacter *> list;
	for (size_t i = 0; i < sizeof(kRoomCast) / sizeof(kRoomCast[0]); i++)
		if (kRoomCast[i].room == dll)
			list.push_back(&kRoomCast[i]);
	return list;
}

const RoomMenu *qgRoomMenu(int index) {
	return index >= 0 && index < (int)(sizeof(kRoomMenus) / sizeof(kRoomMenus[0])) ? &kRoomMenus[index] : NULL;
}

const RoomChoice &qgRoomChoice(int index) {
	return kRoomChoices[index];
}
