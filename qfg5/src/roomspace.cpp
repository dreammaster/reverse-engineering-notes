/*
 * Where things are and what time it is, as RoomEngine's rooms ask: QGGame +0x1C8..+0x1EC (clear memory, the clock, distances) and the distance
 * queries of characters (+0xC8, +0xCC of the second base). Positions are three doubles (x and y the ground, z up) at +0x40 of a character, which is
 * +0x30 of the second base; rooms pass pointers to the second base.
 */
#include "roomengine.h"
#include <math.h>

namespace {
enum {
	kPosition = 0x30, kRadius = 0x90,      // from the second base
	kCharPosition = 0x40,
	kGameDay = 0x104
};
const double kHeadHeight = 4.5;
} // End of anonymous namespace

double RoomEngine::distance(uint32_t from, uint32_t to, int axes, double lift) const {
	double sum = 0;
	for (int i = 0; i < axes; i++) {
		const double d = readDouble(from + 8 * i) + (i == 2 ? lift : 0) - readDouble(to + 8 * i);
		sum += d * d;
	}
	return sqrt(sum);
}

void RoomEngine::placeHero(int entry) {
	NavPoint pos;
	double orient = 0;
	int region = 0;
	if (_room && _world->nav().getEntryPoint(entry, &pos, &orient, &region))
		setHeroPosition(pos);
}

void RoomEngine::setHeroPosition(const NavPoint &pos) {
	const uint32_t heroes[2] = {_hero, _player};
	for (int i = 0; i < 2; i++) {
		writeDouble(heroes[i] + kCharPosition, pos.x);
		writeDouble(heroes[i] + kCharPosition + 8, pos.y);
		writeDouble(heroes[i] + kCharPosition + 16, pos.z);
	}
}

/// Distances from a character (its second base).
bool RoomEngine::characterQuery(int offset, uint32_t self, const uint32_t *a) {
	switch (offset) {
	case 0xC8: {   // between the edges of this one and another, along the ground
		const double d = distance(self + kPosition, a[0] + kPosition, 2, 0) - readDouble(self + kRadius) - readDouble(a[0] + kRadius);
		cpu.returnDouble(d > 0 ? d : 0);
		return true;
	}
	case 0xCC:     // to a point, along the ground
		cpu.returnDouble(distance(self + kPosition, a[0], 2, 0));
		return true;
	default:
		return false;
	}
}

bool RoomEngine::spaceQuery(int offset, const uint32_t *a) {
	switch (offset) {
	case 0x1C8:    // clear memory(address, size)
		for (uint32_t i = 0; i < a[1] && i < 0x10000; i++)
			cpu.write8(a[0] + i, 0);
		return true;
	case 0x1D0: {  // GetTime(day, hour, minute, second), any of them null
		const int seconds = (int)timeOfDay();
		const int values[4] = {(int)read32(_game + kGameDay), seconds / 3600, seconds / 60 % 60, seconds % 60};
		for (int i = 0; i < 4; i++)
			if (a[i])
				write32(a[i], (uint32_t)values[i]);
		return true;
	}
	case 0x1D4: {  // SetTime(day, hour, minute, second), negative ones stay
		const int seconds = (int)timeOfDay();
		int values[4] = {(int)read32(_game + kGameDay), seconds / 3600, seconds / 60 % 60, seconds % 60};
		for (int i = 0; i < 4; i++)
			if ((int)a[i] >= 0)
				values[i] = (int)a[i];
		write32(_game + kGameDay, (uint32_t)values[0]);
		setTimeOfDay(values[1] * 3600 + values[2] * 60 + values[3]);
		return true;
	}
	case 0x1E4:    // Distance(object, point, from its head)
		cpu.returnDouble(distance(a[0] + kPosition, a[1], 3, a[2] ? kHeadHeight : 0));
		return true;
	case 0x1E8:    // Distance(object, object)
		cpu.returnDouble(distance(a[0] + kPosition, a[1] + kPosition, 3, 0));
		return true;
	case 0x1EC:    // Distance(point, point)
		cpu.returnDouble(distance(a[0], a[1], 3, 0));
		return true;
	default:
		return false;
	}
}
