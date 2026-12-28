#include "wasteland1/files.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {
namespace {
void clearPair(Regs &r) { r.d.x = 0; r.b.x = 0; }
}

PORT(readBlockHeader) { r.cf = !readBlockHeader(m); clearPair(r); }                       // 119DB
PORT(readEncrypted) { r.cf = !readEncrypted(m, r.d.x, r.c.x); clearPair(r); }             // 11AA3: dx = buffer, cx = count
PORT(writeEncrypted) { writeEncrypted(m, r.d.x, r.c.x); clearPair(r); }                   // 11A10
PORT(decryptLocation) { r.cf = !decryptLocation(m); clearPair(r); }                       // 11A59
PORT(saveGame) { saveGame(m); r.cf = false; }                                             // 18801
PORT(loadSavegame) { loadSavegame(m); r.cf = false; }                                     // 18744
PORT(saveLocation) { saveLocation(m); }                                                   // 183B1
PORT(loadItemDetails) { loadItemDetails(m); }                                             // 185E6
PORT(loadLocation) { loadLocation(m); }                                                   // 1841F

} // namespace rc
} // namespace wl
