/*
 * Missiles in flight (Ultima VI's fly_missile, 37CBD) as the frames the original puts on the screen: where each missile is drawn, turned which way. What stops a missile is
 * World::boltPath's; the caller gives the squares each one may enter.
 */
#ifndef ULTIMA6_ULTIMA6_FLIGHT_H
#define ULTIMA6_ULTIMA6_FLIGHT_H

#include <cstdint>
#include <utility>
#include <vector>

namespace Ultima6 {
namespace Ultima6 {

/** One missile as the driver draws it (entries 0x33 and 0x36): the tile turned by `angle` (0..127, a full turn) about the point (cx, cy) / 16, with that point at (x, y) of the 176 x 176 map buffer. */
struct MissileSprite {
	int tile, angle, cx, cy, x, y;
};

struct MissileFrame {
	std::vector<MissileSprite> sprites;
	int sound = -1, param = 0; // play_sound_effect before the frame
};

struct Missile {
	int toX, toY;
	std::vector<std::pair<int, int>> squares; // the squares after the first that it may enter, in order (World::boltPath)
};

enum {
	FLIGHT_RETURN = 1,  // a boomerang coming back (only its sound differs: the caller turns the ends round)
	FLIGHT_BURST = 2,   // the pieces of an explosion: nothing is erased, they leave trails
	FLIGHT_BANG = 4,    // with the sound of an explosion (16)
	FLIGHT_STAYS = 8    // a web: what has stopped stays on the screen
};

/** Whose tables the flight goes by. */
enum FlightGame {
	FLIGHT_U6,
	FLIGHT_MD, // Martian Dreams (sub_1E453): its own shapes, a frame at every pixel, no sounds
	FLIGHT_SE  // Savage Empire (fly_missile 37A40): Ultima VI's tables but for one shape, no sounds
};

/** The frames of missiles of shape `tile` from (fromX, fromY); (viewX, viewY) is the square in the middle of the map window. */
std::vector<MissileFrame> missileFlight(int tile, int flags, int fromX, int fromY, const std::vector<Missile> &missiles, int viewX, int viewY, FlightGame game = FLIGHT_U6);

/** The driver's entry 0x33: a 16 x 16 tile turned (colour 0xFF is see-through). */
void turnTile(const uint8_t *src, int angle, int cx, int cy, uint8_t *dst);

} // namespace Ultima6
} // namespace Ultima6

#endif
