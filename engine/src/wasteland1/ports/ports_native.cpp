// Adapters for the routines that the game reaches through its data tables or that stood between the C++ code and DOS: they
// exist so that wlrctest can compare them with the original.
#include "wasteland1/ports/port.h"
#include "wasteland1/cursor.h"
#include "wasteland1/diskio.h"
#include "wasteland1/handlers.h"
#include "wasteland1/system.h"
#include "wasteland1/text.h"

namespace wl {
namespace rc {
namespace {
void classHandler(Machine &m, Regs &r, uint16_t address) { r.cf = runClassHandler(m, address, r.d.b.l, r.b.b.l); }
}

PORT(matchCell) { classHandler(m, r, 0x6CD0); }
PORT(recordThenChange) { classHandler(m, r, 0x2750); }
PORT(lootList) { classHandler(m, r, 0x5280); }
PORT(lootRow) { r.cf = lootRow(m, r.a.b.l); }
PORT(viewThenChange) { classHandler(m, r, 0x2C70); }
PORT(hazardCell) { classHandler(m, r, 0x4410); }

PORT(startFight) { runButtonHandler(m, 0x1CE7); }
PORT(splitButton) { runButtonHandler(m, 0x5E77); }
PORT(saveButton) { runButtonHandler(m, 0xA290); }
PORT(centerButton) { runButtonHandler(m, 0x5260); }
PORT(createButton) { runButtonHandler(m, 0xC6C0); }
PORT(deleteButton) { runButtonHandler(m, 0xA427); }

PORT(stepNorth) { runButtonHandler(m, 0x6565); }
PORT(stepSouth) { runButtonHandler(m, 0x65F0); }
PORT(stepWest) { runButtonHandler(m, 0x65A4); }
PORT(stepEast) { runButtonHandler(m, 0x65CA); }
PORT(memberKey) { runButtonHandler(m, 0xA3F7); }
PORT(leaveSheet) { runButtonHandler(m, 0x6C6F); }

PORT(drawMouseCursor) { drawMouseCursor(m); }                                              // 10D4D
PORT(eraseMouseCursor) { eraseMouseCursor(m); }                                            // 10E02
PORT(moveMouseCursor) { moveMouseCursor(m); }                                              // 10E45
PORT(hideMouseCursor) { hideMouseCursor(m, r.b.b.h, r.b.b.l, r.c.b.h, r.c.b.l); }          // 10EBE
PORT(showMouseCursor) { showMouseCursor(m); }                                              // 10EFA
PORT(xorToRight) { xorToRight(m); }                                                        // 106CE
PORT(setVideoMode) { setVideoMode(m, r.a.b.l != 0); }                                      // 1004E
PORT(openGameFile) { openGameFile(m, r.d.b.l, r.cf); r.cf = false; }                       // 11445
PORT(seekGameFile) { seekGameFile(m, uint32_t(r.d.x) | (uint32_t(r.c.x) << 16)); }         // 11534
PORT(readGameFile) { readGameFile(m, r.d.x, r.c.x); }                                      // 115E5
PORT(writeGameFile) { writeGameFile(m, r.d.x, r.c.x); }                                    // 11730
PORT(closeGameFile) { closeGameFile(m); }                                                  // 118C3
PORT(refillReadBuffer) { r.si = refillReadBuffer(m, r.si); }                               // 118D2

} // namespace rc
} // namespace wl
