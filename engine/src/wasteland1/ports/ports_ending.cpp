#include "wasteland1/combat.h"
#include "wasteland1/ending.h"
#include "wasteland1/files.h"
#include "wasteland1/mapcells.h"
#include "wasteland1/ports/port.h"
#include "wasteland1/showview.h"

namespace wl {
namespace rc {

PORT(drawRadiationGauge) { drawRadiationGauge(m); }                                   // 17E42
PORT(useSkillOrder) { useSkillOrder(m, r.a.b.l); r.cf = false; }                       // 13265
PORT(saveShopStock) { saveShopStock(m); }                                             // 18654
PORT(showView) { showView(m, r.a.b.l); }                                              // 12C80
PORT(endingSequence) { r.cf = endingSequence(m); }                                    // 1B4F0
PORT(loadEndingPicture) { loadEndingPicture(m); }                                     // 1B7FE
PORT(drawEndingPortrait) { drawEndingPortrait(m); r.b.x = 0; r.d.x = 0; }             // 10F64
PORT(drawEndingPatch) { drawEndingPatch(m, r.si); r.b.x = 0; r.d.x = 0; }             // 10FA7
PORT(endingWait) { endingWait(m, r.d.x); r.b.x = 0; r.d.x = 0; }                      // 1B735
PORT(endingText) { endingText(m, r.a.b.l); }                                          // 1B7B7
PORT(drawEndingFrame) { drawEndingFrame(m); }                                         // 1B875

} // namespace rc
} // namespace wl
