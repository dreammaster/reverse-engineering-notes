#include "rooms.h"
#include <stdio.h>

typedef struct {
	int first, last, dll;
} RoomAlias;

/* In the order the engine tests them. */
static const RoomAlias aliases[] = {
	{ 581, 589, 581 }, { 591, 599, 591 }, { 601, 609, 601 }, { 611, 619, 611 }, { 621, 629, 621 },
	{ 260, 269, 260 },
	{ 800, 801, 790 }, { 805, 806, 795 },
	{ 681, 681, 680 }, { 691, 691, 690 },
	{ 701, 705, 700 },
	{ 765, 765, 760 }, { 766, 766, 761 }, { 767, 767, 762 }
};

int qgRoomDllNumber(int room) {
	size_t i;
	for (i = 0; i < sizeof(aliases) / sizeof(aliases[0]); i++)
		if (room >= aliases[i].first && room <= aliases[i].last)
			return aliases[i].dll;
	return room;
}

void qgRoomDllPath(int room, char *buf, size_t size) {
	snprintf(buf, size, "WDATA\\ROOMS\\ROOM%03d.DLL", qgRoomDllNumber(room));
}

/* DLL number -> SetRoomContext tree (traced rooms from tools/trace_all.sh, four inferred) */
static const struct {
	int dll, tree;
} contextTrees[] = {
	{ 200, 205 }, { 210, 215 }, { 230, 235 }, { 240, 245 }, { 250, 255 }, { 260, 260 },
	{ 270, 275 }, { 280, 285 }, { 290, 295 }, { 300, 305 }, { 310, 315 }, { 320, 325 },
	{ 340, 345 }, { 350, 352 }, { 355, 356 }, { 360, 360 }, { 380, 385 }, { 390, 390 },
	{ 400, 405 }, { 410, 410 }, { 415, 416 }, { 420, 425 }, { 440, 440 }, { 450, 450 },
	{ 460, 465 }, { 470, 470 }, { 480, 485 }, { 500, 500 }, { 510, 510 }, { 520, 525 },
	{ 530, 530 }, { 540, 545 }, { 551, 557 }, { 560, 560 }, { 565, 565 }, { 570, 575 },
	{ 580, 580 }, { 581, 581 }, { 590, 590 }, { 591, 591 }, { 600, 600 }, { 601, 601 },
	{ 610, 610 }, { 611, 611 }, { 620, 620 }, { 621, 621 }, { 680, 681 }, { 690, 690 },
	{ 700, 700 }, { 720, 720 }, { 730, 732 }, { 735, 732 }, { 740, 732 }, { 750, 750 },
	{ 760, 760 }, { 761, 761 }, { 762, 762 }, { 770, 775 }, { 780, 785 }, { 790, 790 },
	{ 791, 791 },
	// rooms whose Init stops in the trace host: chosen by FTR noun coverage (the tree that describes almost all of the room's nouns)
	{ 220, 225 }, { 370, 375 }, { 550, 555 }, { 795, 795 },
};

int qgRoomContextTree(int room) {
	int dll = qgRoomDllNumber(room);
	for (size_t i = 0; i < sizeof(contextTrees) / sizeof(contextTrees[0]); i++)
		if (contextTrees[i].dll == dll)
			return contextTrees[i].tree;
	return dll;
}
