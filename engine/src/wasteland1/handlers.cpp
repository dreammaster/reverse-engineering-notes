#include "wasteland1/handlers.h"
#include "wasteland1/buttons.h"
#include "wasteland1/charscreen.h"
#include "wasteland1/sound.h"
#include "wasteland1/mapcells.h"
#include "wasteland1/showview.h"
#include "wasteland1/host.h"
#include "wasteland1/combat.h"
#include "wasteland1/helpers.h"
#include "wasteland1/interact.h"
#include "wasteland1/listmenu.h"
#include "wasteland1/mainloop.h"
#include "wasteland1/menu.h"
#include "wasteland1/party.h"
#include "wasteland1/roster.h"
#include "wasteland1/character.h"
#include "wasteland1/files.h"
#include "wasteland1/shop.h"
#include "wasteland1/text.h"
#include "wasteland1/ui.h"
#include "wasteland1/movement.h"
#include "wasteland1/rules.h"
#include "wasteland1/globals.h"
#include <cstdio>
#include <stdexcept>
#include <string>

namespace wl {
namespace {

constexpr uint16_t record = 0x46AE;   // ds: the record of the map cell being run

[[noreturn]] void unknown(const char *table, uint16_t address) {
	char text[80];
	std::snprintf(text, sizeof text, "unknown %s handler %04X", table, address);
	throw std::runtime_error(text);
}

uint8_t at(Machine &m, uint8_t offset) { return m.d8(uint16_t(m.d16(record) + offset)); }
uint8_t &atRef(Machine &m, uint8_t offset) { return m.d8(uint16_t(m.d16(record) + offset)); }

bool changeCellAtParty(Machine &m, uint8_t index) {   // 169B1
	return changeCellFromLocation(m, index, m.d8(0x46A6), m.d8(0x46A7));
}
void recordText(Machine &m, uint8_t offset) {   // 16D1A
	if (const uint8_t page = at(m, offset)) showBankTitleText(m, page);
}
void itemRecord(Machine &m, uint8_t id) {   // 17AE0: the item details pointer
	m.setD16(0x4694, 0x7A39);
	m.d8(0x469B) = 8;
	m.setD16(0x4665, uint16_t(0x7A39 + id * 8));
}
uint8_t itemKind(Machine &m, uint8_t id) {   // 17AE0, 199F1
	itemRecord(m, id);
	return uint8_t(m.d8(uint16_t(m.d16(0x4665) + 3)) >> 3);
}
void randomizeAt(Machine &m, uint8_t offset) { atRef(m, offset) = Rules(m).random(at(m, offset)); }   // 15441

void rosterEntry(Machine &m) {   // 1C6C3 / 1A42A
	clearRect(m);
	drawRosterFrame(m);
}

} // namespace

void matchCellText(Machine &m) {   // 16CD0: the record lists the messages; which of them depends on where the party is
	uint8_t x, y;
	partyCell(m, x, y);
	const Cell cell = cellAt(m, x, y);
	m.d8(0xB1C1) = cell.tileClass == m.d8(0x4716) && cell.action == m.d8(0x4717) ? 0 : 1;
	uint8_t i = 0, value;
	do {
		m.d8(0xB1C0) = i;
		value = at(m, i);
		if (m.d8(0xB1C1)) showBankTitleText(m, uint8_t(value & 0x7F));
		i = uint8_t(m.d8(0xB1C0) + 1);
	} while (!(value & 0x80));
}

void radiationOrSleep(Machine &m) {
	recordText(m, 0);
	changeCellAtParty(m, 2);
}

bool lootRow(Machine &m, uint8_t index) {   // 1549C
	const uint8_t entry = uint8_t(index * 2);
	m.d8(0xA661) = entry;
	const uint8_t id = uint8_t(at(m, entry) & 0x7F);
	if (id == 0) return true;
	m.d8(0xA660) = id;
	writeRowMarker(m);
	m.d8(g::inverseText) = 0;
	m.d8(0x467F) = 4;
	const uint8_t count = at(m, uint8_t(m.d8(0xA661) + 1));
	m.d8(0x4687) = count;
	if (m.d8(0xA660) == 94)   // money: two bytes
		writeSpaceNumber(m, uint16_t(count | (at(m, uint8_t(m.d8(0xA661) + 2)) << 8)));
	else
		writeNumberShort(m, count);
	writeSpace(m);
	writeItemName(m, m.d8(0xA660));
	return false;
}

void lootList(Machine &m) {   // 15280: the record holds (item, count) pairs from offset 2, ending with FFh
	auto D = [&](uint16_t a) -> uint8_t & { return m.d8(a); };
	D(0x469D) = D(0x469C) = D(0x4721) = 1;
	// first visit: decide what "random" entries hold
	for (uint8_t entry = 2;; entry = uint8_t(D(0xA665) + 2)) {
		D(0xA665) = entry;
		const uint8_t value = at(m, entry);
		if (value == 0xFF) break;
		if (value == 222) {   // money already rolled: one entry, three bytes
			++D(0xA665);
		} else if (value != 0) {
			if (!(value & 0x80)) {
				D(0xA666) = value;
				if (value == 94) {   // money
					atRef(m, entry) = 222;
					randomizeAt(m, uint8_t(entry + 1));
					randomizeAt(m, uint8_t(entry + 2));
					++D(0xA665);
				} else {   // a random item of this kind
					D(0xA664) = value;
					D(0xA663) = 0;
					for (D(0xA662) = 94; D(0xA662) != 0; --D(0xA662))
						if (itemKind(m, D(0xA662)) == D(0xA664)) ++D(0xA663);
					const uint8_t count = D(0xA663);
					if (count == 0) {
						atRef(m, entry) = 0;
					} else {
						D(0xA668) = Rules(m).random(count);
						D(0xA667) = 0;
						for (;;) {
							++D(0xA667);
							if (itemKind(m, D(0xA667)) != D(0xA666)) continue;
							if (--D(0xA668) == 0) break;
						}
						atRef(m, D(0xA665)) = uint8_t(D(0xA667) | 0x80);
					}
				}
			}
			if (value != 94 && (value & 0x80 || D(0xA663) != 0)) {
				const uint8_t next = uint8_t(D(0xA665) + 1);
				const uint8_t n = at(m, next);
				if (n & 0x80) atRef(m, next) = Rules(m).random(uint8_t(n & 0x7F));
			}
		}
		if (at(m, D(0xA665)) != 0) ++D(0x469D);
		++D(0x469C);
		++D(0x4721);
	}

	for (;;) {   // 1534B: who picks up
		drawRosterHeadersAndMembers(m);
		printMessage(m, 16);
		const uint8_t member = pickGroupMember(m, false);
		if (member == 0) {
			refreshMessagesAndMap(m);
			return;
		}
		redrawRosterRow(m, member, 0xFF);
		if (isMemberUnconscious(m, member)) {
			printMessage(m, 17);
			continue;
		}
		bool again = false;   // back to choosing the member
		while (!again) {   // 15372
			setWriteCharacterFn2(m);
			printMessageKeepWriter(m, 19);
			D(0x4699) = 1;
			m.setD16(0x4696, 0x549C);
			pagedListDraw(m);
			for (;;) {   // 15378
				m.setD16(g::buttonMask1, 0x434);
				m.setD16(g::buttonMask2, 0);
				const ListResult picked = pagedListKeys(m);
				if (picked.al == 0xFF) {
					again = true;
					break;
				}
				if (picked.al >= 0xFD) continue;
				const uint8_t entry = uint8_t(picked.al * 2);
				D(0xA665) = entry;
				D(0xA666) = uint8_t(at(m, entry) & 0x7F);
				if (D(0xA666) == 94) {
					D(0x466B) = at(m, uint8_t(entry + 1));
					D(0x466C) = at(m, uint8_t(entry + 2));
					atRef(m, uint8_t(entry + 2)) = 0xFF;
					D(0x466D) = 0;
					addMoneyToMember(m);
					markPickedRow(m);
				} else {
					itemRecord(m, D(0xA666));
					if (findItemById(m, 0) < 0) {   // no room
						D(0x4672) = 15;
						D(0x4673) = 1;
						setWriteCharacterFn2(m);
						printMessageKeepWriter(m, 18);
						delayFrames(m, 7);
						break;   // the list again
					}
					const uint8_t charges = m.d8(uint16_t(m.d16(0x4665) + 4));
					const uint8_t slot = uint8_t(findItemById(m, 0));
					const uint16_t character = m.d16(g::currentCharacter);
					m.d8(uint16_t(character + slot)) = D(0xA666);
					m.d8(uint16_t(character + uint8_t(slot + 1))) = charges;
					markPickedRow(m);
					const uint8_t next = uint8_t(D(0xA665) + 1);
					atRef(m, next) = uint8_t(at(m, next) - 1);
					if (at(m, next) != 0) {
						pagedListDraw(m);
						continue;
					}
				}
				atRef(m, D(0xA665)) = 0;   // 1541F: the entry is used up
				if (--D(0x469D) != 1) {
					pagedListDraw(m);
					continue;
				}
				changeCellAtParty(m, 0);
				refreshMessagesAndMap(m);
				return;
			}
		}
	}
}

void hazardCell(Machine &m) {   // 14410: damage for every member who does not wear item 41
	recordText(m, 0);
	m.d8(0x46EF) = m.d8(0x46F0) = 1;
	uint8_t member = 1;
	do {
		m.d8(0xA5F0) = member;
		setCurrentCharacter(m, member);
		const uint8_t armor = equippedItemOffset(m, pm::armor);
		if (armor == 0 || m.d8(uint16_t(m.d16(g::currentCharacter) + armor)) != 41) {
			uint8_t al;
			Rules(m).setSeed2(Rules(m).sumOfD6(0, at(m, 1), al));
			adjustMemberField(m, m.d8(0xA5F0), 29, 255);
			m.d8(uint16_t(m.d16(g::currentCharacter) + 40)) |= m.d8(0xA5F1);
		}
		member = uint8_t(m.d8(0xA5F0) + 1);
	} while (member <= m.d8(0x4653));
	m.d8(0x46EF) = m.d8(0x46F0) = 0;
	changeCellAtParty(m, 2);
}

bool runClassHandler(Machine &m, uint16_t address, uint8_t x, uint8_t y) {
	switch (address) {
	case 0x6563: return false;
	case 0x6CD0: {
		matchCellText(m);
		return changeCellAtParty(m, uint8_t(m.d8(0xB1C0) + 1));
	}
	case 0x3EC9: {
		uint8_t al = 0;
		return evaluateAction(m, x, y, al);
	}
	case 0x2750: radiationOrSleep(m); return false;
	case 0x5280: lootList(m); return false;
	case 0x2C70:
		showView(m, at(m, 0));
		return changeCellAtParty(m, 1);
	case 0x5160: return askKeyword(m);
	case 0x4410: hazardCell(m); return false;
	case 0x6A10: return enterLocationMove(m, m.d8(0xAAD4));
	case 0x2BD0: applyCellChangeList(m, 0); return false;
	default: unknown("map cell", address);
	}
}

void runStepHandler(Machine &m, uint16_t address, uint8_t &x, uint8_t &y) {
	switch (address) {
	case 0x6508: --y; break;
	case 0x650D: ++y; break;
	case 0x6512: --x; break;
	case 0x6517: ++x; break;
	case 0x8016: outsideMap(m, x, y); break;
	case 0x6510: --y; --x; break;
	case 0x6506: ++x; --y; break;
	case 0x650B: --x; ++y; break;
	case 0x6515: ++y; ++x; break;
	default: unknown("step", address);
	}
}

void runFightGroupHandler(Machine &m, uint16_t address) {
	const uint8_t group = m.d8(0x4654);
	switch (address) {
	case 0x2D3C: partyAttackRound(m, group); break;
	case 0x2780: ambush(m, group); break;
	case 0xAD70: combatRound(m, group); break;
	case 0x2CC0: executeOrders(m, group); break;
	default: unknown("fight", address);
	}
}

void runButtonHandler(Machine &m, uint16_t address) {
	switch (address) {
	case 0x3A80: useButton(m); break;
	case 0x1CE7: startFight(m); break;
	case 0x2AE0: rearrangeParty(m); break;
	case 0x5E77:
		if (m.d8(0x4653) != 1) {
			drawInfoWindow(m);
			splitParty(m);
		}
		break;
	case 0x60A8: cycleGroups(m, false); break;
	case 0xA290:   // SAVE
		printMessage(m, 73);
		if (!askYesLoose(m)) {
			saveGame(m);
			saveLocation(m);
		}
		m.setD16(g::textString, 0xCDF0);   // "Quit game?"
		writeStringAt(m, 0, 0);
		if (askYesNo(m)) throw ExitProgram{0};
		refreshMessagesAndMap(m);
		break;
	case 0x5260:   // the Ranger Center's entrance
		printMessage(m, 1);
		if (askYesLoose(m)) {
			refreshMessagesAndMap(m);
			break;
		}
		saveGame(m);
		saveLocation(m);
		drawRosterHeadersAndMembers(m);   // 1B8AD
		for (uint16_t i = 0; i < 13; ++i) m.d8(uint16_t(0x7201 + i)) = m.d8(uint16_t(0xD515 + i));
		drawRosterLocation(m, 8);
		headquartersPromotions(m, 1);
		break;
	case 0x6330: loadGameData(m); break;
	case 0x632F: case 0xA6F4: break;
	case 0xC6C0: createCharacter(m); rosterEntry(m); break;
	case 0xA427: deleteCharacterMenu(m); rosterEntry(m); break;
	case 0xA32C: leaveRoster(m); break;
	case 0xA25B: moreButtonPressed(m); break;
	// the arrow keys of the exploration screen: a step north, south, west or east
	case 0x6565: case 0x65F0: case 0x65A4: case 0x65CA: case 0x656D: {
		const uint8_t direction = address == 0x6565 ? 0 : address == 0x65F0 ? 1 : address == 0x65A4 ? 2 : address == 0x65CA ? 3 : 4;
		if (tryStep(m, direction) && direction != 4) break;
		queueSound(m, 1);
		randomEncounter(m);
		refreshAfterMove(m);
		break;
	}
	case 0x6C6F:
		if (m.d8(0x46B9) != 0) refreshMessagesAndMap(m);
		else drawRosterHeadersAndMembers(m);
		break;
	// the digit keys of the roster screen: that member's character sheet
	case 0xA3F2: case 0xA3F7: case 0xA3FC: case 0xA401: case 0xA406: case 0xA40B: case 0xA410: {
		const uint8_t member = uint8_t((address - 0xA3F2) / 5 + 1);
		if (member <= m.d8(0x4653)) {
			characterInfo(m, member);
			clearRect(m);
		}
		break;
	}
	default: unknown("button", address);
	}
}

} // namespace wl
