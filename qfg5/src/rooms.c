#include "rooms.h"
#include <stdio.h>

typedef struct { int first, last, dll; } RoomAlias;

/* In the order the engine tests them. */
static const RoomAlias aliases[] = {
	{ 581, 589, 581 }, { 591, 599, 591 }, { 601, 609, 601 }, { 611, 619, 611 }, { 621, 629, 621 },
	{ 260, 269, 260 },
	{ 800, 801, 790 }, { 805, 806, 795 },
	{ 681, 681, 680 }, { 691, 691, 690 },
	{ 701, 705, 700 },
	{ 765, 765, 760 }, { 766, 766, 761 }, { 767, 767, 762 }
};

int qg_room_dll_number(int room) {
	size_t i;
	for (i = 0; i < sizeof(aliases) / sizeof(aliases[0]); i++)
		if (room >= aliases[i].first && room <= aliases[i].last)
			return aliases[i].dll;
	return room;
}

void qg_room_dll_path(int room, char *buf, size_t size) {
	snprintf(buf, size, "WDATA\\ROOMS\\ROOM%03d.DLL", qg_room_dll_number(room));
}
