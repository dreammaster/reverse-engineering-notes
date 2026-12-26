#include "ultima6/session.h"

#include "ultima6/describe.h"

#include <algorithm>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

// The two moons (advance_time+5EC, GAME.EXE 138CD..): each day has a gate for each moon (the pairs at ds:036A), and the phase of a moon is (gate * 3 + 18 or 20 - hour) mod 24
// (a C remainder, so it may be negative and is then kept as a byte).
static const uint8_t MOON_GATES[28][2] = {{0, 0}, {7, 0}, {7, 7}, {6, 6}, {6, 5}, {5, 4}, {5, 3}, {4, 2}, {3, 1}, {3, 0}, {2, 0}, {2, 7}, {1, 6}, {1, 5},
										   {0, 4}, {7, 3}, {7, 2}, {6, 1}, {6, 0}, {5, 0}, {5, 7}, {4, 6}, {3, 5}, {3, 4}, {2, 3}, {2, 2}, {1, 1}, {1, 0}};

int Game::moonGate(int day, int moon) {
	return MOON_GATES[day - 1][moon];
}

void Game::updateMoons() {
	int day = gameClock.day < 1 ? 1 : (gameClock.day > 28 ? 28 : gameClock.day);
	_gateA = MOON_GATES[day - 1][0];
	_gateB = MOON_GATES[day - 1][1];
	_phaseA = (uint8_t)((_gateA * 3 + 0x12 - gameClock.hour) % 24);
	_phaseB = (uint8_t)((_gateB * 3 + 0x14 - gameClock.hour) % 24);
	placeGates();
}

// sub_131CA: at each gate place within the 40 x 40 squares around the party a blue moon gate (type 0x55, frame 1) stands while one of the moons is below phase 15 and
// is taken away when both are 15 or more. The window is the terrain cache's (terrain_cache_x/y: the party's square less 16, rounded down to a multiple of 8, and 40 on): the original
// calls it whenever the map view is refreshed (build_terrain_cache), that is after every step.
void Game::placeGates() {
	const int cacheX = (x - 16) & 0x3F8, cacheY = (y - 16) & 0x3F8;
	const std::vector<uint8_t> &g = _world.actors.globals;
	for (int n = 0; n < 8; ++n) {
		size_t o = 0x2A + 6 * (size_t)n;
		if (o + 6 > g.size())
			break;
		int gx = g[o] | (g[o + 1] << 8), gy = g[o + 2] | (g[o + 3] << 8), gz = g[o + 4] | (g[o + 5] << 8);
		if (!(gx || gy || gz) || gz != z || gx < cacheX || gx >= cacheX + 40 || gy < cacheY || gy >= cacheY + 40)
			continue;
		int existing = -1;
		std::vector<int> here;
		_world.objectsAt(gx, gy, gz, here);
		for (int i : here)
			if (_world.objects[i].type == 0x55)
				existing = i;
		bool up = _phaseA < 15 || _phaseB < 15;
		if (up && existing < 0) {
			World::Obj gate;
			gate.status = 0;
			gate.x = (uint16_t)gx;
			gate.y = (uint16_t)gy;
			gate.z = (uint8_t)gz;
			gate.type = 0x55;
			gate.frame = 1;
			gate.quantity = 1;
			gate.quality = 0;
			gate.actor = -1;
			gate.parent = -1;
			_world.objects.push_back(gate);
			_world.addToMap((int)_world.objects.size() - 1);
		} else if (!up && existing >= 0) {
			_world.deleteObject(existing);
		}
	}
}

// bury_object (32AB5): a moonstone (type 0x49, its frame is the number of its gate) is buried where the acting member stands if the ground is soft (terrain tiles 1-7 and
// 16-111); that square becomes the place of the gate.
void Game::buryMoonstone(int idx) {
	int a = _world.actorObject(actingActor());
	if (a < 0)
		return;
	int px = _world.objects[a].x, py = _world.objects[a].y;
	int tile = _world.map.tile(z, px, py);
	if (!((tile >= 1 && tile <= 7) || (tile >= 0x10 && tile <= 0x6F))) {
		message("Cannot be buried here!\n");
		return;
	}
	message("buried.\n");
	size_t o = 0x2A + 6 * (size_t)(_world.objects[idx].frame & 7);
	std::vector<uint8_t> &g = _world.actors.globals;
	if (o + 6 <= g.size()) {
		g[o] = (uint8_t)px;
		g[o + 1] = (uint8_t)(px >> 8);
		g[o + 2] = (uint8_t)py;
		g[o + 3] = (uint8_t)(py >> 8);
		g[o + 4] = (uint8_t)z;
		g[o + 5] = 0;
	}
	_world.deleteObject(idx);
	placeGates();
}

// sub_1887A: to the place where the buried moonstone of gate `n` lies (objlist +0x1C1B, eight sets of x, y, z words); when it holds nothing the party stays where it is
void Game::gateTo(int n) {
	const std::vector<uint8_t> &g = _world.actors.globals;
	size_t o = 0x2A + 6 * (size_t)n;
	int gx = 0, gy = 0, gz = 0;
	if (o + 6 <= g.size()) {
		gx = g[o] | (g[o + 1] << 8);
		gy = g[o + 2] | (g[o + 3] << 8);
		gz = g[o + 4] | (g[o + 5] << 8);
	}
	if (gx || gy || gz)
		gateTravel(gx, gy, gz);
}

// sub_275BD, the part for the objects the party steps on: a blue moon gate (type 0x55) takes the party to the gate of one of the moons, a red one (0x54) to the
// place its quality names (the 24 places at ds:171C / 174E / 1780, one for each square of the 5 x 5 around the Orb's user).
bool Game::enterMoongate(int px, int py) {
	if (_aboard)
		return false;
	std::vector<int> here;
	_world.objectsAt(px, py, z, here);
	for (int idx : here) {
		const World::Obj &o = _world.objects[idx];
		if (o.type == 0x55) {
			if (gameClock.hour == 0 && gameClock.minute < 10) {
				gateTravel(0x18, 0x1D, 1);
				advanceTime(10);
			} else {
				int d = std::abs(7 - (int)_phaseA) - std::abs(7 - (int)_phaseB);
				bool first = d < 0 || (d == 0 && (gameClock.minute < 30) == (_phaseA < _phaseB));
				gateTo(first ? _gateA : _gateB);
			}
			return true;
		}
		if (o.type == 0x54) {
			static const uint16_t X[24] = {899, 935, 435, 503, 147, 919, 68, 307, 188, 159, 739, 0, 0, 0, 227, 23, 128, 108, 923, 295, 75, 327, 387, 831};
			static const uint16_t Y[24] = {499, 262, 395, 358, 883, 934, 45, 352, 45, 942, 699, 0, 0, 0, 131, 22, 86, 221, 876, 38, 507, 822, 787, 166};
			static const uint8_t Z[24] = {0, 0, 0, 0, 0, 0, 5, 0, 5, 0, 0, 0, 0, 0, 0, 1, 5, 5, 0, 0, 0, 0, 0, 0};
			int q = o.quality;
			if (q >= 1 && q <= 24)
				gateTravel(X[q - 1], Y[q - 1], Z[q - 1]);
			return true;
		}
	}
	return false;
}

// use_orb_of_the_moons (34E19): asks "Where: " for a square within two of the user, and a red moon gate appears there if the square can be entered.
// It works once Lord British has taught its use: bit 5 of his talk flags (byte_48B40 is actor_talk_flags[5], ds:B2EB + 5).
// APPROX(55): the square's test (`can_actor_enter`) is Movement's check for the leader; the object that is created lacks the animation
void Game::useOrb(int idx) {
	if (!(_world.actors.talkFlags[5] & 0x20)) {
		message("\nYou can't figure out how to use it.\n");
		return;
	}
	message("Where: ");
	_useItem = idx;
	_pending = 'o';
	_cursor = true;
	_cx = _cy = 5;
}

void Game::orbAt(int tx, int ty) {
	int item = _useItem;
	_useItem = -1;
	int mask = MapData::SURFACE_SIZE - 1;
	int dx = ((tx - x + 512) & mask) - 512, dy = ((ty - y + 512) & mask) - 512;
	if (std::abs(dx) > 2 || std::abs(dy) > 2) {
		message("Failed\n");
		return;
	}
	int q = dy == 0 && std::abs(dx) <= 1 ? 0 : (dy + 2) * 5 + dx + 3;
	MoveRules rules;
	bool free = _movement.check(tx, ty, z, _leaderObject, rules).passable;
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	for (int i : here)
		if (_world.objects[i].type == 0x12D || _world.objects[i].type == 0x12E)
			free = false;
	if (!free) {
		message("Failed\n");
		_world.deleteObject(item);
		return;
	}
	message("a red moon gate appears.\n");
	World::Obj gate;
	gate.status = 0;
	gate.x = (uint16_t)tx;
	gate.y = (uint16_t)ty;
	gate.z = (uint8_t)z;
	gate.type = 0x54;
	gate.frame = 0;
	gate.quantity = 1;
	gate.quality = (uint8_t)q;
	gate.actor = -1;
	gate.parent = -1;
	_world.objects.push_back(gate);
	_world.addToMap((int)_world.objects.size() - 1);
	dissolve();
}

} // namespace Ultima6
} // namespace Ultima6
