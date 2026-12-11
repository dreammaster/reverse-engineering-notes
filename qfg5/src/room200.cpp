#include "room200.h"

static const double kOpenAt = 23400.0;    // 06:30
static const double kCloseAt = 64800.0;   // 18:00

static bool isClosedAt(double t) {
	return t < kOpenAt || t >= kCloseAt;
}

void Room200Market::init(Game &game) {
	static const uint32_t ids[3] = {200098, 200099, 200097};
	for (int i = 0; i < 3; i++) {
		_gfx[i] = game.newGraphic(ids[i]);
		game.viewAddGraphic(_gfx[i]);
	}
	static const int objs[4][2] = {{0x24, 4}, {0x25, 3}, {0x26, 0x16}, {0x27, 1}};   // object id, nav entry slot (NewCharacterD4 args in Room200)
	for (int i = 0; i < 4; i++) {
		_npc[i] = game.spawnActor(objs[i][0], objs[i][1]);
		game.setActorPresent(_npc[i], false);
	}
	_created = true;
	apply(game, isClosedAt(game.timeOfDay()));
}

void Room200Market::update(Game &game) {
	if (!_created)
		return;
	bool c = isClosedAt(game.timeOfDay());
	if (c != _closed)
		apply(game, c);
}

uint32_t Room200Market::metBit(int index) {
	// Init order of the NPC blocks: 0x25 -> 0x1000000, 0x26 -> 0x2000000, 0x24 -> 0x4000000, 0x27 -> 0x8000000 (index = object - 0x24)
	static const uint32_t bits[4] = {0x4000000, 0x1000000, 0x2000000, 0x8000000};
	return bits[index & 3];
}

void Room200Market::met(Game &game, int index) {
	if (index >= 0 && index < 4)
		game.setSessionFlagsAC(metBit(index), true);
}

void Room200Market::dismiss(Game &game, int index) {
	if (index >= 0 && index < 4) {
		game.deleteActor(_npc[index]);
		_npc[index] = 0;
	}
}

void Room200Market::apply(Game &game, bool closed) {
	static const int kStallRegions[] = {0x32, 0x0E, 0x33, 0x34, 0x14, 0x42, 0x4F};
	_closed = closed;
	for (int i = 0; i < 4; i++) {
		// Vendors are out only during opening hours and are spawned once per visit, unless already met (bit set in QGGame+0xAC, not cleared again)
		if (closed) {
			game.setActorPresent(_npc[i], false);
			_spawned[i] = false;
		} else if (!_spawned[i] && !(game.sessionFlagsAC() & 0x800000) && !(game.sessionFlagsAC() & metBit(i))) {
			_spawned[i] = true;
			game.setActorPresent(_npc[i], true);
		}
	}
	for (int i = 0; i < 3; i++)
		game.graphicDraw(_gfx[i], closed);
	if (closed) {
		for (size_t i = 0; i < sizeof(kStallRegions) / sizeof(kStallRegions[0]); i++)
			game.setRegionState(kStallRegions[i], 1);
	} else {
		for (size_t i = 0; i < sizeof(kStallRegions) / sizeof(kStallRegions[0]); i++)
			game.setRegionState(kStallRegions[i], 0);
		game.setRegionState(0x50, 0);
		game.setRegionState(0x51, 0);
	}
}
