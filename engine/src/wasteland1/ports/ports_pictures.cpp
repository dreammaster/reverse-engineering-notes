#include "wasteland1/pictures.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {

PORT(openPackedBlock) { r.cf = !openPackedBlock(m, r.a.b.l != 0); r.b.x = 0; r.d.x = 0; }   // 11AE8: al = check the header
PORT(unpack) { unpack(m, r.ds, r.d.x, r.c.x); r.b.x = 0; r.d.x = 0; }                       // 11B83: ds:dx, cx = count
PORT(copyStored) { copyStored(m, r.di, r.c.x); }                                             // 11B5C: es:di (= ds), cx = count
PORT(xorDecodePicture) { xorDecodePicture(m); r.b.x = 0; }                                   // 10144
PORT(loadPicture) { r.cf = loadPicture(m, r.a.b.l); }                                        // 184E8
PORT(loadTiles) { loadTiles(m); r.cf = false; r.b.x = 8; r.d.x = 0; }                       // 186B6: bl = 8 tells the caller to draw them

} // namespace rc
} // namespace wl
