#pragma once
// The game keeps the addresses of some routines in its data tables (map cell classes, fight rounds, command buttons).
// These run the routine for such an address; an address that is in no table is an error.
#include "wasteland1/machine.h"

namespace wl {

bool runClassHandler(Machine &m, uint16_t address, uint8_t x, uint8_t y);      // table ds:AA87; returns CF
void runStepHandler(Machine &m, uint16_t address, uint8_t &x, uint8_t &y);     // table ds:AAB1
void runFightGroupHandler(Machine &m, uint16_t address);                       // ds:46DD
void runButtonHandler(Machine &m, uint16_t address);                           // the tables behind ds:468F

void radiationOrSleep(Machine &m);   // 12750: record text, then the cell changes
void lootList(Machine &m);           // 15280: the things lying on the cell, picked up one by one
bool lootRow(Machine &m, uint8_t index);   // 1549C: a row of that list; true (CF) when empty
void hazardCell(Machine &m);         // 14410: everybody without the protective suit suffers
void matchCellText(Machine &m);      // 16CD0

} // namespace wl
