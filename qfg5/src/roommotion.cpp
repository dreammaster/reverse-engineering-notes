/* The helpers that the two subclasses of QGScript add, and the steps they make: the character a script was made for moves, turns,
 * circles, bobs or rises, and values change over time. Ported from sub_4850D0 (the subclasses' Execute) and sub_4BB230 (the change over
 * time). The atoms are laid out as in the original, so rooms that change one of their steps while it runs still work.
 */
#include "roomengine.h"

#include <math.h>
#include <string.h>

namespace {

const uint32_t kDone = 0x80000000u;
const uint32_t kRunning = 0x20000000u;   // again next frame, adding its time
const double kPi = 3.14159265358979323846;

/* offsets in a step */
enum {
	kStatus = 0x08, kRepeatMode = 0x10, kRepeatValue = 0x14, kRepeatStart = 0x1C, kSaved = 0x20, kElapsed = 0x40, kType = 0x3C,
	kFirstWord = 0x48
};

/* offsets in a script of a subclass: the character it was made for */
enum { kScriptActor = 0x3C, kScriptActor2 = 0x40 };

const uint32_t kStepSize = 0x78;

struct VmSource {
	char kind;
	int arg;
	uint32_t value;
};
/// {slot, {time, delay, type, repeat mode, repeat value, the words from +0x48}}
struct VmSubHelper {
	int slot;
	VmSource word[17];
};
const VmSubHelper kSubHelpers[] = {
#include "roomvm_subhelpers.inc"
};

/// sub_4BB230: moves `v` towards the step's target (+0x50) as its mode (+0x48) says. True once it is there for good.
struct Tween {
	int mode;
	double target, amount, elapsed, rate, start, other;
	bool first;
};

bool advance(Tween &w, double &v, double dt) {
	switch (w.mode) {
	case 0:   // in a number of seconds, evenly
		if (w.amount == 0)
			break;
		if (w.first)
			w.rate = (w.target - v) / w.amount;
		v += w.rate * dt;
		if (w.elapsed < w.amount)
			return false;
		break;
	case 1:   // in a number of seconds, gathering speed
		if (w.amount == 0)
			break;
		if (w.first) {
			w.start = v;
			w.rate = (w.target - v) / (w.amount * w.amount * 0.5);
		}
		v = w.rate * w.elapsed * w.elapsed * 0.5 + w.start;
		if (w.elapsed < w.amount)
			return false;
		break;
	case 2:   // at a rate, until there
		if (w.first)
			w.rate = w.amount * 0.0001;
		v += w.rate * dt;
		if ((w.rate > 0) == (v < w.target))
			return false;
		break;
	case 3:   // back and forth for ever
		if (w.amount == 0)
			return false;
		if (w.first) {
			w.other = w.target;
			w.start = v;
			w.rate = (w.target - v) / w.amount;
		}
		v += w.rate * dt;
		if ((w.rate > 0) != (v < w.target)) {
			v = w.target;
			w.target = w.target == w.other ? w.start : w.other;
			w.rate = -w.rate;
		}
		return false;
	default:
		return false;
	}
	v = w.target;
	return true;
}

} // End of anonymous namespace

bool RoomEngine::isSubScript(uint32_t script) {
	const uint32_t table = read32(script);
	return table == vtable(kVmScript2) || table == vtable(kVmScript3);
}

void RoomEngine::setScriptActor(uint32_t script, uint32_t actor) {
	write32(script + kScriptActor, actor);
	write32(script + kScriptActor2, actor);
}

uint32_t RoomEngine::subHelperAtom(uint32_t script, int offset, const uint32_t *a, int n, bool *known) {
	*known = true;
	const uint32_t actor = read32(script + kScriptActor2);
	const auto arg = [a, n](int i) {
		return i < n ? a[i] : 0u;
	};
	switch (offset) {
	case 0x21C:   // take a character and start
	case 0x2D0:
		if (arg(0))
			setScriptActor(script, arg(0));
		return scriptCall(0x08, script, 0, 0);
	case 0x228:   // take a character
	case 0x2E4:
		setScriptActor(script, arg(0));
		return 0;
	case 0x290:   // walk to an entry point
	case 0x2EC:
	case 0x2FC:
		return addAtom(script, arg(0), arg(1), 0x06, actor, arg(2));
	case 0x324: { // take the heading of an entry point, or the opposite one
		NavPoint pos;
		double heading = 0;
		int region;
		if (!_world->nav().getEntryPoint((int)arg(2), &pos, &heading, &region))
			return 0;
		if (arg(3))
			heading += kPi;
		uint32_t half[2];
		memcpy(half, &heading, 8);
		const uint32_t atom = addAtom(script, arg(0), arg(1), 0x0E, actor, half[0]);
		if (atom)
			write32(atom + 0x54, half[1]);
		return atom;
	}
	case 0x338:   // (not understood)
		return 0;
	case 0x24C: { // turn about, by the seconds a turn takes about each axis or by rates
		const uint32_t atom = addAtom(script, arg(0), arg(1), 0x64, arg(10));
		if (!atom)
			return 0;
		write32(atom + kRepeatMode, arg(2));
		write32(atom + kRepeatValue, arg(3));
		write32(atom + kRepeatStart, arg(3));
		static const int kAxis[3] = {0x50, 0x58, 0x68};
		for (int i = 0; i < 3; i++) {
			const uint32_t half[2] = {arg(4 + 2 * i), arg(5 + 2 * i)};
			double v;
			memcpy(&v, half, 8);
			if (!arg(10))
				v = v != 0 ? 2 * kPi / v : 0;
			writeDouble(atom + kAxis[i], v);
		}
		writeDouble(atom + 0x70, (double)(int32_t)arg(11));
		return atom;
	}
	default:
		break;
	}
	for (size_t i = 0; i < sizeof(kSubHelpers) / sizeof(kSubHelpers[0]); i++) {
		const VmSubHelper &h = kSubHelpers[i];
		if (h.slot != offset)
			continue;
		uint32_t w[17];
		for (int j = 0; j < 17; j++) {
			const VmSource &s = h.word[j];
			const uint32_t x = arg(s.arg);
			switch (s.kind) {
			case '0':
				w[j] = s.value;
				break;
			case 'a':
				w[j] = x;
				break;
			case '+':
				w[j] = x + s.value;
				break;
			case 'p':
				w[j] = x ? read32(x + 4 * s.value) : 0;
				break;
			case 's':
				w[j] = actor;
				break;
			case 'm':
				w[j] = script + s.value;
				break;
			case 'l': {   // the last step of a type, else where the next will go
				uint32_t step = read32(script + 0x2C);
				for (uint32_t k = read32(script + 0x34); k > 0; k--)
					if (read32(_scripts[script].atoms + (k - 1) * kStepSize + kType) == x) {
						step = _scripts[script].atoms + (k - 1) * kStepSize;
						break;
					}
				w[j] = step + s.value;
				break;
			}
			case 'd':
			case 'r': {
				double v = (double)(int32_t)x;
				if (s.kind == 'r')
					v = v != 0 ? 1.0 / v : 0;
				uint32_t half[2];
				memcpy(half, &v, 8);
				w[j] = half[s.value];
				break;
			}
			default:
				w[j] = 0;
				break;
			}
		}
		const uint32_t atom = addAtom(script, w[0], w[1], w[2]);
		if (!atom)
			return 0;
		if (w[3] || w[4]) {
			write32(atom + kRepeatMode, w[3]);
			write32(atom + kRepeatValue, w[4]);
			write32(atom + kRepeatStart, w[4]);
		}
		for (int j = 0; j < 12; j++)
			write32(atom + kFirstWord + 4 * j, w[5 + j]);
		return atom;
	}
	*known = false;
	return 0;
}

/// A step that has a time to run ends when it is up (sub_4B7660).
void RoomEngine::countStepDown(uint32_t atom, uint32_t ms) {
	const uint32_t status = read32(atom + kStatus);
	if ((status && status != kRunning) || read32(atom + kRepeatMode))
		return;
	uint32_t left = read32(atom + kRepeatValue);
	if (!left)
		return;
	if (left & 0xFF000000u)
		left = jitter(left);
	const int32_t rest = (int32_t)left - (int32_t)ms;
	write32(atom + kRepeatValue, (uint32_t)rest);
	if (rest <= 0)
		setStatus(atom, kDone);
}

uint32_t RoomEngine::motionStep(uint32_t script, uint32_t atom, uint32_t type) {
	const double dt = _stepSeconds, t = readDouble(atom + kElapsed);
	const bool first = !read32(atom + kStatus);
	const uint32_t mode = read32(atom + kFirstWord), p50 = read32(atom + 0x50), p58 = read32(atom + 0x58);

	if (type == 0x6C) {   // the script takes another character
		uint32_t actor = mode;
		if (!actor && p50) {
			actor = read32(p50);
			if (actor && (p58 == 1 || p58 == 2))
				actor += 0x10;
		}
		if (mode || p50)
			setScriptActor(script, actor);
		return kDone;
	}

	if (type == 0x22) {   // a character fades out (p58) or in over p50 ms, and the step lasts as long
		if (first) {
			if (RoomPerson *p = personAt(read32(atom + 0x48))) {
				const uint64_t bits = read32(atom + 0x68) | (uint64_t)read32(atom + 0x6C) << 32;
				double clear;
				memcpy(&clear, &bits, sizeof clear);
				dissolve(*p, p58 != 0, clear, p50);
			}
		}
		return t < p50 / 1000.0 ? kRunning : kDone;
	}

	if (type == 0x51 || type == 0x62) {   // a number, or a character's height, changes
		Tween w;
		w.mode = (int)mode;
		w.target = readDouble(atom + 0x50);
		w.amount = readDouble(atom + 0x70);
		w.elapsed = t;
		w.first = first;
		w.rate = readDouble(atom + 0x30);
		w.start = readDouble(atom + 0x28);
		w.other = readDouble(atom + kSaved);
		bool done;
		if (type == 0x51) {
			if (!p58)
				return kDone;
			double v = readDouble(p58);
			done = advance(w, v, dt);
			writeDouble(p58, v);
		} else {
			RoomPerson *p = personAt(p58);
			double pos[3], yaw;
			if (!p || !_world->actorPlace(p->actor, pos, &yaw))
				return kDone;
			done = advance(w, pos[2], dt);
			placePerson(*p, pos, yaw);
		}
		writeDouble(atom + 0x50, w.target);
		writeDouble(atom + 0x30, w.rate);
		writeDouble(atom + 0x28, w.start);
		writeDouble(atom + kSaved, w.other);
		return done ? kDone : kRunning;
	}

	// The rest move the script's character. 0x65, 0x68, 0x6A and 0x6D change things the port does not show.
	if (type != 0x63 && type != 0x64 && type != 0x66 && type != 0x67 && type != 0x69)
		return kDone;
	RoomPerson *p = personAt(read32(script + kScriptActor2));
	double pos[3], yaw;
	if (!p || !_world->actorPlace(p->actor, pos, &yaw))
		return kDone;
	const double v[3] = {readDouble(atom + 0x50), readDouble(atom + 0x58), readDouble(atom + 0x68)};
	const double freq = readDouble(atom + 0x70);
	switch (type) {
	case 0x63:     // at a speed, gathering speed, shaking
	case 0x69:
		if (first)
			for (int i = 0; i < 3; i++)
				writeDouble(atom + kSaved + 8 * i, pos[i]);
		if (type == 0x63 && mode == 0) {
			for (int i = 0; i < 3; i++)
				pos[i] += v[i] * dt;
			break;
		}
		if (type == 0x69 || mode == 1)
			for (int i = 0; i < 3; i++)
				pos[i] = readDouble(atom + kSaved + 8 * i) + v[i] * t * t * 0.5;
		else if (mode != 4)
			return kRunning;
		if (type == 0x63)
			for (int i = 0; i < 3; i++)
				pos[i] += v[i] * dt * random(0x8000) / 32768.0;
		break;
	case 0x64:     // turn (only the heading shows)
		if (mode == 0) {
			yaw += v[2] * dt;
		} else if (mode == 1) {
			if (first)
				writeDouble(atom + 0x30, yaw);
			yaw = readDouble(atom + 0x30) + v[2] * t * t * 0.5;
		}
		break;
	case 0x66: {   // bob: each axis by its amplitude, `freq` times a second
		double phase = readDouble(atom + kFirstWord);
		if (first)
			for (int i = 0; i < 3; i++)
				writeDouble(atom + kSaved + 8 * i, pos[i] - sin(phase) * v[i]);
		phase += dt * 2 * kPi * freq;
		writeDouble(atom + kFirstWord, phase);
		for (int i = 0; i < 3; i++)
			if (v[i] != 0)
				pos[i] = readDouble(atom + kSaved + 8 * i) + v[i] * sin(phase);
		break;
	}
	case 0x67: {   // circle a character or a point
		double cx = readDouble(atom + kSaved), cy = readDouble(atom + kSaved + 8), cz, around = 0;
		const RoomPerson *q = p50 ? personAt(p50) : 0;
		if (q) {
			double other[3];
			if (_world->actorPlace(q->actor, other, &around))
				cx = other[0], cy = other[1];
		} else if (p50 && isHero(p50)) {
			double other[3];
			heroPosition(other);
			cx = other[0], cy = other[1];
		}
		cz = pos[2];
		double radius = readDouble(atom + kFirstWord);
		if (first) {
			double angle = atan2(pos[1] - cy, pos[0] - cx);
			if (freq == 0 && q)
				angle -= around;
			const double given = readDouble(atom + 0x68);
			if (given != -1.0)
				angle = given;
			writeDouble(atom + 0x30, angle);
			if (radius == 0) {
				radius = sqrt((pos[0] - cx) * (pos[0] - cx) + (pos[1] - cy) * (pos[1] - cy));
				writeDouble(atom + kFirstWord, radius);
			}
		}
		double theta = readDouble(atom + 0x30);
		if (freq == 0 && q) {
			theta += around;
		} else {
			theta = fmod(theta + dt * 2 * kPi * freq, 2 * kPi);
			if (theta < 0)
				theta += 2 * kPi;
			writeDouble(atom + 0x30, theta);
		}
		if (p58)   // facing the way it goes, else the centre
			yaw = theta + (freq > 0 ? kPi / 2 : -kPi / 2);
		else
			yaw = theta + (theta < kPi ? kPi : -kPi);
		pos[0] = cx + radius * cos(theta);
		pos[1] = cy + radius * sin(theta);
		pos[2] = cz;
		break;
	}
	default:
		break;
	}
	placePerson(*p, pos, yaw);
	return kRunning;
}
