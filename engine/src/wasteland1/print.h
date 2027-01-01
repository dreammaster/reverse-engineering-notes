#pragma once
// The PRINT command: the character sheet of everybody in the roster, one page each, on the printer.
#include "wasteland1/machine.h"

namespace wl {

// 1B170: asks for the paper, then prints; ESC stops, a printer fault is reported
void printRoster(Machine &m);
// 1B43C: one character to the printer; also the text writer while printing (ds:B265)
void printCharacter(Machine &m, uint8_t ch);
// 1B4B4: fills with spaces up to `column` (on the next line when it has been passed)
void printSpaces(Machine &m, uint8_t column);

} // namespace wl
