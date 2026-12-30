#include "wasteland1/sound.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {

PORT(queueSound) { queueSound(m, r.a.x); }   // 1CBD3 (far)
PORT(soundTick) {                             // 1CC76
	const SpeakerState speaker = soundTick(m);
	portOut(m, r, 0x42, uint8_t(speaker.divisor), false);
	portOut(m, r, 0x42, uint8_t(speaker.divisor >> 8), false);
	portOut(m, r, 0x61, uint8_t((portIn(m, r, 0x61, false) & 0xFC) | speaker.gate), false);
}

} // namespace rc
} // namespace wl
