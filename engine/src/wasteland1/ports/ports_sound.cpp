#include "wasteland1/sound.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {

PORT(queueSound) { queueSound(m, r.a.x); }   // 1CBD3 (far)
PORT(soundTick) { soundTick(m); (void)r; }   // 1CC76 (checked by soundcheck, which compares the speaker)

} // namespace rc
} // namespace wl
