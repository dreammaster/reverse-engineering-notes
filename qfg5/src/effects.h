/* The original's effect objects that live over time and make particles: what a spell leaves running, and what rooms put up (glows, shells,
 * arcs). Each is stepped once a frame. Particles it throws off go into the pool and live their own lives; those it holds (a glow it keeps in
 * place, the segments of an arc) go into `held`, which is made anew every frame. Lengths are feet, times milliseconds, the third axis is up. */
#ifndef QFG5_EFFECTS_H
#define QFG5_EFFECTS_H

#include "particles.h"

#include <functional>
#include <memory>

namespace effects {

struct Context {
	particles::Pool &pool;
	particles::Pool &held;
	const particles::Random &random;
	uint32_t ms;             ///< how long the frame took
};

class Effect {
public:
	virtual ~Effect() {}
	/// A frame; false when it is over.
	virtual bool step(Context &c) = 0;
	/// A room starting the value that moves over time anew (QGRamp_Start); only those with one take notice.
	virtual void restart(double from, double high, double rate, int flags) {}
};

typedef std::unique_ptr<Effect> Ptr;
/// Where something is now; false once it is gone, and what hangs on it with it.
typedef std::function<bool(double pos[3])> Place;

Place at(const double pos[3]);

/// A coloured glow whose strength swings between `low` and `high` (`rate` a millisecond), until it is taken away (sub_445060, sub_445210).
Ptr glow(const Place &place, const double rgb[3], double size, double low, double high, double rate);
/// A shell about someone, for `ms` (below 0 for good); `tall` is half as wide as it is high (sub_444870, sub_444CB0).
Ptr shell(const Place &place, const double rgb[3], int ms, bool tall, double lift);
/// A jagged line from `a` to `b`, shaken anew every frame (sub_443110). Mode 0 stays, mode 1 is a flash with sparks at `b`, any other
/// swells and dies once. `segment` is the length of its pieces, `arch` how high its middle bows, `jitter` how far a point strays.
Ptr arc(const Place &a, const Place &b, const double rgb[3], int mode, double segment, double arch, double jitter);
/// Drops falling from a place for `ms` (sub_441B20).
Ptr drip(const Place &place, const double rgb[3], int ms);
/// The three lights of Juggling Lights and Fascination, circling a place with a trail behind each, bursting as their time runs out
/// (sub_4426A0, sub_441CA0). `radius` is the least a light circles at.
Ptr lights(const Place &centre, int ms, double radius, const particles::Random &random);
/// Fetch's line: out to the thing in a second, then back; `reached` is called as it turns (sub_447C10).
Ptr line(const double from[3], const double to[3], const std::function<void()> &reached);
/// Something that happens after a while.
Ptr later(uint32_t ms, const std::function<void(Context &)> &then);
/// The eight short arcs that play about a Lightning Ball (sub_4B2530); `place` is the ball.
Ptr ball(const Place &place, const particles::Random &random);
/// Thermonuclear Blast: a ball of sparks that flies to `to`, draws lightning to itself and goes off; `strike` is called then (sub_44AA20).
Ptr blast(const double from[3], const double to[3], const std::function<void()> &strike);

} // End of namespace effects

#endif
