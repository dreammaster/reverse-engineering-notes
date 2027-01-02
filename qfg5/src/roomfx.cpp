/* The effect objects of effects.h as rooms and spells put them up. */
#include "roomengine.h"

#include "combat.h"
#include "effects.h"
#include "game.h"

#include <cmath>

namespace {

const int kStaff = 0x151;      // carrying it, a cast shows at its tip (QGSpell_Launch*)

void readVector(const X86 &cpu, uint32_t at, double out[3]) {
	for (int i = 0; i < 3; i++) {
		const uint32_t half[2] = {cpu.read32(at + 8 * i), cpu.read32(at + 8 * i + 4)};
		memcpy(&out[i], half, sizeof(double));
	}
}

double readArg(const uint32_t *a) {
	double d;
	memcpy(&d, a, sizeof d);
	return d;
}

} // End of anonymous namespace

/// Where a character is, for something that hangs on it.
effects::Place RoomEngine::hostPlace(uint32_t host) {
	if (isHero(host))
		return [this](double pos[3]) {
		heroPosition(pos);
		return true;
	};
	return [this, host](double pos[3]) {
		const RoomPerson *p = personAt(host);
		double yaw;
		return p && _world->actorPlace(p->actor, pos, &yaw);
	};
}

/// A point `ahead` of the hero, `up` from their feet. Seen in first person, that is from the eye, which the panorama has about 5.5 ft up.
void RoomEngine::beforeHero(double ahead, double up, double turn, double out[3]) const {
	if (_looking) {
		memcpy(out, _eye, 3 * sizeof(double));
		out[2] -= 5.5;
	} else {
		heroPosition(out);
	}
	out[0] += cos(_heading + turn) * ahead;
	out[1] += sin(_heading + turn) * ahead;
	out[2] += up;
}

/// The game's effect factories (QGGame slots +0x204 to +0x228); `object` is what the room is given to hold.
void RoomEngine::roomEffect(uint32_t object, int offset, const uint32_t *a) {
	double one[3], two[3], rgb[3];
	switch (offset) {
	case 0x204: {   // sparks: (entry point, colour, count, strength, offset from the point)
		NavPoint at;
		double orient = 0;
		int region = 0;
		if (!_world->nav().getEntryPoint((int)a[0], &at, &orient, &region))
			return;
		readVector(cpu, a[1], rgb);
		readVector(cpu, a[5], two);
		const double pos[3] = {at.x + two[0], at.y + two[1], at.z + two[2]};
		_world->emitParticles(0x08, pos, rgb, 0, (int)a[2], readArg(a + 3));
		break;
	}
	case 0x208:     // an arc: (from, to, colour, mode, segment, arch, jitter)
		readVector(cpu, a[0], one);
		readVector(cpu, a[1], two);
		readVector(cpu, a[2], rgb);
		_world->addEffect(effects::arc(effects::at(one), effects::at(two), rgb, (int)a[3], readArg(a + 4), readArg(a + 6), readArg(a + 8)), object);
		break;
	case 0x218:     // drops before the hero: (colour, time)
		readVector(cpu, a[0], rgb);
		_world->addEffect(effects::drip([this](double pos[3]) {
			beforeHero(1.9, 5.0, 0.2, pos);
			return true;
		}, rgb, (int)a[1]), object);
		break;
	case 0x21C:     // a shell about a character: (character, colour, time)
	case 0x220:
		readVector(cpu, a[1], rgb);
		_world->addEffect(effects::shell(hostPlace(a[0]), rgb, (int)a[2], offset == 0x220, offset == 0x21C ? 3.5 : 0), object);
		break;
	case 0x224:     // a glow: (place, colour, size, low, high, rate)
		readVector(cpu, a[0], one);
		readVector(cpu, a[1], rgb);
		_world->addEffect(effects::glow(effects::at(one), rgb, readArg(a + 2), readArg(a + 4), readArg(a + 6), readArg(a + 8)), object);
		break;
	case 0x228:     // the same following a character
		readVector(cpu, a[1], rgb);
		_world->addEffect(effects::glow(hostPlace(a[0]), rgb, readArg(a + 2), readArg(a + 4), readArg(a + 6), readArg(a + 8)), object);
		break;
	default:
		break;
	}
}

/* The script steps that make particles. What they are given is taken as the step is made, so what each does is kept beside its atom. The
 * character a step names is read when it runs: a character's own script puts itself there. */
bool RoomEngine::effectStep(uint32_t script, int offset, const uint32_t *a, uint32_t &atom) {
	double rgb[3];
	switch (offset) {
	case 0x168: {   // sparks(entry point, colour, strength, count, offset from the point)
		NavPoint at = {0, 0, 0};
		double orient = 0, add[3];
		int region = 0;
		_world->nav().getEntryPoint((int)a[2], &at, &orient, &region);
		readVector(cpu, a[3], rgb);
		readVector(cpu, a[7], add);
		const double d = readArg(a + 4);
		const int count = (int)a[6];
		const double x = at.x + add[0], y = at.y + add[1], z = at.z + add[2], r = rgb[0], g = rgb[1], b = rgb[2];
		atom = addAtom(script, a[0], a[1], 0x42);
		_effectSteps[atom] = [this, x, y, z, r, g, b, d, count](uint32_t) {
			const double pos[3] = {x, y, z}, colour[3] = {r, g, b};
			_world->emitParticles(0x08, pos, colour, 0, count, d);
		};
		return true;
	}
	case 0x1B4:     // a shell about a character(character, colour, time)
	case 0x1B8: {   // (a narrow one)
		readVector(cpu, a[3], rgb);
		const double r = rgb[0], g = rgb[1], b = rgb[2];
		const int ms = (int)a[4];
		const bool tall = offset == 0x1B8;
		atom = addAtom(script, a[0], a[1], tall ? 0x24 : 0x18, a[2]);
		_effectSteps[atom] = [this, r, g, b, ms, tall](uint32_t host) {
			const double colour[3] = {r, g, b};
			_world->addEffect(effects::shell(hostPlace(host), colour, ms, tall, tall ? 0 : 3.5));
		};
		return true;
	}
	case 0x1EC: {   // a glow on a character(character, colour, size, low, high, n: the swing takes n ms a unit)
		readVector(cpu, a[3], rgb);
		const double r = rgb[0], g = rgb[1], b = rgb[2], size = readArg(a + 4), low = readArg(a + 6), high = readArg(a + 8);
		const double rate = a[10] ? 1.0 / (int32_t)a[10] : 0.0;
		atom = addAtom(script, a[0], a[1], 0x23, a[2]);
		_effectSteps[atom] = [this, r, g, b, size, low, high, rate](uint32_t host) {
			const double colour[3] = {r, g, b};
			_world->addEffect(effects::glow(hostPlace(host), colour, size, low, high, rate));
		};
		return true;
	}
	default:
		return false;
	}
}

/// Lightning about a bolt, and the flash at the staff of whoever casts with one.
void RoomEngine::boltEffects(const SpellBolt &b) {
	if (!b.caster)
		staffFlash(b.spell == combat::kLightningBall ? b.to : 0);
	if (b.spell != combat::kLightningBall)
		return;
	const uint32_t id = b.id;
	_world->addEffect(effects::ball([this, id](double pos[3]) {
		for (const SpellBolt &one : _bolts)
			if (one.id == id) {
				const double part = (double)(std::min(_clock, one.hitMs) - one.startMs) / (one.hitMs - one.startMs);
				for (int k = 0; k < 3; k++)
					pos[k] = one.from[k] + (one.to[k] - one.from[k]) * part;
				return true;
			}
		return false;
	}, _world->particleRandom()));
}

void RoomEngine::staffFlash(const double *to) {
	if (!_inventory.find(kStaff))
		return;
	double at[3];
	beforeHero(1.0, 5.5, 0, at);
	particles::flash(_world->particlePool(), Particle::kRing, at, 0.7, 0, 1.0, 0.1, 2.0, 200);
	if (to) {
		static const double kBlue[3] = {0.2, 0.8, 1.0};
		_world->addEffect(effects::arc(effects::at(at), effects::at(to), kBlue, 1, 1.0, 1.5, 0.8));
	}
}

/// Juggling Lights dance over the hero's head.
void RoomEngine::juggle(int durationMs) {
	_world->addEffect(effects::lights([this](double pos[3]) {
		beforeHero(0, 8.0, 0, pos);
		return true;
	}, durationMs, 0.5, _world->particleRandom()));
}

/// Fascination's lights, before the eyes of whom it is cast at.
void RoomEngine::fascinate(const Foe &f, int durationMs) {
	double pos[3], yaw;
	if (!_world->actorPlace(f.actor, pos, &yaw))
		return;
	pos[2] += 4.0;
	_world->addEffect(effects::lights(effects::at(pos), durationMs, 1.0, _world->particleRandom()));
}

/* Open and Fetch take a moment to arrive: Open shows a ring where it lands 750 ms after it is cast (sub_448AE0), Fetch's line takes a
 * second to get there (sub_447C10). What was cast at is kept until then. False for any other spell. */
bool RoomEngine::sendSpell(int spell) {
	if (spell != combat::kOpen && spell != combat::kFetch)
		return false;
	const int noun = _spellNoun;
	const uint32_t person = _spellPerson;
	double from[3], to[3], yaw;
	beforeHero(1.0, 4.5, 0, from);
	const RoomPerson *p = person ? personAt(person) : 0;
	const bool placed = p && _world->actorPlace(p->actor, to, &yaw);
	if (placed)
		to[2] += 3.0;
	else
		beforeHero(10.0, 4.0, 0, to);       // a thing of the scenery: the port has no place for it, so straight ahead
	_spellNoun = 0;
	_spellPerson = 0;
	const auto arrive = [this, spell, noun, person]() {
		_spellNoun = noun;
		_spellPerson = person;
		spellArrives(spell);
	};
	if (spell == combat::kFetch) {
		_world->addEffect(effects::line(from, to, arrive));
		return true;
	}
	const double x = to[0], y = to[1], z = to[2];
	_world->addEffect(effects::later(750, [x, y, z, arrive](effects::Context & c) {
		const double at[3] = {x, y, z};
		particles::flash(c.pool, Particle::kRing, at, 0, 1.0, 0, 0.5, 2.5, 400);
		arrive();
	}));
	return true;
}
