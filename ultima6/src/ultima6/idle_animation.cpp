#include "ultima6/session.h"
#include "engine/sfx.h"

#include <algorithm>
#include <vector>

#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

// sub_135C0 of Savage Empire (the second half of the routine that the redraw of the map starts with): every actor of the level of the party less than 6 squares away from it, in the order of the
// actors, may fidget. The people (0x136-0x146) change by chance (one in 31) to another frame of the direction they face unless it is a sitting one (frame 3 of its four); the other kinds
// each have their own rule, as read from the code: 0x123, 0x150 0x151 0x135 0x134 0x133 0x12E 0x12B, 0x14F 0x11B 0x12C 0x147 0x14A-0x14E, 0x128 0xED, 0x120, 0x148, the two-part creature 0x11E
// (a waterfall or the like: the head, the frames 3, 7, 11 and 15, drags the other half along), the hopping 0x11F and the 0x149 that swings to and fro one square along the way it faces
// (worktypes 0x8B-0x8E) every 50 redraws or so and is animated in four frames. The needle of the compass (the item 0x10B in the hands of the party member in front, which shows the
// direction of a place of the level, tile 0x158 + the direction) is the first part of the same routine and is not done here.
// sub_3725B (called by draw_map_view for every thing of the window): the four nearest noisy things, by the larger of the two offsets, the first of equals first. sub_37345 (at every idle
// redraw) lets them be heard in that order until one has made a sound. APPROX(134)
void Game::ambientSounds() {
	if (_world.game != GameId::Ultima6)
		return;
	struct Noisy {
		int type, far;
	} near[4];
	int count = 0;
	bool musician = false;
	const int cx = _eye ? _eyeX : x, cy = _eye ? _eyeY : y;
	const int mask = z == 0 ? 0x3FF : 0xFF;
	for (const World::Obj &o : _world.objects) {
		if (o.deleted || !o.onMap() || o.z != z || (((int)o.x - cx + 5) & mask) > 11 || (((int)o.y - cy + 5) & mask) > 11)
			continue;
		const int t = o.type;
		if (t != 0x9F && t != 0xEA && t != 0xEC && t != 0xA4 && t != 0xA5 && t != 0xC9 && t != 0x11F && t != 0x121 && t != 0x122 && t != 0x130 && t != 0x13D && t != 0x13F && t != 0x133 && t != 0x188)
			continue;
		musician |= t == 0x188;
		auto apart = [&](int a, int b) {
			const int d = (a - b) & mask;
			return std::min(d, mask + 1 - d);
		};
		const int far = std::max(apart(o.x, cx), apart(o.y, cy));
		int at = 0;
		while (at < count && near[at].far <= far)
			++at;
		if (at >= 4)
			continue;
		for (int i = std::min(count, 3); i > at; --i)
			near[i] = near[i - 1];
		near[at] = {t, far};
		if (count < 4)
			++count;
	}
	auto roll = [&](int lo, int hi) { return lo + (int)(_noises.next() % (unsigned)(hi - lo + 1)); };
	if (musician && !_musicianSeen) { // the musician comes into view: one of the two tunes from its start
		_tune = roll(0, 1);
		_tuneAt = 0;
	}
	_musicianSeen = musician;
	// the two tunes of the harpsichord (ds:2951) in the twelve notes of ds:28C2; 0 is a rest
	static const std::vector<uint8_t> TUNES[2] = {
		{2, 6, 6, 0, 0, 2, 7, 7, 0, 0, 6, 11, 8, 11, 9, 6, 8, 7, 2, 6, 0, 0, 0, 2, 7, 0, 0, 0, 6, 11, 8, 7, 8, 6, 0, 0, 0, 7, 10, 10, 11, 7, 8, 10, 11, 7, 6, 8, 7, 6, 5, 3, 2},
		{3, 4, 6, 0, 12, 0, 0, 0, 9, 9, 11, 9, 8, 9, 7, 0, 2, 3, 4, 0, 11, 0, 0, 0, 8, 8, 9, 8, 7, 8, 6, 0, 3, 4, 6, 0, 12, 0, 9, 0, 9, 0, 11, 9, 8, 9, 7, 7, 8, 9, 11, 0, 7, 0, 8, 0, 6, 0, 9, 0, 0, 0, 0, 0}};
	static const int NOTES[12] = {3116, 3497, 3926, 4159, 4406, 4668, 5240, 5882, 6231, 6602, 6995, 7851};
	for (int i = 0; i < count; ++i) {
		const int far = near[i].far;
		int effect = 0, param = far;
		switch (near[i].type) {
		case 0x9F: // a clock: the strokes of the hour, else tick and tock
			if (_chimes && !(_animTick & 3))
				effect = Sfx::AMBIENT_CHIME;
			else if (!(_animTick & 15))
				effect = Sfx::AMBIENT_TICK;
			else if ((_animTick & 15) == 8)
				effect = Sfx::AMBIENT_TOCK;
			break;
		case 0xEC: // the bell while it is rung
			if (_creatures.tolls && !(_animTick & 15))
				effect = Sfx::AMBIENT_CHIME;
			break;
		case 0xA4: case 0xC9: case 0x130: case 0x13D: // the fires
			if (roll(0, 3) == 0)
				effect = Sfx::AMBIENT_FIRE;
			break;
		case 0x13F:
			if (roll(0, 1) == 0)
				effect = Sfx::AMBIENT_FIELD;
			break;
		case 0xEA:
			effect = Sfx::AMBIENT_FOUNTAIN;
			break;
		case 0x11F:
			effect = Sfx::AMBIENT_WHEEL;
			break;
		case 0x188: { // the musician's next note, heard when no music plays
			const int note = TUNES[_tune][_tuneAt];
			if (note && _music == 0) {
				effect = 0x12;
				param = NOTES[note - 1];
			}
			if (++_tuneAt >= (int)TUNES[_tune].size())
				_tuneAt = 0;
			break;
		}
		}
		if (effect) {
			sfx(effect, param);
			break; // one sound a redraw (word_4010E)
		}
	}
	if (_chimes && !(_animTick & 3))
		--_chimes;
	if (_creatures.tolls && !(_animTick & 15))
		--_creatures.tolls;
}

void Game::idleAnimation() {
	if (_world.game == GameId::Ultima6) {
		if (_timeStop <= 0)
			idleAnimationU6();
		return;
	}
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

// animate_tiles of Ultima VI (12043-128DB), the part after the tiles that the key poll lets run (word_3DB8E): every actor of the level of the party less than 6 squares away from it that
// is not asleep, paralysed or dead (status 0x16) may fidget by chance. The people and the creatures each have their own rule, as read from the code: the animals 0x178-0x19A (but 0x184)
// move among the frames 0-2 of their group of four (0x187 and 0x181, the rabbit-like pair, turn into one another, 0x17F, 0x188 ...), 0x16B (groups of 3), 0x16A (groups of 12: the
// frames 3, 7 and 11 of each), the people 0x157 0x160 0x161 0x159 0x175 and the others, 0x176 (with the 0x1A9 pieces round it), the dragon 0x19B (and its four pieces) and the big
// creatures (>= 0x1AA, with their rear piece) that flip between two frames. APPROX(75): once for each animate() of the host
void Game::idleAnimationU6() {
	auto rnd = [&](int lo, int hi) { return lo + (int)(_rng.next() % (unsigned)(hi - lo + 1)); };
	static const int DX8[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY8[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	ObjList &al = _world.actors;
	const int mask = z == 0 ? 0x3FF : 0xFF;
	for (int a = 0; a < 0x100; ++a) {
		int k = _world.actorObject(a);
		if (k < 0)
			continue;
		World::Obj &o = _world.objects[k];
		if ((o.type == 0 && o.frame == 0) || o.z != z || std::abs((int)o.x - x) >= 6 || std::abs((int)o.y - y) >= 6 || (al.status[a] & 0x16))
			continue;
		const int type = o.type;
		int si = o.frame;
		int base = si & 0xFC; // var_8
		int newType = -1;
		// a frame stored with the type of the other piece (the object touched by the fidget)
		auto toggleBit0 = [&](int idx) {
			World::Obj &p = _world.objects[idx];
			p.frame = (uint8_t)((p.frame ^ 1) & 0x3F);
		};
		auto rearPiece = [&]() { // find_rear_piece (19143): the other half of a big creature, found by the side its tile says it is on; itself if there is none
			static const uint8_t SIDE[4] = {0x80, 0x40, 0x20, 0x10}, NEED[4] = {0x20, 0x10, 0x80, 0x40};
			static const int DXS[4] = {0, 1, 0, -1}, DYS[4] = {-1, 0, 1, 0};
			int hf = _world.flags.flags1[(_world.baseTile.firstTile[type] + o.frame) & (TileFlags::TILES - 1)] & 0xF0;
			for (int s = 0; s < 4; ++s) {
				if (hf != SIDE[s])
					continue;
				std::vector<Movement::Touch> there;
				_movement.touching((o.x + DXS[s]) & mask, (o.y + DYS[s]) & mask, z, there);
				for (const Movement::Touch &t : there) {
					const World::Obj &p = _world.objects[t.object];
					if (p.type == type && (_world.flags.flags1[(_world.baseTile.firstTile[p.type] + p.frame) & (TileFlags::TILES - 1)] & NEED[s]))
						return t.object;
				}
			}
			return k;
		};
		if (type >= 0x178 && type <= 0x19A && type != 0x184) {
			if (type == 0x187) {
				if (rnd(0, 3) == 0) {
					si ^= 1;
				} else if (rnd(0, 15) == 0) {
					newType = 0x181;
					si = 0;
					base = 8;
				}
			} else if (type == 0x188) {
				if (rnd(0, 1) != 0)
					si ^= 1;
			} else if (type == 0x17F) {
				si &= 3;
				if (rnd(0, 1) != 0 && si < 3)
					si = si + 1 > 2 ? 0 : si + 1;
			} else {
				switch (si & 3) {
				case 0:
				case 2:
					if (rnd(0, 31) == 0)
						si = 1;
					break;
				case 1:
					if (rnd(0, 63) == 0)
						si = rnd(0, 2);
					break;
				default:
					break;
				}
				if (type == 0x181 && al.worktype[a] == 0x94 && rnd(0, 15) == 0) {
					newType = 0x187;
					si = 0;
					base = 0;
				}
			}
		} else if (type == 0x16B) {
			base = si - si % 3;
			si %= 3;
			if (si == 1) {
				if (rnd(0, 63) == 0)
					si = rnd(0, 2);
			} else if (rnd(0, 31) == 0) {
				si = 1;
			}
		} else if (type == 0x16A) {
			base = si - si % 12;
			si %= 12;
			if (si == 3) {
				if (rnd(0, 31) == 0)
					si = 7;
			} else if (si == 7) {
				if (rnd(0, 63) == 0)
					si = rnd(0, 1) == 0 ? 0x0B : 3;
			} else if (si == 0x0B) {
				if (rnd(0, 31) == 0)
					si = 7;
			}
			base += si;
			si = 0;
		} else if ((type >= 0x16F && type <= 0x174) || type == 0x16D) {
			if (rnd(0, 7) == 0)
				si ^= 1;
		} else if (type == 0x158 || type == 0x16C) {
			if (rnd(0, 1) != 0) {
				uint8_t &f = al.movementFlags[a];
				if (f & 0x80) {
					if (++si >= 3) {
						si = 3;
						f &= 0x7F;
					}
				} else if (--si <= 0) {
					si = 0;
					f |= 0x80;
				}
			}
		} else if (type == 0x163 || type == 0x15B || type == 0x168) {
			if (rnd(0, 1) != 0)
				si = ++si > 3 ? 0 : si;
		} else if (type == 0x157 || type == 0x160 || type == 0x161) {
			if (type == 0x157 || rnd(0, 1) != 0)
				si = rnd(0, 3);
		} else if (type == 0x175 || type == 0x159) {
			if (rnd(0, 1) != 0)
				si = rnd(0, 15) != 0 ? rnd(0, 2) : 3;
		} else if (type == 0x165) {
			if (si != 0 && rnd(0, 1) != 0) {
				uint8_t &f = al.movementFlags[a];
				if (f & 0x80)
					--si;
				else
					++si;
				if (si > 3) {
					si = 2;
					f |= 0x80;
				}
				if (si < 1) {
					si = 2;
					f &= 0x7F;
				}
			}
		} else if (type == 0x164) {
			if (si < 3) {
				if (rnd(0, 31) == 0)
					si = 3;
				else if (rnd(0, 1) != 0)
					si = si + 1 > 2 ? 0 : si + 1;
			}
		} else if (type == 0x176) {
			for (int e = 0; e < 8; ++e) {
				std::vector<Movement::Touch> there;
				_movement.touching((o.x + DX8[e]) & mask, (o.y + DY8[e]) & mask, z, there);
				for (const Movement::Touch &t : there) {
					World::Obj &p = _world.objects[t.object];
					if (p.type != 0x1A9 || (p.frame >> 2) != e)
						continue;
					if (rnd(0, 1) != 0)
						p.frame = (uint8_t)(((p.frame & 0x1C) + ((p.frame + 1) & 3)) & 0x3F);
					break;
				}
			}
			si = o.frame;
			if (rnd(0, 1) != 0) {
				uint8_t &f = al.movementFlags[a];
				if (si == 0 || (si < 3 && rnd(0, 4) == 0))
					f |= 0x80;
				if (si == 3 || (si > 0 && rnd(0, 4) == 0))
					f &= 0x7F;
				si = (f & 0x80) ? si + 1 : si - 1;
			}
		} else if (type == 0x19B) {
			if (rnd(0, 1) != 0)
				si ^= 1;
			static const uint8_t DRAGON[16] = {8, 32, 16, 24, 26, 10, 34, 18, 20, 28, 12, 36, 38, 22, 30, 14};
			for (int e = 0; e < 8; e += 2) {
				std::vector<Movement::Touch> there;
				_movement.touching((o.x + DX8[e]) & mask, (o.y + DY8[e]) & mask, z, there);
				int piece = -1;
				for (const Movement::Touch &t : there) {
					const World::Obj &p = _world.objects[t.object];
					if (p.type == 0x19B && (p.frame & 0x3E) == DRAGON[(e >> 1) + ((o.frame & 6) << 1)]) {
						piece = t.object;
						break;
					}
				}
				if (piece < 0)
					continue;
				World::Obj &p = _world.objects[piece];
				if (p.frame >= 0x18)
					p.frame = (uint8_t)((p.frame & 0x38) | (si & 7));
				else if (rnd(0, 7) == 0)
					p.frame = (uint8_t)((p.frame ^ 1) & 0x3F);
			}
		} else if (type == 0x15C || type == 0x15D || type == 0x15E || type == 0x156 || type == 0x166 || type == 0x169 || type >= 0x1AA || type == 0x15F || type == 0x15A) {
			if (rnd(0, 7) == 0 && (type != 0x1AC || rnd(0, 3) == 0)) {
				si ^= 1;
				int piece = rearPiece();
				if (piece >= 0)
					toggleBit0(piece);
			}
		}
		if (newType >= 0)
			o.type = (uint16_t)newType;
		o.frame = (uint8_t)(((si & 3) + base) & 0x3F);
	}
}

} // namespace Ultima6
} // namespace Ultima6
