#include "wasteland1/helpers.h"
#include "wasteland1/buttons.h"
#include "wasteland1/character.h"
#include "wasteland1/combat.h"
#include "wasteland1/combatmenu.h"
#include "wasteland1/globals.h"
#include "wasteland1/legacy.h"
#include "wasteland1/mapcells.h"
#include "wasteland1/party.h"
#include "wasteland1/roster.h"
#include "wasteland1/text.h"
#include "wasteland1/ui.h"

namespace wl {

void startFightIfMonsters(Machine &m) {
	m.d8(0x46DC) = m.d8(0x4655);
	const bool seen = scanForMonsters(m);
	if (m.d8(0x46DF) != 0 || seen) return;

	m.d8(0xA436) = 0;
	m.d8(0xCA64) = 0;
	m.d8(0x71B7) = m.d8(0x4656);
	m.d8(0x4724) = 1;
	// the experience of the seven possible characters, three bytes each, from ds:71B8
	uint8_t at = 1;
	for (uint8_t id = 1; id < 8; ++id) {
		m.d8(0xA435) = id;
		setCurrentRosterCharacter(m, id);
		getMemberExperience(m);
		for (int i = 0; i < 3; ++i) m.d8(uint16_t(0x71B7 + at++)) = m.d8(uint16_t(g::numberValue + i));
	}
	drawRosterHeadersAndMembers(m);
	drawInfoWindow(m);
	runCombat(m);
}

bool runCellClassHandler(Machine &m) {
	XY at = partyMapPosition(m);
	const uint8_t cls = selectCellLocation(m, at.x, at.y);
	const uint16_t handler = m.d16(uint16_t(0xAA87 + uint8_t(cls << 1)));
	m.setD16(0x4661, handler);
	at = partyMapPosition(m);
	X86Regs r;
	r.setAx(handler);
	r.dl = at.x;
	r.bl = at.y;
	legacy::call(m, handler, r);
	return r.cf;
}

void partyMoveStep(Machine &m) {
	XY at = partyMapPosition(m);
	const bool special = selectCellLocation(m, at.x, at.y) == 2 && (actionByte0(m) & 0x80) == 0;
	if (!special)
		while (runCellClassHandler(m)) {}
	m.d8(0xAAD4) = 0;
	at = partyMapPosition(m);
	const Cell cell = cellAt(m, at.x, at.y);
	m.d8(0x4716) = cell.tileClass;
	m.d8(0x4717) = cell.action;
}

void selectBankText(Machine &m) {
	const uint16_t bank = m.d16(0x46B0);
	m.d8(0x4692) = m.d8(bank);
	m.d8(0x4693) = m.d8(uint16_t(bank + 1));
}

void bankTextDecodeInit(Machine &m, uint8_t index) {
	selectBankText(m);
	textDecodeInit(m, index);
}

void showBankTitleText(Machine &m, uint8_t page) {
	selectBankText(m);
	showTitleText(m, page);
}

void writeStringAt(Machine &m, uint8_t x, uint8_t y) {
	setWriteCharacterFn2(m);
	m.d8(g::rectTextX) = x;
	m.d8(g::rectTextY) = y;
	writeString2(m);
}

void writeCharacterAtPosition(Machine &m, uint8_t x, uint8_t y, uint8_t ch) {
	m.d8(g::rectTextX) = x;
	m.d8(g::rectTextY) = y;
	writeCharacter2(m, ch);
}

void clearLineBuffer(Machine &m) {
	for (int i = 0; i < 51; ++i) m.d8(uint16_t(0x71CD + i)) = 0;
}

void clearBottomArea(Machine &m, bool hideMoreButton) {
	if (hideMoreButton) m.d8(0x46FE) = 0;   // 162C7
	m.d8(0x4719) = 1;
	if (m.d8(0x46FE) != 0) moreButton(m);
	saveRectBounds(m);
	const uint8_t keep = m.d8(0x46F7);
	m.d8(0x46F7) = 0;
	m.d8(0x4675) = 38;
	m.d8(0x4674) = 1;
	m.d8(0x4676) = 144;
	m.d8(0x4677) = 192;
	clearRect(m);
	m.d8(0x46FE) = 0;
	m.d8(0x46F7) = keep;
	restoreRectBounds(m);
}

void displayTitleText(Machine &m, uint8_t page) {
	setWriteCharacterFn(m);
	m.setD16(0x4692, 0xA703);
	showTitleText(m, page);
}

void gameButtons(Machine &m) {
	m.setD16(0x468D, 0xAB18);
	m.setD16(0x468F, 0xAB1A);
	m.d8(0x468A) = 0;
	m.d8(0x4688) = 0;
	m.d8(0x4689) = 6;
	drawButtonsRow(m);
}

void writeListedNames(Machine &m) {
	m.d8(0xA595) = 0;
	uint8_t left = 0;
	for (int i = 7; i > 0; --i)
		if (m.d8(uint16_t(0x7115 + i)) != 0) ++left;
	if (left == 0) return;
	m.d8(0xA596) = left;
	for (;;) {
		// 13999: the next listed member
		for (uint8_t at = m.d8(0xA595); at <= m.d8(0x4653); ++at) {
			m.d8(0xA595) = at;
			if (m.d8(uint16_t(0x7115 + at)) == 0) continue;
			++m.d8(0xA595);
			setCurrentCharacter(m, at);
			writeMemberName(m);
			break;
		}
		if (--m.d8(0xA596) == 0) return;
		if (m.d8(0xA596) != 1) {
			writeCharacter(m, ',');
			writeSpace(m);
		} else {
			printMessage(m, 0x2D);   // " and "
		}
	}
}

bool showTargetRow(Machine &m, uint8_t row) {
	const bool nothing = drawTargetRow(m, row);
	m.d8(g::rectTextX) = 1;
	return nothing;
}

void writeRowMarker(Machine &m) {
	setWriteCharacterFn2(m);
	if (m.d8(0x469F) == m.d8(0xB1DC)) writeCharacter2(m, 17);
	const uint8_t x = m.d8(0x4674);
	const uint8_t y = uint8_t(m.d8(0x469F) + m.d8(0x4691));
	writeCharacterAtPosition(m, x, y, 16);
	writeCharacterAtPosition(m, x, y, uint8_t(m.d8(0x469F) + '1'));
	writeCharacter2(m, '>');
	writeCharacter2(m, 3);
	writeSpace(m);
}

void drawRosterLocation(Machine &m, uint8_t picture) {
	m.d8(0x46FB) = 0;
	m.d8(0x46FA) = picture;
	X86Regs r;
	r.al = picture;
	legacy::call(m, 0x84E8, r);   // load the picture
	m.d8(0x46FB) = 1;
	drawRosterLocationFrame(m);
}

void drawRosterLocationFrame(Machine &m) {
	for (;;) {
		drawRosterWindow(m);
		saveRectBounds(m);
		m.d8(g::rectTextX) = 1;
		m.d8(g::rectTextY) = 11;
		do writeCharacter2(m, ' ');
		while (m.d8(g::rectTextX) != 13);
		const uint16_t text = m.d16(g::textString);
		m.setD16(g::textString, 0x7201);
		writeStringAt(m, 1, 12);
		m.setD16(g::textString, text);
		restoreRectBounds(m);
		do {
			X86Regs r;
			r.si = m.d16(0x472D);
			legacy::call(m, 0x002D, r);   // drawRosterLocationImage
			m.d8(0x4727) = 1;
			if (m.d8(0x46FB) == 0) return;
			r = X86Regs{};
			r.al = m.d8(0x46FA);
			legacy::call(m, 0x84E8, r);
			if (!r.cf) break;
		} while (true);
		if ((m.d8(0x4708) & m.d8(0x4727)) != 0) break;
	}
	X86Regs r;
	legacy::call(m, 0x0033, r);   // drawRosterLocationAnim
}

void refreshRosterLocation(Machine &m) {
	if (m.d8(0x46FB) == 0) return;
	X86Regs r;
	r.al = m.d8(0x46FA);
	legacy::call(m, 0x84E8, r);
	if (r.cf) {
		do {
			r = X86Regs{};
			r.si = m.d16(0x472D);
			legacy::call(m, 0x002D, r);
			m.d8(0x4727) = 1;
			if (m.d8(0x46FB) == 0) return;
			r = X86Regs{};
			r.al = m.d8(0x46FA);
			legacy::call(m, 0x84E8, r);
		} while (r.cf);
	}
	if ((m.d8(0x4708) & m.d8(0x4727)) == 0) {
		drawRosterLocationFrame(m);
		return;
	}
	r = X86Regs{};
	legacy::call(m, 0x0033, r);
}
bool runPartyCellHandler(Machine &m, uint8_t al) {
	X86Regs x;
	x.dl = uint8_t(m.d8(0x464E) + m.d8(0x46A8));
	x.bl = uint8_t(m.d8(0x464F) + m.d8(0x46A9));
	m.d8(0xAA49) = x.bl;
	const uint16_t handler = m.d16(uint16_t(0xAAB1 + uint8_t(al << 1)));
	m.setD16(0x4661, handler);
	x.setAx(handler);
	legacy::call(m, handler, x);
	return outsideMap(m, x.dl, m.d8(0xAA49));
}


} // namespace wl
