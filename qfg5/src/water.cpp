#include "water.h"
#include <math.h>

#include "room_water_data.inc"

static const double kTurn = 16777216.0;   // 24 bits of phase to a wave
static const double kPi = 3.14159265358979323846;

std::vector<const WaterEffect *> qgRoomWater(uint32_t panoId) {
	std::vector<const WaterEffect *> out;
	for (size_t i = 0; i < sizeof kWaterEffects / sizeof kWaterEffects[0]; i++)
		if (kWaterEffects[i].mask / 1000 * 10 + kWaterEffects[i].mask / 100 % 10 == panoId)
			out.push_back(&kWaterEffects[i]);
	return out;
}

WaterRipple::WaterRipple(const GraImage &mask, const WaterEffect &effect) : _frame(mask.frames[0]) {
	const double c = cos(effect.angle), s = sin(effect.angle);
	_stepX = (int)(kTurn / effect.length * c);
	_stepY = (int)(kTurn / effect.length * s);
	_speed = (int)(effect.speed * kTurn);
	for (int i = 0; i < 256; i++) {
		// the engine takes the sine from the particle system's table
		const double wave = effect.height * 65536.0 * sin(2 * kPi * i / 256);
		_waveX[i] = (int)(wave * c);
		_waveY[i] = (int)(wave * s);
	}
}

void WaterRipple::offset(uint32_t ms, int x, int y, int scale, int &dx, int &dy) const {
	const uint32_t phase = ms * (uint32_t)_speed - (uint32_t)(x * _stepX) - (uint32_t)(y * _stepY);
	const int i = (phase >> 16) & 0xFF;
	dx = (_waveX[i] * scale) >> 24;
	dy = (_waveY[i] * scale) >> 24;
}
