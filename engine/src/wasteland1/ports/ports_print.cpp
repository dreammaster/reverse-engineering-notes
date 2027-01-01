#include "wasteland1/mainloop.h"
#include "wasteland1/print.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {

PORT(printRoster) { printRoster(m); }                     // 1B170
PORT(printCharacter) { printCharacter(m, r.a.b.l); }      // 1B43C
PORT(printSpaces) { printSpaces(m, r.a.b.l); }            // 1B4B4
PORT(farewell) { farewell(m); }                           // 1C590

} // namespace rc
} // namespace wl
