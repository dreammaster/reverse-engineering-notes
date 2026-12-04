/* roomcheck <game dir>: every room in the engine's room table must resolve to an existing room DLL. */
#include "../rooms.h"
#include "../qfg5_rooms.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
	int i, missing = 0;
	if (argc != 2) {
		fprintf(stderr, "usage: roomcheck <game dir>\n");
		return 2;
	}
	for (i = 0; i < QG_NUM_ROOMS; i++) {
		char rel[64], full[512];
		FILE *f;
		qg_room_dll_path(qgRooms[i].number, rel, sizeof(rel));
		snprintf(full, sizeof(full), "%s\\%s", argv[1], rel);
		f = fopen(full, "rb");
		if (!f) {
			printf("room %d (%s): missing %s\n", qgRooms[i].number, qgRooms[i].name, rel);
			missing++;
		} else
			fclose(f);
	}
	printf("%d rooms, %d missing DLLs\n", QG_NUM_ROOMS, missing);
	return missing != 0;
}
