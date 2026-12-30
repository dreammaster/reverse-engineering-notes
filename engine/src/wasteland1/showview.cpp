#include "wasteland1/showview.h"
#include "wasteland1/sound.h"
#include "wasteland1/actions.h"
#include "wasteland1/draw.h"
#include "wasteland1/ending.h"
#include "wasteland1/legacy.h"
#include "wasteland1/mainloop.h"
#include "wasteland1/mapcells.h"
#include "wasteland1/shop.h"
#include <stdexcept>

namespace wl {
namespace {

using namespace actions;

// A handler returns the original's carry flag: the map and the messages have to be redrawn
using Handler = bool (*)(Machine &);

template <void (*F)(Machine &)> bool act(Machine &m) {
	F(m);
	return false;
}
bool roster(Machine &m) { rosterView(m); return false; }
bool ending(Machine &m) { return endingSequence(m); }
bool nothing(Machine &) { return false; }                           // 1A7E7
bool yes(Machine &) { return true; }                                // 1AA3D
bool clockView(Machine &m) { showTime(m); return true; }                 // 1A7E8
bool sound(Machine &m) {                                            // 1A9B9
	queueSound(m, 7);
	return false;
}
bool exchangeTiles(Machine &m) {                                    // 1A515
	const uint16_t record = m.d16(0x46AE);
	swapTiles(m, m.d8(uint16_t(record + 3)), m.d8(uint16_t(record + 4)));
	return false;
}
bool swapRecords(Machine &m) {                                      // 1A5C3: copies one action record over another
	const uint16_t record = m.d16(0x46AE);
	m.d8(0xCF32) = m.d8(uint16_t(record + 3));
	m.d8(0xCF33) = m.d8(uint16_t(record + 4));
	selectLocationRecord(m, 3, m.d8(0xCF32));
	m.setD16(0x4663, m.d16(0x46AE));
	selectLocationRecord(m, 3, m.d8(0xCF33));
	for (int i = 11; i >= 0; --i) m.d8(uint16_t(m.d16(0x46AE) + i)) = m.d8(uint16_t(m.d16(0x4663) + i));
	// the original pops its return address over the low byte of the pointer it had restored
	m.setD16(0x46AE, uint16_t((record & 0xFF00) | 0xB0));
	return false;
}

// ds:A4E0: five entries for views with bit 7 set, then the actions
constexpr Handler handlers[] = {
	doctorShop,
	generalStore,
	skillSchool,
	roster,
	ending,
	act<branchIfOtherPartyAt>,
	act<branchIfFirstUnconscious>,
	exchangeTiles,
	act<branchByDayTime>,
	act<stashFirstMember>,
	swapRecords,
	act<copyActionChain>,
	act<branchIfItemOrDrop>,
	act<patchJumpAction9>,
	act<patchJumpActionShort>,
	act<afflictSelected>,
	act<afflictFirst>,
	act<afflictAll>,
	nothing,
	clockView,
	act<branchIfPartyAt>,
	act<toggleSex>,
	act<afflictRoster>,
	act<decrement31>,
	act<increment2F_2>,
	act<decrement32>,
	act<decrement2F_2>,
	act<increment32>,
	act<increment31Max0B>,
	act<increment31Max0C>,
	act<increment31Max11>,
	sound,
	act<set2F_14>,
	act<increment2F_10>,
	act<setTable3Byte9Range10_21>,
	act<setTable3Byte9At22>,
	yes,
	act<setTable3Params0_1D>,
	act<setTable3Byte9To1Range21_28>,
	act<patchJumpAction9>,
	act<restartClock>,
	act<checkGateCells>,
	act<patchJumpActionF>,
	act<setTable3Byte9Range0_9>,
	act<recruitAfterTime>,
	act<set2F_0>,
	act<set2F_1E>,
	act<set2F_64>,
	act<branchIfItemListed>,
};

} // namespace

void showView(Machine &m, uint8_t view) {
	size_t entry = view & 0x7F;
	if (!(view & 0x80)) {
		const uint16_t record = m.d16(0x46AE);
		selectLocationRecord(m, 0x10, view);
		entry = 5 + size_t(m.d16(0x46AE));
		m.setD16(0x46AE, record);
	}
	if (entry >= sizeof(handlers) / sizeof(handlers[0])) throw std::runtime_error("unknown view");
	if (handlers[entry](m)) refreshMessagesAndMap(m);
}

} // namespace wl
