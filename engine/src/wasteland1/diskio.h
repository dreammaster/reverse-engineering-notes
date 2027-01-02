#pragma once
// The game's file layer on top of the host files: the file table of GAME / ALLPICS / ALLHTDS / END.CPA and the read
// buffer of the picture loader. Only the hard disk installation of the original is kept (no raw floppy sectors).
#include "wasteland1/machine.h"

namespace wl {

// 11445: opens file `number` of the table at ds:92AA (0 ALLPICS, 1 GAME, 2 ALLHTDS, 6 END.CPA; 3..5 on the second disk).
// `retry` means the file did not hold what was expected, which is an error here
void openGameFile(Machine &m, uint8_t number, bool retry);
void seekGameFile(Machine &m, uint32_t distance);                 // 11534: from the current position
void readGameFile(Machine &m, uint16_t buffer, uint16_t count);   // 115E5: to ds:buffer
void writeGameFile(Machine &m, uint16_t buffer, uint16_t count);  // 11730: from ds:buffer
void closeGameFile(Machine &m);                                   // 118C3
// 118D2: when the read buffer is used up up to `at`, reads the next part; returns where reading goes on
uint16_t refillReadBuffer(Machine &m, uint16_t at);

} // namespace wl
