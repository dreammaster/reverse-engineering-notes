#include "wasteland1/draw.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {
namespace {
void clearPair(Regs &r) { r.b.x = 0; r.d.x = 0; }
}

PORT(convertTiles) { if (r.b.b.l == 0) return; convertTiles(m); clearPair(r); }        // 10088
PORT(drawTitlePicture) { drawTitlePicture(m); clearPair(r); }                          // 10F12
PORT(drawLocationPicture) { drawLocationPicture(m, r.si); clearPair(r); }              // 10A1A
PORT(setupAnimation) { setupAnimation(m, r.a.b.l); clearPair(r); }                     // 10A7A
PORT(animateLocation) { animateLocation(m); clearPair(r); }                            // 10B11
PORT(drawTile) { drawTile(m, r.a.b.l); clearPair(r); }                                 // 10156
PORT(drawSprite) { drawSprite(m, r.a.b.l, r.a.b.h); clearPair(r); }                    // 1029B
PORT(swapTiles) { swapTiles(m, r.a.b.l, r.c.b.l); clearPair(r); }                       // 10C5A
PORT(scrollMapLeft) { scrollMapLeft(m); clearPair(r); }                                // 108A3
PORT(scrollMapRight) { scrollMapRight(m); clearPair(r); }                              // 108FF
PORT(scrollMapUp) { scrollMapUp(m); clearPair(r); }                                    // 1095D
PORT(scrollMapDown) { scrollMapDown(m); clearPair(r); }                                // 109BC

} // namespace rc
} // namespace wl
