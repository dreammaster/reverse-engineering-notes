/* The original's particles: a pool of 1024 (g_sys_5687A0, built by sub_49FCF0) and the emitters that fill it.
 *
 * All the emitters of the original's vtable (0x50E600) are here: the bursts (slots +0x00, +0x04), the trails (+0x4C, +0x50) and the nine of
 * the spells (+0x24 to +0x44) by name, the rest by slot (emit). Each draws its random numbers in the original's order;
 * tools/particles_check.py compares them with the original's run under an emulator. Update is Particles_Update (0x49FED0). Lengths are feet,
 * times milliseconds, the third axis is up. */
#ifndef QFG5_PARTICLES_H
#define QFG5_PARTICLES_H

#include <functional>
#include <stdint.h>
#include <vector>

struct Particle {
	/// How it is drawn: one pixel, opaque; or added to the picture: a line from where it was, a glow that fades from its middle, a hollow
	/// shell, and the same shell half as wide as it is high.
	enum Shape { kDot = 0, kStreak = 1, kGlow = 2, kRing = 3, kTallRing = 4 };
	/// What moves it besides its velocity and acceleration: nothing, a turn about an axis, a drag across the ground, or (no motion at all,
	/// the original's own use of the field) burning whoever it flies close to.
	enum Motion { kFree = 0, kTurn = 1, kDrag = 2, kBurn = 3 };
	/// How its strength changes: not at all, going out over its last 200 ms, a flash as `phase` runs through flashLevel, or going out
	/// while it grows.
	enum Fade { kSteady = 0, kGoOut = 1, kFlash = 2, kSwell = 3 };
	uint8_t shape, motion, fade;
	bool moved;              ///< a streak is not drawn until it has a place it came from
	int32_t lifeMs;
	int32_t delayMs;         ///< it is neither moved nor drawn until this is used up
	double colour[3];        ///< 0..1
	double pos[3], vel[3], acc[3], last[3];
	double alpha;            ///< how strongly it is drawn: 1 is its colour
	double size;             ///< a glow's or a shell's radius
	double phase;            ///< a shell's sharpness; a flash's place in flashLevel
	double spin, drag;       ///< radians and parts a millisecond
	double centre[3], axis[3]; ///< what a turning one turns about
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

/// The arguments of the emitters below, in the original's order: its vectors, then its numbers.
struct Emit {
	const double *v[3];
	double d[4];
	int n;               ///< the count, or the one whole number
	double frameMs;      ///< how long the last frame took
};
/// The emitter in vtable slot `slot` (+0x08 to +0x20, +0x48, +0x54 to +0x90); false if there is none.
bool emit(Pool &pool, const Random &random, int slot, const Emit &args);

/// One particle on its own, as the spells' casting makes them (inline in QGSpell_Execute and sub_44D4E0): still, and going out while it grows.
void flash(Pool &pool, Particle::Shape shape, const double pos[3], double r, double g, double b, double size, double phase, int lifeMs,
           int delayMs = -1);

/// A Force Bolt that found nothing going out (sub_4B1670): 16 blue glows that scatter and fade.
void fizzle(Pool &pool, const Random &random, const double pos[3]);

/// What fade kFlash multiplies the strength by, at `phase`: 1, up to 11 around 128.
double flashLevel(double phase);
/// The radius of a shell, in units of its size: beyond it nothing is added.
double ringReach(double phase);
/// What a shell adds at `d2`, the squared distance of a line of sight from its middle over its size squared.
double ringWeight(double d2, double phase);

/// A frame: `burn` is shown each burning particle before it moves on.
void update(Pool &pool, uint32_t dt, const std::function<void(const Particle &, uint32_t dt)> &burn);

} // End of namespace particles

#endif
