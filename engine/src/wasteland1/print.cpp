#include "wasteland1/roster.h"
#include "wasteland1/interact.h"
#include "wasteland1/helpers.h"
#include "wasteland1/print.h"
#include "wasteland1/character.h"
#include "wasteland1/globals.h"
#include "wasteland1/mainloop.h"
#include "wasteland1/party.h"
#include "wasteland1/text.h"

namespace wl {
namespace {

// the column, the spaces wanted, the characters left of the current field, whether a field is still being written,
// the lines left of the page, whether the printer failed
constexpr uint16_t column = 0xCF9B, wanted = 0xCF9A, fieldLeft = 0xCF9C, fieldOpen = 0xCF9D, linesLeft = 0xCF9E, failed = 0xCF9F;
constexpr uint16_t rosterId = 0xCFCE, attribAt = 0xCFCF, index = 0xCFD1, itemColumn = 0xCFD2;
constexpr uint16_t attribNames = 0xCFAE, attribOffsets = 0xCF90, statuses = 0xCFC2, sexes = 0xCFA0, nationalities = 0xCFA4;
constexpr uint16_t textWriter = 0xB43C;

void text(Machine &m, uint16_t at) {
	m.setD16(g::textString, at);
	writeString2(m);
}
uint8_t member(Machine &m, uint8_t offset) { return m.d8(uint16_t(m.d16(g::currentCharacter) + offset)); }
bool escape(Machine &m) { return checkKeypress(m) == 27; }

// the rest of an item or skill name is printed whole again
void endField(Machine &m) {
	m.d8(fieldOpen) = 1;
	m.d8(fieldLeft) = 0;
}
// the next of the four columns of the item and skill lists
void nextColumn(Machine &m) {
	const uint8_t at = uint8_t(m.d8(itemColumn) + 20);
	m.d8(itemColumn) = at < 80 ? at : 1;
}
// the equipped weapon or armor: `field` holds its place in the inventory
void printEquipped(Machine &m, uint8_t field) {
	const uint8_t offset = uint8_t(member(m, field) * 2 + pm::items - 2);
	m.d8(fieldLeft) = 20;
	writeItemName(m, member(m, offset));
	endField(m);
}

// one page; false when ESC was pressed
bool printSheet(Machine &m) {
	if (escape(m)) return false;
	m.d8(linesLeft) = 33;
	text(m, 0xCFFD);   // "Name: "
	text(m, m.d16(g::currentCharacter));
	printSpaces(m, 25);
	text(m, 0xD004);   // "Rank: "
	text(m, uint16_t(m.d16(g::currentCharacter) + 0x32));

	m.d8(g::tempTextX) = 3;
	m.setD16(attribAt, 0);
	m.d8(index) = 0;
	do {
		text(m, m.d16(uint16_t(attribNames + m.d16(attribAt))));
		const uint8_t offset = m.d8(uint16_t(attribOffsets + m.d8(index)));
		if (offset == 0) break;
		writeNumberShort(m, member(m, offset));
		m.setD16(attribAt, uint16_t(m.d16(attribAt) + 2));
	} while (++m.d8(index) != 0);

	m.d8(g::tempTextX) = 8;
	writeNumber16(m, uint16_t(member(m, pm::maxCon) | (member(m, pm::maxCon + 1) << 8)));
	printSpaces(m, 18);
	text(m, 0xD054);   // "Con = "
	const uint8_t high = member(m, pm::con + 1);
	if (!(high & 0x80) && (high | member(m, pm::con)) != 0)
		writeNumber16(m, uint16_t(member(m, pm::con) | (high << 8)));
	else
		text(m, m.d16(uint16_t(statuses + getMemberConditionIndex(m) * 2)));
	printSpaces(m, 32);
	text(m, 0xD05B);   // "Money = $"
	getMemberMoney(m);
	writeNumber(m);
	printSpaces(m, 50);
	text(m, 0xD065);   // "Sex: "
	text(m, m.d16(uint16_t(sexes + member(m, pm::sex) * 2)));
	text(m, 0xD079);   // "  Nat: "
	text(m, m.d16(uint16_t(nationalities + member(m, pm::nationality) * 2)));
	text(m, 0xD0A5);   // "Weapon Equipped: "
	printEquipped(m, pm::weapon);
	printSpaces(m, 41);
	text(m, 0xD0B8);   // "Armor Equipped: "
	printEquipped(m, pm::armor);

	text(m, 0xD0C9);   // "Items:"
	m.d8(itemColumn) = 1;
	for (uint8_t at = pm::items; at != pm::inventoryEnd; at = uint8_t(at + 2)) {
		m.d8(index) = at;
		printSpaces(m, m.d8(itemColumn));
		const uint8_t item = member(m, m.d8(index));
		if (item != 0) {
			m.d8(fieldLeft) = 18;
			writeItemName(m, item);
			endField(m);
			nextColumn(m);
		}
		if (escape(m)) return false;
	}

	text(m, 0xD0D3);   // "Level-Skill:"
	m.d8(g::tempTextX) = 3;
	m.d8(itemColumn) = 1;
	for (uint8_t at = pm::skills; at != pm::skillsEnd; at = uint8_t(at + 2)) {
		m.d8(index) = at;
		printSpaces(m, m.d8(itemColumn));
		const uint8_t skill = member(m, m.d8(index));
		if (skill != 0 && skill < 36) {
			writeNumberShort(m, member(m, uint8_t(m.d8(index) + 1)));
			printCharacter(m, '-');
			m.d8(fieldLeft) = 16;
			writeItemText(m, skill);
			endField(m);
			nextColumn(m);
		}
		if (escape(m)) return false;
	}

	do printCharacter(m, 13);
	while (m.d8(linesLeft) != 0);
	return true;
}

} // namespace

void printSpaces(Machine &m, uint8_t to) {
	m.d8(wanted) = to;
	if (to == m.d8(column)) return;
	if (to < m.d8(column)) printCharacter(m, 13);
	while (m.d8(column) != m.d8(wanted)) printCharacter(m, ' ');
}

void printRoster(Machine &m) {
	m.setD16(g::textString, 0xCFD3);   // "Setup printer to the top of form."
	writeString(m);
	m.setD16(g::buttonMask1, 0x400);
	m.setD16(g::buttonMask2, 1);
	bool print = false;
	for (;;) {
		if (waitForKeypress(m)) break;
		const uint8_t key = m.d8(g::lastKey);
		if (key == 13 || key == 32) {
			print = true;
			break;
		}
	}
	if (print) {
		m.setD16(g::buttonMask1, 0);
		m.setD16(g::buttonMask2, 0);
		m.setD16(g::textString, 0xD0FC);   // "Printing in progress. Press ESC to abort."
		writeString(m);
		m.setD16(g::writeCharacterFn, textWriter);
		m.d8(fieldOpen) = 1;
		m.d8(fieldLeft) = 0;
		m.d8(failed) = 0;
		uint8_t id = 1;
		do {
			m.d8(rosterId) = id;
			setCurrentRosterCharacter(m, id);
			if (!printSheet(m) || m.d8(failed) != 0) break;
		} while (++id <= m.d8(uint16_t(g::saved2 + g::s2::field8)));
		if (m.d8(failed) != 0) {
			setWriteCharacterFn(m);
			m.setD16(g::textString, 0xD129);   // "Printer error has occurred."
			writeString(m);
		}
	}
	setWriteCharacterFn(m);
	// the screen is put back twice, as the original does
	for (int i = 0; i < 2; ++i) {
		if (m.d8(0x46B9) != 0) refreshMessagesAndMap(m);
		else {
			drawRosterHeadersAndMembers(m);
		}
	}
}

} // namespace wl
