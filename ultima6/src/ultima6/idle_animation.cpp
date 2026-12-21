#include "ultima6/session.h"

#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

// sub_135C0 of Savage Empire (the second half of the routine that the redraw of the map starts with): every actor of the level of the party less than 6 squares away from it, in the order of the
// actors, may fidget. The people (0x136-0x146) change by chance (one in 31) to another frame of the direction they face unless it is a sitting one (frame 3 of its four); the other kinds
// each have their own rule, as read from the code: 0x123, 0x150 0x151 0x135 0x134 0x133 0x12E 0x12B, 0x14F 0x11B 0x12C 0x147 0x14A-0x14E, 0x128 0xED, 0x120, 0x148, the two-part creature 0x11E
// (a waterfall or the like: the head, the frames 3, 7, 11 and 15, drags the other half along), the hopping 0x11F and the 0x149 that swings to and fro one square along the way it faces
// (worktypes 0x8B-0x8E) every 50 redraws or so and is animated in four frames. The needle of the compass (the item 0x10B in the hands of the party member in front, which shows the
// direction of a place of the level, tile 0x158 + the direction) is the first part of the same routine and is not done here.
void Game::idleAnimation() {
	if (_world.game != GameId::SavageEmpire)
		return;
	auto rnd = [&](int lo, int hi) { return lo + (int)(_rng.next() % (unsigned)(hi - lo + 1)); };
	// the compass: the needle of the item 0x10B carried by the member shown on the party page points to a place of the level (sub_135C0 13652-1374D): the vector from there to the party
	// as (x - tx, ty - y) and the eight directions it falls into by the ratio of 2 to 1; the tile of the item is shown as 0x158 + that direction
	if (_panelMember >= 0 && _panelMember < _world.actors.partySize && z >= 0 && z <= 3 && z != 2) {
		std::vector<int> inv;
		_world.inventory(_world.actors.partyRoster[_panelMember], inv);
		for (int i : inv) {
			if (_world.objects[i].type != 0x10B)
				continue;
			static const int TX[4] = {368, 67, 0, 157}, TY[4] = {336, 67, 0, 137};
			int c = x - TX[z], e = TY[z] - y, d;
			if (c == 0 && e == 0)
				break;
			if (std::abs(c) * 2 <= e)
				d = 4;
			else if (std::abs(c) * 2 <= -e)
				d = 0;
			else if (c > 0)
				d = e * 2 >= c ? 5 : (e * 2 >= -c ? 6 : 7);
			else
				d = e * 2 >= -c ? 3 : (e * 2 >= c ? 2 : 1);
			if (d != _compassShown) {
				_renderer.setExtraRemap(_world.baseTile.firstTile[0x10B] + _world.objects[i].frame, 0x158 + d);
				_compassShown = d;
			}
			break;
		}
	}
	const bool tick = rnd(0, 15) == 0; // var_8
	if (_idleStep <= 0x1E) {
		_idleSign = _idleSign > 0 ? -1 : 1;
		_idleStep = 0x50;
	} else {
		--_idleStep;
	}
	ObjList &al = _world.actors;
	const int mask = z == 0 ? 0x3FF : 0xFF;
	(void)mask;
	for (int a = 0; a < 0x100; ++a) {
		int k = _world.actorObject(a);
		if (k < 0)
			continue;
		World::Obj &o = _world.objects[k];
		if (o.z != z || std::abs((int)o.x - x) >= 6 || std::abs((int)o.y - y) >= 6)
			continue;
		const int type = o.type, di = o.frame;
		auto setFrame = [&](int f) { o.frame = (uint8_t)(f & 0x3F); };
		if (type >= 0x136 && type <= 0x146) {
			if ((di + 1) % 4 != 0 && rnd(0, 30) == 0)
				setFrame((di >> 2) * 4 + rnd(0, 2));
		} else if (type == 0x123) {
			if (rnd(0, 5) == 0)
				setFrame(rnd(0, 3));
		} else if (type == 0x150 || type == 0x151 || type == 0x135 || type == 0x134 || type == 0x133 || type == 0x12E || type == 0x12B) {
			if (rnd(0, 30) == 0)
				setFrame(((di >> 1) << 1) + rnd(0, 1));
		} else if (type == 0x14F || type == 0x11B || type == 0x12C || type == 0x147 || (type >= 0x14A && type <= 0x14E)) {
			if (rnd(0, 30) == 0)
				setFrame(((di >> 2) << 2) + rnd(0, 1) * 2 + 1);
		} else if (type == 0x128 || type == 0xED) {
			if (rnd(0, 30) == 0)
				setFrame(((di >> 3) << 3) + rnd(0, 1) * 4 + 3);
		} else if (type == 0x120) {
			if (rnd(0, 30) == 0)
				setFrame((di / 6) * 6 + rnd(0, 2) * 2 + 1);
		} else if (type == 0x149) {
			if (_idleStep <= 0x1E) {
				int nx = o.x, ny = o.y;
				switch (al.worktype[a]) {
				case 0x8B: ny = o.y - _idleSign; break;
				case 0x8C: nx = o.x + _idleSign; break;
				case 0x8D: ny = o.y + _idleSign; break;
				case 0x8E: nx = o.x - _idleSign; break;
				default: break;
				}
				nx &= z == 0 ? 0x3FF : 0xFF;
				ny &= z == 0 ? 0x3FF : 0xFF;
				MoveRules rules;
				if (_movement.check(nx, ny, z, k, rules).passable)
					_world.moveObject(k, nx, ny, z);
			}
			if (_idleCount[a] == 0) {
				setFrame((di + 1) % 4 == 0 ? (di >> 2) << 2 : di + 1);
				_idleCount[a] = (uint8_t)(_idleStep >> 3);
			} else {
				--_idleCount[a];
			}
		} else if (type == 0x11E) {
			if (!(di & 2))
				continue; // the other half
			if (_idleCount[a] != 0) {
				--_idleCount[a];
				continue;
			}
			auto partner = [&]() {
				std::vector<int> there;
				_world.objectsAt((o.x - 2) & (z == 0 ? 0x3FF : 0xFF), o.y, z, there);
				for (int i : there)
					if (_world.objects[i].type == 0x11E)
						return i;
				return -1;
			};
			if (di == 0x0F) {
				if (tick) {
					setFrame(3);
					int p = partner();
					if (p >= 0)
						_world.objects[p].frame = 1;
				}
			} else {
				setFrame(di + 4);
				int p = partner();
				if (p >= 0)
					_world.objects[p].frame = (uint8_t)((di + 2) & 0x3F);
			}
			_idleCount[a] = 5;
		} else if (type == 0x11F) {
			if (_idleCount[a] != 0) {
				--_idleCount[a];
				continue;
			}
			if (di > 0x0B) {
				bool hop = false;
				if (rnd(0, 15) == 0) {
					std::vector<Movement::Touch> there;
					_movement.touching((o.x + 1) & (z == 0 ? 0x3FF : 0xFF), o.y, z, there);
					if (there.empty()) {
						setFrame(0x0B);
						_idleFlag[a] = 1;
						_world.moveObject(k, (o.x + 1) & (z == 0 ? 0x3FF : 0xFF), o.y, z);
						hop = true;
					}
				}
				if (!hop)
					setFrame(di == 0x0F ? 12 : di + 1);
			} else if (di == 0x0B) {
				if (_idleFlag[a] == 1) {
					setFrame(3);
					_idleFlag[a] = 0;
				} else {
					_world.moveObject(k, (o.x - 1) & (z == 0 ? 0x3FF : 0xFF), o.y, z);
					setFrame(12);
				}
			} else if (rnd(0, 15) == 0) {
				setFrame(0x0B);
				_idleFlag[a] = 0;
			} else {
				setFrame(di == 3 ? 7 : 3);
			}
			_idleCount[a] = 10;
		} else if (type == 0x148) {
			if (di > 3 && rnd(0, 3) == 0)
				setFrame(rnd(0, 3) + 4);
		}
	}
}

} // namespace Ultima6
} // namespace Ultima6
