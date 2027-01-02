/* Runs one of the port's particle emitters and prints the particles, in the form and with the random numbers of tools/particles_probe.py,
 * which runs the original's; tools/particles_check.py compares the two.
 * usage: particletest <vtable offset> <seed> <arguments as the original takes them> [u:<frames of 33 ms to run afterwards>] */
#include "../particles.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 4) {
		printf("usage: particletest SLOT SEED ARG...\n");
		return 2;
	}
	const int slot = (int)strtol(argv[1], 0, 0);
	uint32_t state = (uint32_t)strtoul(argv[2], 0, 0);
	const particles::Random random = [&state](uint32_t n) {
		state = state * 214013u + 2531011u;
		return ((state >> 16) * (n + 1)) >> 16;
	};
	double v[3][3] = {}, real[4] = {};
	int reals = 0, frames = 0;
	long number[4] = {};
	int vectors = 0, numbers = 0;
	for (int i = 3; i < argc; i++) {
		if (vectors < 3 && sscanf(argv[i], "%lf,%lf,%lf", &v[vectors][0], &v[vectors][1], &v[vectors][2]) == 3)
			vectors++;
		else if (sscanf(argv[i], "u:%d", &frames) == 1)
			continue;
		else if (reals < 4 && sscanf(argv[i], "d:%lf", &real[reals]) == 1)
			reals++;
		else if (numbers < 4)
			number[numbers++] = strtol(argv[i], 0, 0);
	}
	particles::Pool pool;
	static const int kSpell[] = {0x18C81, 0x18C81, 0x18D4E, 0x18D44, 0x18D47, 0x18C96, 0x18D48, 0x18D4C, 0x18D4D};
	if (slot == 0x00)
		particles::burst(pool, random, v[0], 0, (int)number[0]);
	else if (slot == 0x04)
		particles::burst(pool, random, v[0], v[1], (int)number[0]);
	else if (slot == 0x4C)          // (pos, vel, ms); the probe's frame time is 33 ms
		particles::trail(pool, random, v[0], v[1], 33.0, 0, (int)number[0]);
	else if (slot == 0x50)          // (pos, vel, rgb, ms)
		particles::trail(pool, random, v[0], v[1], 33.0, v[2], (int)number[0]);
	else if (slot >= 0x24 && slot <= 0x44) {
		const int spell = kSpell[(slot - 0x24) / 4];
		if (particles::isCone(spell))
			particles::cone(pool, random, spell, v[0], v[1], (int)number[0], (int)number[1]);
		else
			particles::spray(pool, random, spell, v[0], v[1], (int)number[0], (int)number[1]);
	} else {
		particles::Emit e = {{v[0], v[1], v[2]}, {real[0], real[1], real[2], real[3]}, (int)number[0], 33.0};
		if (!particles::emit(pool, random, slot, e)) {
			printf("no such emitter\n");
			return 2;
		}
	}
	for (int i = 0; i < frames; i++)
		particles::update(pool, 33, std::function<void(const Particle &, uint32_t)>());
	for (const Particle &p : pool) {
		printf("%d %d %d %d %d", p.shape, p.motion, p.fade, p.lifeMs, p.delayMs);
		const double *vectors3[] = {p.colour, p.pos, p.vel, p.acc};
		for (const double *vec : vectors3)
			printf(" %.9g %.9g %.9g", vec[0], vec[1], vec[2]);
		printf(" %.9g %.9g %.9g", p.alpha, p.size, p.phase);
		if (p.motion == Particle::kBurn)
			printf(" %d %d 0 0", p.damage, p.spell);
		else
			printf(" 0 0 %.9g %.9g", p.spin, p.drag);
		if (p.motion == Particle::kTurn)
			printf(" %.9g %.9g %.9g %.9g %.9g %.9g\n", p.centre[0], p.centre[1], p.centre[2], p.axis[0], p.axis[1], p.axis[2]);
		else
			printf(" 0 0 0 0 0 0\n");
	}
	return 0;
}
