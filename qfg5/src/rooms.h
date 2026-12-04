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
int qg_room_dll_number(int room);

/* Writes "WDATA\ROOMS\ROOMnnn.DLL" for 'room' into buf (the engine uses a backslash). */
void qg_room_dll_path(int room, char *buf, size_t size);

#endif
