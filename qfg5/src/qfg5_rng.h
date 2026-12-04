/* QfG5's random number generator (QGApp_Random, 0x461120; see docs/classes.md).  The original seeds it from
 * GetTickCount(): A = -tick, B = tick + 1, C = D = 0. */
#ifndef QFG5_RNG_H
#define QFG5_RNG_H

#include <stdint.h>

class QGRandom {
public:
	explicit QGRandom(uint32_t tick = 0) : _a(0u - tick), _b(tick + 1), _c(0), _d(0) {}

	/** Random number in [0, n) */
	uint32_t getRandom(uint32_t n) {
		_a = _a * 0x16DA7C95u + 1;
		_b = 1 - _b * 0x7058C113u;
		_c = _c * 0x562EF535u + 1;
		_d = 1 - _d * 0x44BF19D3u;
		return (((_a + _b + _c + _d) >> 16) * n) >> 16;
	}
	/** Random number in [0, n] */
	uint32_t getRandomInclusive(uint32_t n) { return getRandom(n + 1); }

private:
	uint32_t _a, _b, _c, _d;
};

#endif
