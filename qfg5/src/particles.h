/* The original's particles: a pool of 1024 (g_sys_5687A0, built by sub_49FCF0) and the emitters that fill it.
 *
 * Ported emitters: the bursts (vtable slots +0x00, +0x04), the trails (+0x4C, +0x50) and the nine of the spells (+0x24 to +0x44). Each draws
 * its random numbers in the original's order; tools/particles_check.py compares them with the original's run under an emulator.
 * Update is Particles_Update (0x49FED0), for the kinds of particle these make. Lengths are feet, times milliseconds, the third axis is up. */
#ifndef QFG5_PARTICLES_H
#define QFG5_PARTICLES_H

#include <functional>
#include <stdint.h>
#include <vector>

struct Particle {
	/// How it is drawn: one pixel, opaque; a line from where it was, or a glow that fades from its middle, both added to the picture.
	enum Shape { kDot = 0, kStreak = 1, kGlow = 2 };
	uint8_t shape;
	bool burning;            ///< it burns whoever it flies close to (motion kind 3)
	bool moved;              ///< a streak is not drawn until it has a place it came from
	int32_t lifeMs;
	double colour[3];        ///< 0..1
	double pos[3], vel[3], acc[3], last[3];
	double size;             ///< a glow's radius
	int32_t damage;          ///< burning: 65536ths of a point a millisecond
	int32_t spell;           ///< burning: whose
	uint32_t owner;          ///< burning: which casting of it (the port's)
};

namespace particles {

const size_t kPool = 0x400;

/// A number from 0 to `n`, both included (QGApp slot +0x0C).
typedef std::function<uint32_t(uint32_t n)> Random;
typedef std::vector<Particle> Pool;

/// Blood and spell flashes: count / 2 rounds of two dots and a darker glow, flying apart and falling. `rgb` 0 is the red of blood.
void burst(Pool &pool, const Random &random, const double pos[3], const double *rgb, int count);
/// What trails behind something flying at `vel`: ms / 2 rounds of a dot and a glow, scattered back along the way it came in the last frame.
void trail(Pool &pool, const Random &random, const double pos[3], const double vel[3], double frameMs, const double *rgb, int ms);
/// The cones of Frost Bite (spell 0x18C81) and 0x18D4E: n / 2 rounds of a dot and a glow along `dir`, spread about it.
void cone(Pool &pool, const Random &random, int spell, const double from[3], const double dir[3], int damage, int n);
/// The sprays of the other elemental spells (0x18C96, 0x18D44 to 0x18D4D): from a mouth or a hand along `dir`.
void spray(Pool &pool, const Random &random, int spell, const double from[3], const double dir[3], int damage, int n);
/// Whether `spell` pours as a cone (the others spray).
bool isCone(int spell);

/// A frame: `burn` is shown each burning particle before it moves on.
void update(Pool &pool, uint32_t dt, const std::function<void(const Particle &, uint32_t dt)> &burn);

} // End of namespace particles

#endif
