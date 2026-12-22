/*
 * Room number -> room DLL mapping, from QfG5.exe sub_49EB50 (QGRoomDll_Load).
 *
 * Each room's script code lives in WDATA\ROOMS\ROOMnnn.DLL, which exports a single
 * function, "Constructor".  Several room numbers share one DLL.
 */
#ifndef QFG5_ROOMS_H_API
#define QFG5_ROOMS_H_API

#include <stddef.h>

/* Returns the number nnn of the DLL (ROOMnnn.DLL) that implements 'room'. */
int qgRoomDllNumber(int room);

/* Writes "WDATA\ROOMS\ROOMnnn.DLL" for 'room' into buf (the engine uses a backslash). */
void qgRoomDllPath(int room, char *buf, size_t size);

/* Id of the message tree the room passes to QGGame_SetRoomContext from its Init (the tree that describes the scenery nouns of its panoramas,
   FTR ids), recorded by running each room DLL in the trace host; rooms without a recorded value return the DLL number. */
int qgRoomContextTree(int room);

#endif
