#pragma once
// The "view" of a location: the shops, the roster, the end of the game and the scripted actions of the maps.
#include "wasteland1/machine.h"

namespace wl {

// 12C80: with bit 7 of `view` set, entry view & 7Fh of the table; otherwise the action named by entry `view` of the
// location's table 10h
void showView(Machine &m, uint8_t view);

} // namespace wl
