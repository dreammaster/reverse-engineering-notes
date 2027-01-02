#pragma once
// Small routines of the game logic that the larger ported parts call (names follow what they do).
#include "wasteland1/machine.h"

namespace wl {

// 11CD0 / 11CE7: a fight starts when monsters are in sight and no fight is running: the members' experience is
// remembered for the summary and combat is run
void startFightIfMonsters(Machine &m);
void startFight(Machine &m);   // 11CE7
// 163F6: the party moves: unless the cell ahead takes the move itself, the handler of the cell class is run until it is done
void partyMoveStep(Machine &m);
// 16410: runs the handler of the cell class once; returns its carry flag
bool runCellClassHandler(Machine &m);
// 1790B: the text decoder's table is the one of the current text bank (ds:46B0)
void selectBankText(Machine &m);
// 16D14: message `index` of the current text bank
void bankTextDecodeInit(Machine &m, uint8_t index);
// 17920: title text `page` of the current text bank
void showBankTitleText(Machine &m, uint8_t page);
// 17868: NUL terminated string at column `x`, row `y`, drawn immediately
void writeStringAt(Machine &m, uint8_t x, uint8_t y);
// 19DC0: one character at column `x`, row `y`
void writeCharacterAtPosition(Machine &m, uint8_t x, uint8_t y, uint8_t ch);
// 19FF2: clears the 51 bytes of the line buffer
void clearLineBuffer(Machine &m);
// 162C7 / 17A6B: empties the text area at the bottom of the screen
void clearBottomArea(Machine &m, bool hideMoreButton);
// 16385: title text `page` of the fixed table at ds:A703
void displayTitleText(Machine &m, uint8_t page);
// 16C7C: the row of command buttons below the map
void gameButtons(Machine &m);
// 1395B: the names of the party members listed at ds:7115, joined with commas and "and"
void writeListedNames(Machine &m);
// 1271F: target list row `row`, then the cursor back to column 1; true (CF) when there was nothing to show
bool showTargetRow(Machine &m, uint8_t row);
// 16EE8: the "n>" marker of a roster row, highlighted for the selected one
void writeRowMarker(Machine &m);
// 190A8 / 190B8 / 190F8: the location picture and name in the roster window
void drawRosterLocation(Machine &m, uint8_t picture);
void drawRosterLocationFrame(Machine &m);
void refreshRosterLocation(Machine &m);
// 164E0 (+ 164E8, 164ED): runs cell handler `al` of the table at ds:AAB1 for the party's cell; true when it is off the map
bool runPartyCellHandler(Machine &m, uint8_t al);

} // namespace wl
