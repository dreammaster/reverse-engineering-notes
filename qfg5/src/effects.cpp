#include "effects.h"

#include <algorithm>
#include <cmath>
#include <string.h>

namespace effects {

namespace {

const double kTwoPi = 6.283185307179586;

void copy(double to[3], const double from[3]) {
	memcpy(to, from, 3 * sizeof(double));
}

/// A particle held for one frame.
Particle *hold(Context &c, Particle::Shape shape, const double pos[3], const double rgb[3], double strength) {
	Particle p = Particle();
	p.shape = shape;
	p.delayMs = -1;
	p.lifeMs = 1;
	copy(p.pos, pos);
	copy(p.last, pos);
	copy(p.colour, rgb);
	p.alpha = strength;
	c.held.push_back(p);
	return &c.held.back();
}

void holdSegment(Context &c, const double a[3], const double b[3], const double rgb[3], double strength) {
	Particle *p = hold(c, Particle::kStreak, b, rgb, strength);
	copy(p->last, a);
	p->moved = true;
}

void emit(Context &c, int slot, const double *a, const double *b, int n, double d = 0) {
	const particles::Emit e = {{a, b, 0}, {d, 0, 0, 0}, n, (double)c.ms};
	particles::emit(c.pool, c.random, slot, e);
}

/// The original's value that moves over time (QGRamp, sub_4CF8D0 and sub_4CF900).
struct Ramp {
	enum { kBounce = 2, kTurn = 4, kDown = 8 };
	double value, low, high, rate;
	int flags;
	void start(double from, double bottom, double top, double step, int how) {
		value = from;
		low = bottom;
		high = top;
		rate = step;
		flags = how;
	}
	/// False once it has run its course.
	bool update(uint32_t ms) {
		if (!flags)
			return false;
		if (!(flags & kDown)) {
			value += ms * rate;
			if (value < high)
				return true;
			if (flags & kTurn) {
				flags |= kDown;
				value = high;
				return true;
			}
			value = flags & kBounce ? low : high;
			if (flags & kBounce)
				return true;
		} else {
			value -= ms * rate;
			if (value > low)
				return true;
			value = low;
			if (flags & kBounce) {
				if (flags & kTurn)
					flags &= ~kDown;
				else
					value = high;
				return true;
			}
		}
		flags = 0;
		return false;
	}
};

class Glow : public Effect {
public:
	void restart(double from, double high, double rate, int flags) {
		ramp.start(from, from, high, rate, flags);
	}
	Place place;
	double rgb[3], size;
	Ramp ramp;
	bool step(Context &c) {
		double pos[3];
		if (!place(pos))
			return false;
		ramp.update(c.ms);
		hold(c, Particle::kGlow, pos, rgb, ramp.value)->size = size;
		return true;
	}
};

class Shell : public Effect {
public:
	void restart(double from, double high, double rate, int flags) {
		ramp.start(from, from, high, rate, flags);
	}
	Place place;
	double rgb[3], lift;
	int ms;
	bool tall;
	Ramp ramp;
	bool step(Context &c) {
		if (ms >= 0) {
			ms -= (int)c.ms;
			if (ms < 0)
				return false;
		}
		double pos[3];
		if (!place(pos))
			return false;
		pos[2] += lift;
		ramp.update(c.ms);
		Particle *p = hold(c, tall ? Particle::kTallRing : Particle::kRing, pos, rgb, ramp.value);
		p->size = 4.5;
		p->phase = 2.5;
		return true;
	}
};

class Arc : public Effect {
public:
	void restart(double from, double high, double rate, int flags) {
		ramp.start(from, from, high, rate, flags);
	}
	Place a, b;
	double rgb[3], segment, arch, jitter;
	int mode, stage;
	bool sparked;
	Ramp ramp;
	bool step(Context &c) {
		double from[3], to[3];
		if (!a(from) || !b(to))
			return false;
		if (mode == 1 && !sparked) {      // the flash has sparks where it strikes
			static const double kPale[3] = {1.0, 1.0, 0.5};
			emit(c, 0x08, to, kPale, 200, 3.0);
			sparked = true;
		}
		double strength = 1.0;
		if (mode) {
			strength = ramp.value;
			if (!ramp.update(c.ms)) {
				if (mode != 1 || stage++)
					return false;
				ramp.start(0.3, 0, 1.0, 0.11, Ramp::kTurn);
			}
		}
		double d[3];
		for (int k = 0; k < 3; k++)
			d[k] = to[k] - from[k];
		const double length = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
		if (length <= 0)
			return true;
		const int n = std::max(1, std::min(31, (int)(length / segment)));
		// two directions square to the line and to each other
		double u[3] = {d[1], -d[0], 0};
		double l = hypot(u[0], u[1]);
		if (l <= 0) {
			u[0] = l = 1;
			u[1] = 0;
		}
		for (int k = 0; k < 3; k++)
			u[k] /= l;
		const double v[3] = {(d[1] * u[2] - d[2] * u[1]) / length, (d[2] * u[0] - d[0] * u[2]) / length, (d[0] * u[1] - d[1] * u[0]) / length};
		double last[3], next[3];
		copy(last, from);
		for (int i = 1; i <= n; i++) {
			const double part = (double)i / n;
			for (int k = 0; k < 3; k++)
				next[k] = from[k] + d[k] * part;
			if (i < n) {
				const double one = c.random(255), two = c.random(255), far = jitter * 0.0039 * sin(kTwoPi / 2 * part);
				for (int k = 0; k < 3; k++)
					next[k] += (u[k] * one + v[k] * two) * far;
				next[2] += 4 * arch * part * (1 - part);
			}
			holdSegment(c, last, next, rgb, strength);
			copy(last, next);
		}
		return true;
	}
};

class Drip : public Effect {
public:
	Place place;
	double rgb[3];
	int ms;
	bool step(Context &c) {
		ms -= (int)c.ms;
		double pos[3];
		if (ms <= 0 || !place(pos))
			return false;
		emit(c, 0x8C, pos, rgb, (int)(c.ms >> 3));
		return true;
	}
};

class Lights : public Effect {
public:
	enum { kLights = 3, kTrail = 9 };
	struct Light {
		double angle, radius, turn[3][3], rgb[3], trail[kTrail][3];
		int points, delayMs, leftMs;
		bool gone;
	};
	Place centre;
	Light light[kLights];
	bool step(Context &c) {
		double middle[3];
		if (!centre(middle))
			return false;
		int gone = 0;
		for (Light &l : light) {
			l.angle = fmod(l.angle + c.ms * 0.006, kTwoPi);
			const double local[3] = {cos(l.angle) *l.radius, sin(l.angle) *l.radius, 0};
			double pos[3];
			for (int r = 0; r < 3; r++)
				pos[r] = middle[r] + l.turn[r][0] * local[0] + l.turn[r][1] * local[1] + l.turn[r][2] * local[2];
			// the ring it goes round tips over, about the axis to the left of the world
			const double tip = c.ms * 0.0025, s = sin(tip), co = cos(tip);
			for (int k = 0; k < 3; k++) {
				const double x = l.turn[0][k], z = l.turn[2][k];
				l.turn[0][k] = co * x - s * z;
				l.turn[2][k] = s * x + co * z;
			}
			l.leftMs -= (int)c.ms;
			if (l.leftMs <= 0) {
				if (!l.gone)
					emit(c, 0x08, pos, l.rgb, 200, 1.0);
				l.gone = true;
				gone++;
				continue;
			}
			if (l.delayMs > 0) {
				l.delayMs -= (int)c.ms;
				if (l.delayMs > 0)
					continue;
				emit(c, 0x08, pos, l.rgb, 200, 1.0);
			}
			memmove(l.trail[1], l.trail[0], sizeof(l.trail[0]) * (kTrail - 1));
			copy(l.trail[0], pos);
			l.points = std::min(l.points + 1, (int)kTrail);
			for (int i = 1; i < l.points; i++)
				holdSegment(c, l.trail[i - 1], l.trail[i], l.rgb, 1.0 - (double)i / kTrail);
			hold(c, Particle::kGlow, pos, l.rgb, 1.0)->size = 0.12;
		}
		return gone < kLights;
	}
};

class Line : public Effect {
public:
	double from[3], to[3];
	std::function<void()> reached;
	Ramp ramp;
	bool step(Context &c) {
		const bool going = ramp.update(c.ms);
		if ((ramp.flags & Ramp::kDown || !going) && reached) {
			const std::function<void()> then = reached;
			reached = nullptr;
			then();
		}
		if (ramp.value > 0) {
			static const double kColour[3] = {1.0, 0.6, 0.1};
			double tip[3];
			for (int k = 0; k < 3; k++)
				tip[k] = from[k] + (to[k] - from[k]) * ramp.value;
			emit(c, 0x88, from, tip, (int)c.ms, 0);
			holdSegment(c, from, tip, kColour, ramp.value);
		}
		return going;
	}
};

class Later : public Effect {
public:
	int ms;
	std::function<void(Context &)> then;
	bool step(Context &c) {
		ms -= (int)c.ms;
		if (ms > 0)
			return true;
		then(c);
		return false;
	}
};

class Ball : public Effect {
public:
	enum { kArcs = 8 };
	Place place;
	double end[kArcs][3], speed[kArcs];
	uint32_t age;
	bool step(Context &c) {
		double pos[3];
		if (!place(pos))
			return false;
		age += c.ms;
		static const double kColour[3] = {0.2, 0.8, 1.0};
		for (int i = 0; i < kArcs; i++) {
			const double turn = age * speed[i], s = sin(turn), co = cos(turn);
			const double tip[3] = {pos[0] + co *end[i][0] + s *end[i][1], pos[1] - s *end[i][0] + co *end[i][1], pos[2] + end[i][2]};
			Arc a;
			a.a = at(pos);
			a.b = at(tip);
			copy(a.rgb, kColour);
			a.segment = 0.2;
			a.arch = 0;
			a.jitter = 0.3;
			a.mode = a.stage = 0;
			a.sparked = false;
			a.step(c);
		}
		hold(c, Particle::kGlow, pos, kColour, 1.0)->size = 0.5;
		return true;
	}
};

class Blast : public Effect {
public:
	double pos[3], to[3];
	std::function<void()> strike;
	int elapsed, stage, arcAt[10];
	Ramp flare;
	std::vector<Ptr> arcs;
	/// The sparks it sheds: streaks off every way (sub_44ABA0).
	void sparks(Context &c) {
		for (uint32_t i = 0; i < c.ms / 2 && c.pool.size() < particles::kPool; i++) {
			Particle p = Particle();
			p.shape = Particle::kStreak;
			p.delayMs = -1;
			copy(p.pos, pos);
			p.pos[2] += c.random(255) * 0.015625 - 1.0;
			const double turn = c.random(255) * kTwoPi / 256, tilt = c.random(127) * kTwoPi / 256, speed = (c.random(127) + 64) * 0.0005 * 0.1;
			p.vel[0] = sin(turn) * cos(tilt) * speed;
			p.vel[1] = cos(turn) * cos(tilt) * speed;
			p.vel[2] = sin(tilt) * speed;
			p.lifeMs = 200 + c.random(255);
			p.colour[0] = p.colour[1] = 0.5;
			p.colour[2] = 0.1;
			p.alpha = 1;
			c.pool.push_back(p);
		}
	}
	/// Lightning drawn to it from somewhere about (sub_44AD20).
	void strikeIn(Context &c) {
		const double turn = c.random(255) * kTwoPi / 256;
		const double from[3] = {pos[0] + cos(turn) * 10, pos[1] + sin(turn) * 10, pos[2] + c.random(255) * 0.04 - 4};
		const double centre[3] = {pos[0], pos[1], pos[2] + 3.5};
		static const double kColour[3] = {1.0, 1.0, 1.5};
		arcs.push_back(arc(at(from), at(centre), kColour, 1, 1.0, 1.5, 0.8));
	}
	bool step(Context &c) {
		elapsed += c.ms;
		for (size_t i = 0; i < arcs.size();)
			if (arcs[i]->step(c))
				i++;
			else
				arcs.erase(arcs.begin() + i);
		if (stage < 6)
			sparks(c);
		switch (stage) {
		case 0: {                // flying there
			double d[3], length = 0;
			for (int k = 0; k < 3; k++) {
				d[k] = to[k] - pos[k];
				length += d[k] * d[k];
			}
			length = sqrt(length);
			const double step = 0.016 * c.ms;
			for (int k = 0; k < 3; k++)
				pos[k] += length > step ? d[k] * step / length : d[k];
			if (length <= step)
				stage = 1;
			break;
		}
		case 1:
			if (elapsed > 1500) {
				strikeIn(c);
				for (int &t : arcAt)
					t = elapsed + c.random(2047);
				stage = 2;
			}
			break;
		case 2:
			for (int &t : arcAt)
				if (t && t <= elapsed) {
					t = 0;
					strikeIn(c);
				}
			if (elapsed > 3600) {
				static const double kWhite[3] = {1.0, 1.0, 0.8};
				const double centre[3] = {pos[0], pos[1], pos[2] + 3.5};
				particles::flash(c.pool, Particle::kGlow, centre, kWhite[0], kWhite[1], kWhite[2], 0.5, 1, 800);
				flare.start(0, 0, 10.0, 0.005, Ramp::kTurn);
				stage = 6;
			}
			break;
		default: {               // the flare; it takes what it takes at its height
			const bool going = flare.update(c.ms);
			static const double kWhite[3] = {1.0, 1.0, 0.8};
			const double centre[3] = {pos[0], pos[1], pos[2] + 3.5};
			hold(c, Particle::kGlow, centre, kWhite, 1.0)->size = flare.value;
			if ((flare.flags & Ramp::kDown || !going) && strike) {
				const std::function<void()> then = strike;
				strike = nullptr;
				then();
			}
			return going;
		}
		}
		return true;
	}
};

} // End of anonymous namespace

Place at(const double pos[3]) {
	const double x = pos[0], y = pos[1], z = pos[2];
	return [x, y, z](double out[3]) {
		out[0] = x;
		out[1] = y;
		out[2] = z;
		return true;
	};
}

Ptr glow(const Place &place, const double rgb[3], double size, double low, double high, double rate) {
	std::unique_ptr<Glow> e(new Glow());
	e->place = place;
	copy(e->rgb, rgb);
	e->size = size;
	e->ramp.start(low, low, high, rate, Ramp::kBounce | Ramp::kTurn);
	return std::move(e);
}

Ptr shell(const Place &place, const double rgb[3], int ms, bool tall, double lift) {
	std::unique_ptr<Shell> e(new Shell());
	e->place = place;
	copy(e->rgb, rgb);
	e->ms = ms;
	e->tall = tall;
	e->lift = lift;
	e->ramp.start(0.3, 0.8, 1.0, 0.0005, Ramp::kBounce | Ramp::kTurn);
	return std::move(e);
}

Ptr arc(const Place &a, const Place &b, const double rgb[3], int mode, double segment, double arch, double jitter) {
	std::unique_ptr<Arc> e(new Arc());
	e->a = a;
	e->b = b;
	copy(e->rgb, rgb);
	e->mode = mode;
	e->stage = 0;
	e->sparked = false;
	e->segment = segment > 0 ? segment : 1.0;
	e->arch = arch;
	e->jitter = jitter;
	if (mode == 1)
		e->ramp.start(0, 0, 0.8, 0.05, Ramp::kTurn);
	else
		e->ramp.start(0.5, 0, 0.8, 0.007, Ramp::kTurn);
	return std::move(e);
}

Ptr drip(const Place &place, const double rgb[3], int ms) {
	std::unique_ptr<Drip> e(new Drip());
	e->place = place;
	copy(e->rgb, rgb);
	e->ms = ms;
	return std::move(e);
}

Ptr lights(const Place &centre, int ms, double radius, const particles::Random &random) {
	static const double kColours[9][3] = {{1.0, 1.0, 0.6}, {1.0, 0.6, 1.0}, {0.6, 1.0, 1.0}, {1.0, 0.8, 0.6}, {0.8, 1.0, 0.6},
		{1.0, 0.6, 0.8}, {0.8, 0.6, 1.0}, {0.6, 1.0, 0.8}, {0.6, 0.8, 1.0}
	};
	std::unique_ptr<Lights> e(new Lights());
	e->centre = centre;
	for (int i = 0; i < Lights::kLights; i++) {
		Lights::Light &l = e->light[i];
		l.angle = 0;
		l.radius = radius + random(127) / 128.0;
		const double a = random(255) * kTwoPi / 256, b = random(255) * kTwoPi / 256;
		const double turn[3][3] = {{cos(b), sin(b) *cos(a), sin(b) *sin(a)}, {-sin(b), cos(b) *cos(a), cos(b) *sin(a)}, {0, -sin(a), cos(a)}};
		memcpy(l.turn, turn, sizeof turn);
		copy(l.rgb, kColours[random(8)]);
		l.points = 0;
		l.delayMs = 1 + 300 * i;
		l.leftMs = ms - 500 + 72 * i + (int)random(1023);
		l.gone = false;
	}
	return std::move(e);
}

Ptr line(const double from[3], const double to[3], const std::function<void()> &reached) {
	std::unique_ptr<Line> e(new Line());
	copy(e->from, from);
	copy(e->to, to);
	e->reached = reached;
	e->ramp.start(0, 0, 1.0, 0.001, Ramp::kTurn);
	return std::move(e);
}

Ptr later(uint32_t ms, const std::function<void(Context &)> &then) {
	std::unique_ptr<Later> e(new Later());
	e->ms = (int)ms;
	e->then = then;
	return std::move(e);
}

Ptr ball(const Place &place, const particles::Random &random) {
	std::unique_ptr<Ball> e(new Ball());
	e->place = place;
	e->age = 0;
	for (int i = 0; i < Ball::kArcs; i++) {
		const double turn = random(255) * kTwoPi / 256, tilt = random(127) * kTwoPi / 256;
		e->speed[i] = random(31) * 0.0009375;
		const double reach = 1.0 + random(31) * 0.03125;
		e->end[i][0] = sin(turn) * cos(tilt) * reach;
		e->end[i][1] = cos(turn) * cos(tilt) * reach;
		e->end[i][2] = sin(tilt) * reach;
	}
	return std::move(e);
}

Ptr blast(const double from[3], const double to[3], const std::function<void()> &strike) {
	std::unique_ptr<Blast> e(new Blast());
	copy(e->pos, from);
	copy(e->to, to);
	e->strike = strike;
	e->elapsed = 0;
	e->stage = 0;
	memset(e->arcAt, 0, sizeof e->arcAt);
	return std::move(e);
}

} // End of namespace effects
