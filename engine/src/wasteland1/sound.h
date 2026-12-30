#pragma once
// The sound driver (segment 3920h, IDB seg005): four voices that play small programs on the PC speaker. The speaker has
// one tone only, so the first voice with its gate open is heard.
#include "wasteland1/machine.h"

namespace wl {

struct SpeakerState {
	uint16_t divisor;   // of the 1193182 Hz timer (port 42h)
	uint8_t gate;       // bits to put into port 61h: 3 = tone on
};

// 1CBD3: starts effect `effect` on the voices it uses
void queueSound(Machine &m, uint16_t effect);
// 1CC76: advances every voice by one timer interrupt (about 126 Hz) and says what the speaker plays
SpeakerState soundTick(Machine &m);

} // namespace wl
