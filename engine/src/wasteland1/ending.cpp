#include "wasteland1/ending.h"
#include "wasteland1/character.h"
#include "wasteland1/draw.h"
#include "wasteland1/files.h"
#include "wasteland1/globals.h"
#include "wasteland1/helpers.h"
#include "wasteland1/legacy.h"
#include "wasteland1/mainloop.h"
#include "wasteland1/mapcells.h"
#include "wasteland1/movement.h"
#include "wasteland1/party.h"
#include "wasteland1/pictures.h"
#include "wasteland1/recomp_rt.h"
#include "wasteland1/text.h"

namespace wl {
namespace {

constexpr uint16_t gfxSegment = 0x2AE2;   // IDB seg003: the pictures
// the animation of the end picture: where it is in the script, how long it has waited, and where it repeats from
constexpr uint16_t lastTick = 0xD164, repeatCount = 0xD165, scriptAt = 0xD160, waited = 0xD162, repeatAt = 0xD166,
                   keysEnd = 0xD168, ticksLeft = 0xD16A;
constexpr uint16_t recordId = 0xD170, startGroup = 0xD171, removed = 0xD16F, shifted = 0xD16E, from = 0xD16D, to = 0xD16C;

uint8_t &saved2(Machine &m, uint8_t i) { return m.d8(uint16_t(g::saved2 + i)); }

void stepAnimation(Machine &m) {
	const uint32_t base = uint32_t(gfxSegment) << 4;
	auto word = [&](uint16_t at) { return uint16_t(m.mem[base + at] | (m.mem[base + uint16_t(at + 1)] << 8)); };
	uint16_t at = m.d16(scriptAt);
	const uint16_t count = m.d16(waited);
	if (count != word(at)) {
		m.setD16(waited, uint16_t(count + 1));
	} else {
		if (m.d16(repeatAt) == 0 && --m.d8(repeatCount) == 0) m.setD16(repeatAt, at);
		at = uint16_t(at + 2);
		for (; int16_t(word(at)) > 0; at = uint16_t(at + 6)) drawEndingPatch(m, at);
		m.setD16(waited, 0);
		at = uint16_t(at + 2);
		if (int16_t(word(at)) < 0) at = m.d16(repeatAt);
	}
	m.setD16(scriptAt, at);
}

// the closing texts and the removal of the rangers who stayed behind
void showTexts(Machine &m) {
	for (uint8_t page = 1; page <= 4; ++page) {
		clearBottomArea(m, true);
		endingText(m, page);
		endingWait(m, 150);
	}
}

// every group standing on one of the maps of the final location loses all its members
void removeRangers(Machine &m) {
	m.d8(startGroup) = saved2(m, g::s2::activePartyGroup);
	m.d8(removed) = 0;
	saved2(m, g::s2::activePartyGroup) = 0;
	for (;;) {
		setPartyIndexesPtr(m, saved2(m, g::s2::activePartyGroup));
		const uint8_t map = m.d8(uint16_t(m.d16(g::partyIndexesPtr) + 10));
		if (map >= 0x10 && map < 0x15) {
			drawRosterWindow(m);
			m.d8(uint16_t(g::saved + 0xD0)) = 0;   // the location name
			saved2(m, g::s2::membersInGroup) = countPartyMembers(m, saved2(m, g::s2::activePartyGroup));
			do {
				drawRosterLocation(m, 52);
				setCurrentCharacter(m, 1);
				const uint16_t c = m.d16(g::currentCharacter);
				m.d8(uint16_t(c + pm::con)) = 0;
				m.d8(uint16_t(c + pm::con + 1)) = 0;
				clearBottomArea(m, true);
				endingText(m, 5);
				endingWait(m, 105);
				++m.d8(removed);
				deleteCharacter(m, 1);
			} while (saved2(m, g::s2::membersInGroup) != 0);
			// the group is gone: the ones after it move down
			const uint8_t active = saved2(m, g::s2::activePartyGroup);
			if (active <= m.d8(startGroup) && (active == m.d8(startGroup) || (--m.d8(startGroup) & 0x80))) m.d8(startGroup) = 0xFF;
			if (active != saved2(m, g::s2::totalPartyGroups)) {
				uint8_t group = active;
				do {
					m.d8(shifted) = group;
					setPartyIndexesPtr(m, group);
					m.d8(from) = 27;
					m.d8(to) = 13;
					do {
						const uint16_t record = m.d16(g::partyIndexesPtr);
						m.d8(uint16_t(record + m.d8(to))) = m.d8(uint16_t(record + m.d8(from)));
						--m.d8(from);
					} while (!(--m.d8(to) & 0x80));
					group = uint8_t(m.d8(shifted) + 1);
				} while (group != 4);
			}
			clearPartyGroup(m, 3);
			if (--saved2(m, g::s2::totalPartyGroups) & 0x80) return;
			--saved2(m, g::s2::activePartyGroup);
		}
		const uint8_t next = uint8_t(saved2(m, g::s2::activePartyGroup) + 1);
		if (next > saved2(m, g::s2::totalPartyGroups)) return;
		saved2(m, g::s2::activePartyGroup) = next;
	}
}

} // namespace

void loadEndingPicture(Machine &m) {
	for (bool retry = false;; retry = true) {
		X86Regs x;
		x.dl = 6;   // END.CPA
		x.cf = retry;
		legacy::call(m, 0x1445, x);
		m.setD16(0x92EA, 0x5223);   // the size of the packed block
		if (openPackedBlock(m, true)) break;
	}
	unpack(m, gfxSegment, 0x920, 0x4800);
	openPackedBlock(m, false);
	unpack(m, gfxSegment, 0x5120, 0x3A98);
	X86Regs x;
	legacy::call(m, 0x18C3, x);
	m.setD16(scriptAt, 0x5122);
	m.setD16(waited, 0);
	m.setD16(repeatAt, 0);
	m.d8(repeatCount) = 12;
	// each line of the picture is XORed with the one above
	const uint32_t base = uint32_t(gfxSegment) << 4;
	for (uint16_t i = 0; i != 0x23B8; ++i) {
		const uint32_t above = base + 0x920 + i * 2u, at = above + 144;
		m.mem[at] ^= m.mem[above];
		m.mem[at + 1] ^= m.mem[above + 1];
	}
	drawTitlePicture(m);
}

void endingWait(Machine &m, uint16_t ticks) {
	do {
		m.setD16(ticksLeft, ticks);
		for (;;) {
			const uint8_t key = checkKeypress(m);
			if (m.d8(keysEnd) != 0 && key != 0) return;
			if (m.mem[0x46C] != m.d8(lastTick)) break;
			if (rc::Regs *r = m.sys ? m.sys->current : nullptr) rc::backedge(m, *r, 0xB753);
		}
		m.d8(lastTick) = m.mem[0x46C];
		stepAnimation(m);
		ticks = uint16_t(m.d16(ticksLeft) - 1);
	} while (ticks != 0);
}

void endingText(Machine &m, uint8_t page) {
	setWriteCharacterFn(m);
	const uint16_t bank = m.d16(0x46B0);
	m.setD16(0x46B0, 0xD173);
	showBankTitleText(m, page);
	m.setD16(0x46B0, bank);
}

void drawEndingFrame(Machine &m) {
	m.d8(0x4675) = 39;
	drawCompass(m);
	m.d8(0x4675) = 38;
	m.d8(g::stringXPos) = 0;
	m.d8(0x4674) = 0;
	m.d8(g::stringYPos) = 0;
	drawGameFrame(m, 37, 17);
}

bool endingSequence(Machine &m) {
	saveLocation(m);
	// every character in the roster has now finished the game
	uint8_t id = 1;
	do {
		m.d8(recordId) = id;
		setCurrentRosterCharacter(m, id);
		m.d8(uint16_t(m.d16(g::currentCharacter) + 75)) |= 1;
	} while (++id <= saved2(m, g::s2::field8));

	const uint8_t picture = m.d8(0x46FA), rosterLocOn = m.d8(g::rosterLocOn);
	loadEndingPicture(m);
	m.d8(keysEnd) = 0;
	endingWait(m, 60);
	X86Regs x;
	legacy::call(m, 0x142B, x);   // sound
	endingWait(m, 60);
	m.d8(keysEnd) = 1;
	showTexts(m);
	removeRangers(m);
	m.d8(g::rosterLocOn) = 0;
	drawEndingFrame(m);
	drawEndingPortrait(m);

	m.d8(0x46EE) = 0xFF;
	drawStatusBar(m);
	x = X86Regs();
	legacy::call(m, 0x7E42, x);
	auto page = [&](uint8_t p, uint16_t ticks) {
		clearBottomArea(m, true);
		endingText(m, p);
		endingWait(m, ticks);
	};
	page(9, 400);
	const bool rangers = saved2(m, g::s2::field8) != 0;
	if (rangers) {
		page(7, 400);
		page(8, 400);
	}
	if (!rangers || m.d8(removed) != 0) page(6, 250);

	// back to the map, outside
	m.d8(uint16_t(g::saved + 0xF9)) = 0;
	saved2(m, g::s2::activePartyGroup) = (m.d8(startGroup) & 0x80) ? 0 : m.d8(startGroup);
	m.d8(0x46E0) = 0xFF;
	saved2(m, g::s2::field7) = 0;
	loadLocationMap(m);
	m.d8(0x46B3) = 4;   // the cell change: the entrance is closed
	m.d8(0x46B4) = 2;
	applyCellChange(m, 2, 3);
	saveLocation(m);
	saved2(m, g::s2::membersInGroup) = countPartyMembers(m, saved2(m, g::s2::activePartyGroup));
	const uint16_t record = m.d16(g::partyIndexesPtr);
	m.d8(0x46A6) = m.d8(uint16_t(record + 8));
	saved2(m, 0) = uint8_t(m.d8(0x46A6) - m.d8(0x46A8));
	m.d8(0x46A7) = m.d8(uint16_t(record + 9));
	saved2(m, 1) = uint8_t(m.d8(0x46A7) - m.d8(0x46A9));
	saved2(m, g::s2::field7) = m.d8(uint16_t(record + 10));
	m.d8(g::rosterLocOn) = rosterLocOn;
	m.d8(0x46FA) = picture;
	clearBottomArea(m, false);
	if (saved2(m, g::s2::totalPartyGroups) & 0x80) return false;
	m.d8(0xBF13) = 0xFF;
	m.d8(0x46E0) = 0xFF;
	loadLocationMap(m);
	return true;
}

} // namespace wl
