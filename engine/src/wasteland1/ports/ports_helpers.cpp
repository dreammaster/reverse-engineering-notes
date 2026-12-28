// Adapters for the small routines of helpers.cpp.
#include "wasteland1/mouse.h"
#include "wasteland1/helpers.h"
#include "wasteland1/globals.h"
#include "wasteland1/text.h"
#include "wasteland1/ports/port.h"

namespace wl {
namespace rc {

PORT(startFightIfMonsters) { startFightIfMonsters(m); }                                 // 11CD0
PORT(partyMoveStep) { partyMoveStep(m); }                                               // 163F6
PORT(runCellClassHandler) { r.cf = runCellClassHandler(m); }                            // 16410
PORT(selectBankText) { selectBankText(m); }                                             // 1790B
PORT(bankTextDecodeInit) { bankTextDecodeInit(m, r.a.b.l); }                            // 16D14: al = index
PORT(showBankTitleText) { showBankTitleText(m, r.a.b.l); }                              // 17920: al = page
PORT(writeNumberPadded) { writeNumberPadded(m); }                                       // 17690
PORT(writeSpace) { writeSpace(m); }                                                     // 17852
PORT(writeStringAt) { writeStringAt(m, r.d.b.l, r.b.b.l); }                             // 17868: dl = x, bl = y
PORT(writeCharacterAtPosition) { writeCharacterAtPosition(m, r.d.b.l, r.b.b.l, r.a.b.l); }   // 19DC0
PORT(loadTextPosition) { r.d.b.l = m.d8(g::rectTextX); r.b.b.l = m.d8(g::rectTextY); }  // 1A26C: -> dl = x, bl = y
PORT(clearLineBuffer) { clearLineBuffer(m); r.d.b.l = 51; }                             // 19FF2
PORT(clearBottomArea) { clearBottomArea(m, false); }                                    // 17A6B
PORT(clearBottomAreaNoMore) { clearBottomArea(m, true); }                               // 162C7
PORT(displayTitleText) { displayTitleText(m, r.a.b.l); }                                // 16385: al = page
PORT(gameButtons) { gameButtons(m); }                                                   // 16C7C
PORT(writeListedNames) { writeListedNames(m); }                                         // 1395B
PORT(showTargetRow) { r.cf = showTargetRow(m, r.a.b.l); r.a.b.l = 1; }                 // 1271F: al = row
PORT(writeRowMarker) { writeRowMarker(m); }                                             // 16EE8
PORT(clearRowRegisters) { r.d.x = 0; r.b.x = 0; }                                       // 18D27, 18D2C
PORT(returnNoCarry) { r.cf = false; }                                                   // 17C1C
PORT(drawRosterLocation) { drawRosterLocation(m, r.a.b.l); }                            // 190A8: al = picture
PORT(drawRosterLocationMarked) { drawRosterLocation(m, uint8_t(r.a.b.l | 0x80)); }      // 190A6
PORT(drawRosterLocationFrame) { drawRosterLocationFrame(m); }                           // 190B8
PORT(refreshRosterLocation) { refreshRosterLocation(m); }                               // 190F8
PORT(runPartyCellHandler) { r.cf = runPartyCellHandler(m, r.a.b.l); }                    // 164E0: al = handler
PORT(hoverInfoButtons) { hoverInfoButtons(m); }                                          // 174B7

} // namespace rc

} // namespace wl
