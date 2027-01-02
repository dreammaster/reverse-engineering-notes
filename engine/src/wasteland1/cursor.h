#pragma once
// The mouse cursor: drawn into the screen with the pixels under it kept, and taken off again around other drawing.
#include "wasteland1/machine.h"

namespace wl {

void drawMouseCursor(Machine &m);   // 10D4D: cursor ds:8DCD at the mouse position
void eraseMouseCursor(Machine &m);  // 10E02: puts the saved pixels back
void moveMouseCursor(Machine &m);   // 10E45: redraws it where the mouse now is
// 10EBE: takes it off when it is over the text cells [left, right] x pixel lines [top, bottom]
void hideMouseCursor(Machine &m, uint8_t left, uint8_t top, uint8_t right, uint8_t bottom);
void showMouseCursor(Machine &m);   // 10EFA: after a hide

} // namespace wl
