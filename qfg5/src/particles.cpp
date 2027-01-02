/* The original's particle emitters and update; see particles.h. */
#include "particles.h"
#include <math.h>

namespace particles {
namespace {

const double kStep = 3.14159265358979323846 / 128;     // the circle's table has 256 entries
const double kSpeed = 0.03;                            // a spell's particle, feet a millisecond
const int kBurnEvery = 32;                             // one round in this many carries the damage

/// The next free place of the pool, 0 when it is full.
Particle *alloc(Pool &pool, Particle::Shape shape) {
	if (pool.size() >= kPool)
		return 0;
	Particle p = Particle();
	p.shape = (uint8_t)shape;
	p.delayMs = -1;
	p.alpha = p.size = p.phase = 1.0;
	pool.push_back(p);
	return &pool.back();
}

void colour(Particle &p, double r, double g, double b) {
	p.colour[0] = r;
	p.colour[1] = g;
	p.colour[2] = b;
}

/// Where a spell's particle starts: up to 1.275 times the aim ahead of its source.
void ahead(Particle &p, const Random &random, const double from[3], const double dir[3]) {
	const double r = random(255) * 0.005;
	for (int i = 0; i < 3; i++)
		p.pos[i] = from[i] + dir[i] * r;
}

/// The colours of one family of sprays: the dot, the streak, the small glow and the burning glow.
struct SprayColours {
	int spell;
	double c[4][3];
};
const SprayColours kSprays[] = {
	{0x18C96, {{1, 0.9, 0}, {1, 0.5, 0}, {0.56, 0.42, 0.07}, {0.56, 0.21, 0}}},
	{0x18D47, {{1, 0.9, 0}, {1, 0.5, 0}, {0.56, 0.42, 0.07}, {0.56, 0.21, 0}}},
	{0x18D48, {{0, 0.9, 1}, {0, 0.5, 1}, {0.07, 0.42, 0.56}, {0, 0.21, 0.56}}},
	{0x18D4C, {{0, 0.9, 1}, {0, 0.5, 1}, {0.07, 0.42, 0.56}, {0, 0.21, 0.56}}},
	{0x18D4D, {{0, 1, 0.9}, {0, 1, 0.5}, {0.07, 0.56, 0.42}, {0, 0.56, 0.21}}}
};

/* Slots +0x34 to +0x44: n / 4 rounds of a dot, a streak and two glows, each 30 ft a second the way of `dir` with a little of its own. */
void flames(Pool &pool, const Random &random, const SprayColours &kind, const double from[3], const double dir[3], double scale,
            int damage, int n) {
	for (int i = 0; i < n / 4; i++)
		for (int k = 0; k < 4; k++) {
			Particle *p = alloc(pool, k == 0 ? Particle::kDot : k == 1 ? Particle::kStreak : Particle::kGlow);
			if (!p)
				return;
			ahead(*p, random, from, dir);
			for (int a = 0; a < 3; a++)
				p->vel[a] = dir[a] * scale + ((int)random(255) - 128) * 3e-5;
			p->lifeMs = 1000 + random(511);
			colour(*p, kind.c[k][0], kind.c[k][1], kind.c[k][2]);
			if (k >= 2)
				p->size = 0.1 + random(255) * 0.0008;
			if (k == 3 && i % kBurnEvery == 0) {
				p->motion = Particle::kBurn;
				p->damage = damage;
				p->spell = kind.spell;
			}
		}
}

/* Slot +0x30, the spells 0x18D44 to 0x18D46 (which all burn as the first): n / 2 rounds of a dot and a glow that drop as they fly. */
void drops(Pool &pool, const Random &random, const double from[3], const double dir[3], double scale, int damage, int n) {
	for (int i = 0; i < n / 2; i++)
		for (int k = 0; k < 2; k++) {
			Particle *p = alloc(pool, k ? Particle::kGlow : Particle::kDot);
			if (!p)
				return;
			ahead(*p, random, from, dir);
			for (int a = 0; a < 3; a++)
				p->vel[a] = dir[a] * scale + ((int)random(255) - 128) * 4e-5;
			p->acc[2] = -5e-5;
			p->lifeMs = 1000 + random(511);
			if (!k) {
				colour(*p, 0.2, 1, 0.2);
				continue;
			}
			colour(*p, 0.28, 0.56, 0.07);
			p->size = 0.1 + random(255) * 0.0008;
			if (i % kBurnEvery == 0) {
				p->motion = Particle::kBurn;
				p->damage = damage;
				p->spell = 0x18D44;
			}
		}
}

/* The other emitters: what they share. */

void set(double out[3], double x, double y, double z) {
	out[0] = x;
	out[1] = y;
	out[2] = z;
}

void copy(double out[3], const double in[3]) {
	set(out, in[0], in[1], in[2]);
}

/// One of the circle's 256 directions.
double cosine(uint32_t a) {
	return cos(a * kStep);
}

double sine(uint32_t a) {
	return sin(a * kStep);
}

/// A shade of three quarters to about all of `rgb`, channel by channel.
void shade(Particle &p, const Random &random, const double rgb[3]) {
	for (int a = 0; a < 3; a++)
		p.colour[a] = (0.75 + random(31) * 0.03) * rgb[a];
}

/// Up to 15 steps either way on each axis, the third drawn first.
void jitter(const Random &random, double out[3]) {
	for (int a = 2; a >= 0; a--)
		out[a] = (int)random(31) - 15;
}

/// A velocity any way round and up or down by a quarter turn, at up to 127 times `per`.
void anyWay(Particle &p, const Random &random, double per) {
	const uint32_t turn = random(255), tilt = random(127);
	const double speed = random(127) * per, level = cosine(tilt) * speed;
	set(p.vel, sine(turn) * level, cosine(turn) * level, sine(tilt) * speed);
}

/// Two directions across `dir`, made as cone's are.
void across(const double dir[3], double one[3], double two[3]) {
	const double length = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	const double scale = length > 0 ? 1.0 / length : 0;
	const double x = dir[0] * scale, y = dir[1] * scale, z = dir[2] * scale;
	set(one, y * y - x * z, z * z - x * y, x * x - y * z);
	const double other = sqrt(one[0] * one[0] + one[1] * one[1] + one[2] * one[2]);
	for (int a = 0; a < 3; a++)
		one[a] *= other > 0 ? 1.0 / other : 0;
	set(two, y * one[2] - z * one[1], z * one[0] - x * one[2], x * one[1] - y * one[0]);
}

#define PARTICLE(p, shape) \
	Particle *p = alloc(pool, shape); \
	if (!p) \
		return

/* Slots +0x08 and +0x0C: dots thrown every way, the faster and longer lived the bigger `s`; the first kind falls, upwards if `s` < 0. */
void sparks(Pool &pool, const Random &random, const Emit &e, bool falls) {
	const double s = e.d[0];
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kDot);
		copy(p->pos, e.v[0]);
		anyWay(*p, random, s * 0.000046875);
		if (falls)
			p->acc[2] = s * -0.00001;
		p->lifeMs = 400 - (int)(s * -100) + random(255);
		shade(*p, random, e.v[1]);
	}
}

/* Slot +0x10: sand: brown dots thrown up and around. */
void sand(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kDot);
		copy(p->pos, e.v[0]);
		const uint32_t turn = random(255), tilt = random(127);
		const double speed = random(127) * 0.000046875, level = cosine(tilt) * speed;
		set(p->vel, sine(turn) * level, cosine(turn) * level, (sine(tilt) + 1.0) * speed);
		p->acc[2] = -0.00001;
		p->lifeMs = 500 + random(255);
		colour(*p, 0.52, 0.38, 0.15);
	}
}

/* Slot +0x14: bubbles that rise after a moment, slowing across the ground. */
void bubbles(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kRing);
		double j[3];
		jitter(random, j);
		set(p->pos, e.v[0][0] + j[0] * 0.05, e.v[0][1] + j[1] * 0.05, e.v[0][2] + j[2] * 0.003);
		p->motion = Particle::kDrag;
		set(p->vel, e.v[1][0], e.v[1][1], 0.0009 + random(31) * 0.00003);
		p->drag = 0.003;
		p->lifeMs = 2000 + random(1023);
		p->delayMs = random(127);
		colour(*p, 0, 0.5, 1.0);
		p->size = ((i & 7) + 1) * 0.02;
		p->phase = 2.0;
	}
}

/* Slot +0x18: a few motes that drift straight up for a long while. */
void motes(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kDot);
		const double y = (int)random(31) - 15, x = (int)random(31) - 15;
		set(p->pos, e.v[0][0] + x * 0.02, e.v[0][1] + y * 0.02, e.v[0][2]);
		p->vel[2] = 0.0009 + random(31) * 0.00003;
		p->lifeMs = 10000 + random(2048);
		colour(*p, 0, 1, 1);
	}
}

/* Slot +0x1C: bubbles bursting out every way. */
void froth(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kRing);
		double j[3];
		jitter(random, j);
		set(p->pos, e.v[0][0] + j[0] * 0.05, e.v[0][1] + j[1] * 0.05, e.v[0][2] + j[2] * 0.003);
		anyWay(*p, random, 0.00004);
		p->drag = 0.003;                 // set, but its motion stays none: it is not slowed
		p->acc[2] = 0.000004;
		p->lifeMs = 2000 + random(1023);
		p->delayMs = random(127);
		colour(*p, 0, 0.5, 1.0);
		p->size = ((i & 7) + 1) * 0.02;
		p->phase = 2.0;
	}
}

/* Slot +0x20: a shower of sparks, dots and glows, that falls from where it bursts. */
void shower(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n / 2; i++)
		for (int k = 0; k < 2; k++) {
			PARTICLE(p, k ? Particle::kGlow : Particle::kDot);
			copy(p->pos, e.v[0]);
			const uint32_t turn = random(255);
			const double speed = random(255) * 0.00008;
			const int up = 256 + random(255);
			set(p->vel, sine(turn) * speed, cosine(turn) * speed, up * 0.00008);
			p->acc[2] = -0.00005;
			p->lifeMs = 1000 + random(511);
			if (k)
				p->size = 0.08 + random(255) * 0.0005;
			copy(p->colour, e.v[1]);
		}
}

/// Just behind something flying at `vel`, a little to one side.
void behind(Particle &p, const Random &random, const Emit &e, double spread) {
	double j[3];
	jitter(random, j);
	const double back = random(31) * e.frameMs * 0.03;
	for (int a = 0; a < 3; a++)
		p.pos[a] = e.v[0][a] - e.v[1][a] * back + j[a] * spread;
}

/* Slot +0x48: a thrown thing's wake: glows that go out, sinking slowly. */
void wake(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kGlow);
		behind(*p, random, e, 0.02);
		p->vel[2] = (128 + (int)random(255)) * -0.0000025;
		p->lifeMs = 500 + random(511);
		p->fade = Particle::kGoOut;
		p->size = 0.1 + 0.02 * (i & 3);
		copy(p->colour, e.v[2]);
	}
}

/* Slot +0x54: smoke: a dark glow that goes out and a pale dot, rising. */
void smoke(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n / 2; i++)
		for (int k = 0; k < 2; k++) {
			PARTICLE(p, k ? Particle::kDot : Particle::kGlow);
			behind(*p, random, e, 0.03);
			p->vel[2] = 0.0006;
			p->lifeMs = 400 + random(511);
			const double grey = k ? 0.7 : 0.3;
			colour(*p, grey, grey, grey);
			if (!k) {
				p->fade = Particle::kGoOut;
				p->size = 0.1 + 0.04 * (i & 3);
			}
		}
}

/* Slots +0x58 and +0x5C: dots on a ring about a flight's path, drifting outwards: +0x58 yellow, +0x5C blue to white. */
void coil(Pool &pool, const Random &random, const Emit &e, bool yellow) {
	double one[3], two[3];
	across(e.v[1], one, two);
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kDot);
		const uint32_t turn = random(255);
		const double r = ((int)random(31) - 15) * 0.03;
		const double back = random(255) * e.frameMs * (1.0 / 255);
		for (int a = 0; a < 3; a++) {
			const double out = two[a] * (cosine(turn) * r) + one[a] * (sine(turn) * r);
			p->pos[a] = e.v[0][a] - e.v[1][a] * back + out;
			p->vel[a] = yellow ? 0 : out * 0.01;
		}
		p->lifeMs = 256 + random(255);
		if (yellow) {
			colour(*p, 1.0, 1.0, 0.5);
		} else {
			const double c = random(31);
			colour(*p, 0.25 + c * 0.025, 0.75 + c * 0.0078125, 1.0);
		}
	}
}

/* Slot +0x60: a trail of bubbles and pale blue dots, rising. */
void bubbleWake(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n / 2; i++)
		for (int k = 0; k < 2; k++) {
			PARTICLE(p, k ? Particle::kDot : Particle::kRing);
			behind(*p, random, e, 0.03);
			p->vel[2] = 0.0009 + random(31) * 0.00003;
			p->lifeMs = 1000 + random(511);
			if (k) {
				colour(*p, 0.2, 0.8, 1.0);
				continue;
			}
			colour(*p, 0, 0.5, 1.0);
			p->size = ((i & 7) + 1) * 0.02;
			p->phase = 2.0;
		}
}

/* Slot +0x64: 64 dots that wind about a flight's path: two radii and speeds along and out. */
void vortex(Pool &pool, const Random &random, const Emit &e) {
	double one[3], two[3];
	across(e.v[1], one, two);
	const double *pos = e.v[0], *dir = e.v[1];
	const double length = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	const double unit = length > 0 ? 1.0 / length : 0;
	for (int i = 0; i < 64; i++) {
		PARTICLE(p, Particle::kDot);
		const uint32_t turn = random(255), spoke = random(255);
		const double along = random(255) * e.d[1] * 0.00390625;
		const double radius = along * sine(spoke) + e.d[0];
		for (int a = 0; a < 3; a++) {
			const double out = two[a] * radius * cosine(turn) + one[a] * radius * sine(turn);
			p->pos[a] = pos[a] + out + dir[a] * unit * along * cosine(spoke);
			p->vel[a] = out * e.d[3] + dir[a] * unit * e.d[2];
		}
		p->motion = Particle::kTurn;
		p->lifeMs = 1000 + random(1023);
		colour(*p, 0, 1, 0);
		copy(p->centre, pos);
		copy(p->axis, dir);
		p->spin = 0.003;
	}
}

/* Slot +0x68: 80 streaks flung round a ring standing across the flight `v[1]`, and 20 slow ones with the first of them. */
void splash(Pool &pool, const Random &random, const Emit &e) {
	double side[3] = {e.v[1][1], -e.v[1][0], 0};
	const double length = sqrt(side[0] * side[0] + side[1] * side[1]);
	for (int a = 0; a < 3; a++)
		side[a] *= length > 0 ? 1.0 / length : 0;
	for (int i = 0; i < 80; i++)
		for (int k = 0; k < (i < 20 ? 2 : 1); k++) {
			PARTICLE(p, Particle::kStreak);
			copy(p->pos, e.v[0]);
			const uint32_t turn = random(255);
			const double speed = k ? random(15) * 0.0006 : (random(3) + 24) * 0.0003;
			const double level = speed * sine(turn);
			set(p->vel, level * side[0], level * side[1], speed * cosine(turn));
			p->lifeMs = 500 + random(511);
			copy(p->colour, e.v[2]);
		}
}

const double kMistColours[4][3] = {{0.35, 0.25, 0.1}, {0.3, 0.3, 0.3}, {0.4, 0.3, 0.15}, {0.2, 0.2, 0.2}};

/* Slots +0x6C and +0x70: a whirlwind 13 ft high that widens as it rises: 600 streaks of dust, or 400 rounds of a bubble and a pale blue dot. */
void dustCloud(Pool &pool, const Random &random, const Emit &e, bool bubbly) {
	const double *at = e.v[0];
	for (int i = 0; i < (bubbly ? 400 : 600); i++)
		for (int k = 0; k < (bubbly ? 2 : 1); k++) {
			PARTICLE(p, !bubbly ? Particle::kStreak : k ? Particle::kDot : Particle::kRing);
			const uint32_t turn = random(255);
			const double height = random(511) * 0.025;
			const double r = height * height * random(255) * 0.000082 + 1.2;
			set(p->pos, at[0] + sine(turn) * r, at[1] + cosine(turn) * r, at[2] + height);
			p->motion = Particle::kTurn;
			p->lifeMs = e.n + random(bubbly ? 2047 : 4095);
			p->delayMs = random(1023);
			copy(p->centre, at);
			set(p->axis, 0, 0, 1);
			p->spin = 0.008;
			if (!bubbly) {
				const double *c = kMistColours[random(3)];
				copy(p->colour, c);
			} else if (!k) {
				colour(*p, 0, 0.5, 1.0);
				p->size = ((i & 7) + 1) * 0.02;
				p->phase = 2.0;
			} else {
				colour(*p, 0.2, 0.8, 1.0);
			}
		}
}

const double kEmberColours[4][3] = {{1, 1, 0.5}, {1, 1, 0}, {0.5, 1, 0}, {0, 1, 0}};

/* Slot +0x74: yellow and green drops shaken off something flying at `v[1]`, falling. */
void embers(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		PARTICLE(p, Particle::kDot);
		const uint32_t turn = random(255);
		const double speed = random(255) * 0.00156, up = random(255) * 0.00097;
		set(p->pos, e.v[0][0] + sine(turn) * speed, e.v[0][1] + cosine(turn) * speed, e.v[0][2] + up);
		copy(p->vel, e.v[1]);
		p->vel[2] -= random(255) * 0.000001;
		p->acc[2] = -0.00001;
		p->lifeMs = 500 + random(255);
		copy(p->colour, kEmberColours[i & 3]);
	}
}

/* Slot +0x78: a burst of magic: streaks that circle a column 5 ft across, dots thrown out level, and a ring of 16 glows. */
void whirl(Pool &pool, const Random &random, const Emit &e) {
	const double *at = e.v[0];
	for (int i = 0; i < 128; i++) {
		Particle *p = alloc(pool, Particle::kStreak);
		if (!p)
			return;
		const uint32_t turn = random(255);
		const int up = (int)random(63) - 33;
		set(p->pos, at[0] + sine(turn) * 2.5, at[1] + cosine(turn) * 2.5, at[2] + up * 0.1);
		p->fade = Particle::kGoOut;
		p->motion = Particle::kTurn;
		p->lifeMs = 200 + random(2047);
		copy(p->centre, at);
		set(p->axis, 0, 0, 1);
		p->spin = 0.006;
		shade(*p, random, e.v[1]);

		p = alloc(pool, Particle::kDot);
		if (!p)
			return;
		copy(p->pos, at);
		const uint32_t way = random(255);
		const double speed = random(15) * 0.003;
		set(p->vel, sine(way) * speed, cosine(way) * speed, 0);
		p->lifeMs = 500 + random(511);
		shade(*p, random, e.v[1]);

		if (i >= 16)
			continue;
		p = alloc(pool, Particle::kGlow);
		if (!p)
			return;
		copy(p->pos, at);
		set(p->vel, sine(i * 16) * 0.024, cosine(i * 16) * 0.024, 0);
		p->lifeMs = 1000 + random(255);
		shade(*p, random, e.v[1]);
		p->fade = Particle::kGoOut;
		p->size = 0.2;
	}
}

/* Slot +0x7C: glows and dots that rush in from 7 ft all round. */
void implosion(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < 256; i++) {
		Particle *p = alloc(pool, i < 32 ? Particle::kGlow : Particle::kDot);
		if (!p)
			return;
		const uint32_t turn = random(255), tilt = random(127);
		const double dir[3] = {sine(turn) *cosine(tilt), cosine(turn) *cosine(tilt), sine(tilt)};
		for (int a = 0; a < 3; a++) {
			p->pos[a] = e.v[0][a] + dir[a] * 7.0;
			p->vel[a] = dir[a] * -0.00875;
		}
		p->lifeMs = 800;
		p->delayMs = random(127);
		shade(*p, random, e.v[1]);
		p->size = 0.2;
	}
}

/// A twinkle somewhere in a ball about `at`, `up` above it, sinking. Slots +0x80 and +0x84.
void twinkle(Particle &p, const Random &random, const double at[3], double up) {
	const uint32_t turn = random(255), tilt = random(127);
	const double dir[3] = {sine(turn) *cosine(tilt), cosine(turn) *cosine(tilt), sine(tilt + 48)};
	const double far = random(127);
	for (int a = 0; a < 3; a++)
		p.pos[a] = at[a] + dir[a] * far * 0.01;
	p.pos[2] += up;
	p.pos[2] -= random(255) * 0.015;
	p.vel[2] = -0.0005 - random(31) * 0.0000625;
	p.lifeMs = 800 + random(2047);
	p.delayMs = random(255);
	p.fade = Particle::kFlash;
}

/* Slot +0x80: 200 pale twinkles. */
void glitter(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < 200; i++) {
		Particle *p = alloc(pool, Particle::kDot);
		if (!p)
			return;
		twinkle(*p, random, e.v[0], 0);
		colour(*p, 0.7, 0.7, 0.7);
		p->phase = random(255);
	}
}

/* Slot +0x84: a healing: 250 twinkles, dots and glows, that shower down over someone from 7 ft above their feet. */
void shimmer(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < 250; i++)
		for (int k = 0; k < 2; k++) {
			Particle *p = alloc(pool, k ? Particle::kGlow : Particle::kDot);
			if (!p)
				return;
			twinkle(*p, random, e.v[0], 7.0);
			copy(p->colour, e.v[1]);
			if (k)
				p->size = 0.04 + random(255) * 0.0005;
			p->phase = random(255);
		}
}

const double kBeamColours[4][3] = {{1, 1, 0.1}, {0.5, 1, 0.1}, {0.5, 1, 0.5}, {1, 1, 1}};

/* Slot +0x88: dots all along the line from `v[0]` to `v[1]`, spreading from it. */
void beam(Pool &pool, const Random &random, const Emit &e) {
	double dir[3];
	for (int a = 0; a < 3; a++)
		dir[a] = e.v[1][a] - e.v[0][a];
	const double length = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	for (int a = 0; a < 3; a++)
		dir[a] *= length > 0 ? 1.0 / length : 0;
	double one[3], two[3];
	across(dir, one, two);
	for (int i = 0; i < e.n; i++) {
		Particle *p = alloc(pool, Particle::kDot);
		if (!p)
			return;
		const uint32_t turn = random(255);
		const double far = random(65535) * (length * (1.0 / 65536));
		const double out = random(255) * 0.000008;
		for (int a = 0; a < 3; a++) {
			p->pos[a] = e.v[0][a] + dir[a] * far;
			p->vel[a] = two[a] * (cosine(turn) * out) + one[a] * (sine(turn) * out);
		}
		p->lifeMs = 256 + random(255);
		copy(p->colour, kBeamColours[i & 3]);
	}
}

/* Slot +0x8C: glows that drop from a place. */
void drip(Pool &pool, const Random &random, const Emit &e) {
	for (int i = 0; i < e.n; i++) {
		Particle *p = alloc(pool, Particle::kGlow);
		if (!p)
			return;
		copy(p->pos, e.v[0]);
		p->pos[2] -= random(255) * 0.003;
		p->acc[2] = -0.00003;
		p->lifeMs = 500;
		copy(p->colour, e.v[1]);
		p->size = 0.04 + random(255) * 0.0005;
	}
}

/* Slot +0x90: an explosion: 50 rounds of a red dot, a yellow dot and a brown glow. */
void explosion(Pool &pool, const Random &random, const Emit &e) {
	static const double kColours[3][3] = {{0.8, 0, 0}, {0.8, 0.8, 0.3}, {0.3, 0.1, 0}};
	for (int i = 0; i < 50; i++)
		for (int k = 0; k < 3; k++) {
			Particle *p = alloc(pool, k == 2 ? Particle::kGlow : Particle::kDot);
			if (!p)
				return;
			copy(p->pos, e.v[0]);
			const uint32_t turn = random(255);
			const double speed = random(255) * 0.00004;
			const int rise = (int)random(511) - 256;
			set(p->vel, sine(turn) * speed, cosine(turn) * speed, rise * 0.00004);
			p->acc[2] = -0.00002;
			p->lifeMs = 500 + random(255);
			if (k == 2)
				p->size = 0.08 + random(255) * 0.0005;
			copy(p->colour, kColours[k]);
		}
}

/// Rodrigues' rotation of `v` about the unit vector `k`.
void rotate(double v[3], const double k[3], double angle) {
	const double c = cos(angle), s = sin(angle);
	const double along = (k[0] * v[0] + k[1] * v[1] + k[2] * v[2]) * (1 - c);
	const double cross[3] = {k[1] *v[2] - k[2] *v[1], k[2] *v[0] - k[0] *v[2], k[0] *v[1] - k[1] *v[0]};
	for (int a = 0; a < 3; a++)
		v[a] = v[a] * c + cross[a] * s + k[a] * along;
}

/// One particle's frame, as Particles_Update does it.
void move(Particle &p, uint32_t dt, const std::function<void(const Particle &, uint32_t dt)> &burn) {
	if (p.fade == Particle::kGoOut || p.fade == Particle::kSwell) {
		if (p.lifeMs < 200)
			p.alpha = p.lifeMs * 0.005;
		if (p.fade == Particle::kSwell)
			p.size += 0.025 * dt;
	} else if (p.fade == Particle::kFlash) {
		p.phase += 0.256 * dt;
		p.alpha = particles::flashLevel(p.phase);
	}
	for (int a = 0; a < 3; a++)
		p.last[a] = p.pos[a];
	if (p.motion == Particle::kTurn) {
		const double length = sqrt(p.axis[0] * p.axis[0] + p.axis[1] * p.axis[1] + p.axis[2] * p.axis[2]);
		if (length > 0) {
			const double k[3] = {p.axis[0] / length, p.axis[1] / length, p.axis[2] / length};
			for (int a = 0; a < 3; a++)
				p.pos[a] -= p.centre[a];
			rotate(p.pos, k, p.spin * dt);
			rotate(p.vel, k, p.spin * dt);
			for (int a = 0; a < 3; a++)
				p.pos[a] += p.centre[a];
		}
	} else if (p.motion == Particle::kDrag) {
		for (int a = 0; a < 2; a++)
			p.vel[a] -= p.vel[a] * p.drag * dt;
	} else if (p.motion == Particle::kBurn && burn) {
		burn(p, dt);
	}
	for (int a = 0; a < 3; a++) {
		p.vel[a] += p.acc[a] * dt;
		p.pos[a] += p.vel[a] * dt;
	}
}

} // End of anonymous namespace

void flash(Pool &pool, Particle::Shape shape, const double pos[3], double r, double g, double b, double size, double phase, int lifeMs,
           int delayMs) {
	Particle *p = alloc(pool, shape);
	if (!p)
		return;
	copy(p->pos, pos);
	colour(*p, r, g, b);
	p->size = size;
	p->phase = phase;
	p->lifeMs = lifeMs;
	p->delayMs = delayMs;
	p->fade = Particle::kSwell;
}

double flashLevel(double phase) {
	const double x = ((int)phase & 0xFF) * (1.0 / 128) - 1.0;
	return 1.0 + 10.0 * exp(-100.0 * x * x);
}

double ringReach(double phase) {
	const double r2 = 0.5 + 1.0 / phase;
	return r2 > 0 ? sqrt(r2) : 0;
}

double ringWeight(double d2, double phase) {
	const double v = fabs(d2 - 0.5) * phase;
	return v < 1 ? 1 - v : 0;
}

bool emit(Pool &pool, const Random &random, int slot, const Emit &e) {
	switch (slot) {
	case 0x08:
		sparks(pool, random, e, true);
		break;
	case 0x0C:
		sparks(pool, random, e, false);
		break;
	case 0x10:
		sand(pool, random, e);
		break;
	case 0x14:
		bubbles(pool, random, e);
		break;
	case 0x18:
		motes(pool, random, e);
		break;
	case 0x1C:
		froth(pool, random, e);
		break;
	case 0x20:
		shower(pool, random, e);
		break;
	case 0x48:
		wake(pool, random, e);
		break;
	case 0x54:
		smoke(pool, random, e);
		break;
	case 0x58:
		coil(pool, random, e, true);
		break;
	case 0x5C:
		coil(pool, random, e, false);
		break;
	case 0x60:
		bubbleWake(pool, random, e);
		break;
	case 0x64:
		vortex(pool, random, e);
		break;
	case 0x68:
		splash(pool, random, e);
		break;
	case 0x6C:
		dustCloud(pool, random, e, false);
		break;
	case 0x70:
		dustCloud(pool, random, e, true);
		break;
	case 0x74:
		embers(pool, random, e);
		break;
	case 0x78:
		whirl(pool, random, e);
		break;
	case 0x7C:
		implosion(pool, random, e);
		break;
	case 0x80:
		glitter(pool, random, e);
		break;
	case 0x84:
		shimmer(pool, random, e);
		break;
	case 0x88:
		beam(pool, random, e);
		break;
	case 0x8C:
		drip(pool, random, e);
		break;
	case 0x90:
		explosion(pool, random, e);
		break;
	default:
		return false;
	}
	return true;
}

void fizzle(Pool &pool, const Random &random, const double pos[3]) {
	for (int i = 0; i < 16; i++) {
		Particle *p = alloc(pool, Particle::kGlow);
		if (!p)
			return;
		copy(p->pos, pos);
		const uint32_t turn = random(255), tilt = random(127);
		const double level = cosine(tilt) * 0.01;
		set(p->vel, sine(turn) * level, cosine(turn) * level, sine(tilt) * 0.01);
		p->lifeMs = 600 + random(255);
		p->fade = Particle::kGoOut;
		p->size = 0.15;
		colour(*p, 0.3, 0.8, 1.0);
	}
}

void burst(Pool &pool, const Random &random, const double pos[3], const double *rgb, int count) {
	static const double kRed[3] = {0.8, 0.0, 0.0};
	const double *c = rgb ? rgb : kRed;
	for (int i = 0; i < count / 2; i++)
		for (int k = 0; k < 3; k++) {
			Particle *p = alloc(pool, k == 2 ? Particle::kGlow : Particle::kDot);
			if (!p)
				return;
			const double turn = random(255) * kStep, speed = random(255) * 4e-5;
			const double rise = ((int)random(511) - 256) * 4e-5;
			for (int a = 0; a < 3; a++)
				p->pos[a] = pos[a];
			p->vel[0] = sin(turn) * speed;
			p->vel[1] = cos(turn) * speed;
			p->vel[2] = rise;
			p->acc[2] = -2e-5;
			p->lifeMs = 500 + random(255);
			const double dim = k == 2 ? 0.375 : 1.0;
			colour(*p, c[0] * dim, c[1] * dim, c[2] * dim);
			if (k == 2)
				p->size = 0.08 + random(255) * 0.0005;
		}
}

void trail(Pool &pool, const Random &random, const double pos[3], const double vel[3], double frameMs, const double *rgb, int ms) {
	static const double kRed[3] = {0.8, 0.0, 0.0};
	const double *c = rgb ? rgb : kRed;
	for (int i = 0; i < ms / 2; i++)
		for (int k = 0; k < 2; k++) {
			Particle *p = alloc(pool, k ? Particle::kGlow : Particle::kDot);
			if (!p)
				return;
			double jitter[3];
			for (int a = 2; a >= 0; a--)
				jitter[a] = ((int)random(31) - 15) * 0.02;
			const double back = random(31) * frameMs * 0.03;
			for (int a = 0; a < 3; a++)
				p->pos[a] = pos[a] - vel[a] * back + jitter[a];
			p->vel[2] = -0.001;
			p->lifeMs = 160 + random(511);
			const double dim = k ? 0.375 : 1.0;
			colour(*p, c[0] * dim, c[1] * dim, c[2] * dim);
			if (k)
				p->size = 0.08 + random(255) * 0.0005;
		}
}

bool isCone(int spell) {
	return spell == 0x18C81 || spell == 0x18D4E;
}

/* Slots +0x24 and +0x2C: the two "perpendiculars" are not quite that and vanish along the diagonal; kept as they are. */
void cone(Pool &pool, const Random &random, int spell, const double from[3], const double dir[3], int damage, int n) {
	const double x = dir[0], y = dir[1], z = dir[2];
	const double one[3] = {y *y - x * z, z *z - x * y, x *x - y * z};
	const double two[3] = {y *one[2] - z *one[1], z *one[0] - x *one[2], x *one[1] - y *one[0]};
	const bool fire = spell == 0x18D4E;
	for (int i = 0; i < n / 2; i++)
		for (int k = 0; k < 2; k++) {
			Particle *p = alloc(pool, k ? Particle::kGlow : Particle::kDot);
			if (!p)
				return;
			ahead(*p, random, from, dir);
			const double turn = random(255) * kStep, out = random(255) * 0.001;
			for (int a = 0; a < 3; a++)
				p->vel[a] = (dir[a] + two[a] * out * cos(turn) + one[a] * out * sin(turn)) * kSpeed;
			p->lifeMs = 1000 + random(511);
			if (!k) {
				colour(*p, 1, 1, fire ? 0 : 1);
				continue;
			}
			colour(*p, fire ? 0.7 : 0.42, fire ? 0.21 : 0.56, fire ? 0 : 0.7);
			p->size = 0.08 + random(255) * 0.0005;
			if (i % kBurnEvery == 0) {
				p->motion = Particle::kBurn;
				p->damage = damage;
				p->spell = spell;
			}
		}
}

void spray(Pool &pool, const Random &random, int spell, const double from[3], const double dir[3], int damage, int n) {
	const double length = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	const double scale = length > 0 ? kSpeed / length : 0;
	for (const SprayColours &kind : kSprays)
		if (kind.spell == spell) {
			flames(pool, random, kind, from, dir, scale, damage, n);
			return;
		}
	if (spell >= 0x18D44 && spell <= 0x18D46)
		drops(pool, random, from, dir, scale, damage, n);
}

void update(Pool &pool, uint32_t dt, const std::function<void(const Particle &, uint32_t dt)> &burn) {
	size_t kept = 0;
	for (size_t i = 0; i < pool.size(); i++) {
		Particle &p = pool[i];
		p.lifeMs -= (int32_t)dt;
		p.delayMs -= (int32_t)dt;
		if (p.lifeMs < 0)
			continue;
		if (p.delayMs < 0) {
			move(p, dt, burn);
			p.moved = true;
		}
		pool[kept++] = p;
	}
	pool.resize(kept);
}

} // End of namespace particles
