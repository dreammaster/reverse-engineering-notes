/* The random numbers of the original (rand_ 0x6B299): the same seed must give the same game, or nothing can be compared. */
#ifndef DGATE_RANDOM_H
#define DGATE_RANDOM_H

#include "common/types.h"

namespace DGate {

class Random {
public:
	explicit Random(uint32 seed = 1) : _seed(seed) {}
	void setSeed(uint32 seed) { _seed = seed; }

	/** 0 .. 32767 */
	int next() {
		_seed = _seed * 0x41C64E6D + 0x3039;
		return (_seed >> 16) & 0x7FFF;
	}
	/** 0 .. count - 1, the way the original chooses one of several (random_pick) */
	int next(int count) { return next() % count; }

private:
	uint32 _seed;
};

} // namespace DGate

#endif
