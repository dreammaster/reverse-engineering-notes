/*
 * Rippling water: what the rooms create with NewQGEffect (game slot +0x200; the class at sub_440FA0, drawn by sub_441290). A mask graphic says how
 * strongly each panorama pixel moves: the pixel is fetched from up to `height` pixels away, following sine waves of `length` pixels that run in
 * direction `angle`, and the movement shrinks with distance. The effects of the rooms are tables read by tools/room_water.py.
 */
#ifndef QFG5_WATER_H
#define QFG5_WATER_H

#include "gfx.h"
#include <stdint.h>
#include <vector>

struct WaterEffect {
	uint32_t mask;   ///< GRA id of the mask: set * 1000 + 100 * view + k
	double angle;    ///< radians
	double height;   ///< pixels
	double length;   ///< pixels
	double speed;    ///< waves per millisecond
};

/// The effects of one panorama view.
std::vector<const WaterEffect *> qgRoomWater(uint32_t panoId);

/// One effect ready to draw.
class WaterRipple {
public:
	/// `mask` is decoded column-major, as room graphics are.
	WaterRipple(const GraImage &mask, const WaterEffect &effect);

	/// Position in the panorama (header coordinates) and size of the mask.
	const GraFrame &frame() const {
		return _frame;
	}
	/// 0 where nothing moves.
	uint8_t strength(int x, int y) const {
		return _frame.subs[0][(size_t)y * _frame.w + x];
	}
	/// Where the mask pixel (x, y) is fetched from at time `ms`, relative to itself. `scale` 0..255 is the strength after distance.
	void offset(uint32_t ms, int x, int y, int scale, int &dx, int &dy) const;

private:
	GraFrame _frame;
	int _stepX, _stepY;      ///< phase per pixel, 24 bits to a wave
	int _speed;              ///< phase per millisecond
	int _waveX[256], _waveY[256];
};

#endif
