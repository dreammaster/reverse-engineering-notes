#pragma once
// The end of the game: the rangers who were at the final location, the closing texts over the animated end picture and
// the return to the map.
#include "wasteland1/machine.h"

namespace wl {

// 1B4F0 (+ 1B65D): the whole sequence; true when somebody is left, so that the map and messages have to be redrawn
bool endingSequence(Machine &m);
void loadEndingPicture(Machine &m);                  // 1B7FE: END.CPA, shown full screen
void drawEndingPortrait(Machine &m);                 // 10F64: its left part, in the portrait window
void drawEndingPatch(Machine &m, uint16_t record);   // 10FA7: 8 changed pixels of the animation
void endingWait(Machine &m, uint16_t ticks);         // 1B735: animates for `ticks` timer ticks; a key may end it
void endingText(Machine &m, uint8_t page);           // 1B7C9: page of the closing texts
void drawEndingFrame(Machine &m);                    // 1B875

} // namespace wl
