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
	p.size = 1.0;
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
				p->burning = true;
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
				p->burning = true;
				p->damage = damage;
				p->spell = 0x18D44;
			}
		}
}

} // End of anonymous namespace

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
				p->burning = true;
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
		if (p.lifeMs < 0)
			continue;
		if (p.burning && burn)
			burn(p, dt);
		for (int a = 0; a < 3; a++) {
			p.last[a] = p.pos[a];
			p.vel[a] += p.acc[a] * dt;
			p.pos[a] += p.vel[a] * dt;
		}
		p.moved = true;
		pool[kept++] = p;
	}
	pool.resize(kept);
}

} // End of namespace particles
