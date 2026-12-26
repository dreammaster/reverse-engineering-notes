#include "ultima6/flight.h"
#include "ultima6/session.h"

#include "ultima6/describe.h"
#include "ultima6/equipment.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace Ultima6 {
namespace Ultima6 {

// The 85 object types cmd_use accepts (the table at cs:6467 and ds:1C30; sub_2F86E tests a type against it). Handlers not written yet are marked below.
static const uint16_t USE_TYPES[85] = {
	0x3E, 0x3F, 0x40, 0x49, 0x4D, 0x4E, 0x57, 0x5A, 0x5D, 0x5F, 0x60, 0x61, 0x62, 0x67, 0x68, 0x73, 0x74, 0x75, 0x7A, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x87, 0x91,
	0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0xA4, 0xA9, 0xAE, 0xB4, 0xB5, 0xB6, 0xB8, 0xBA, 0xC0, 0xCE, 0xD1, 0xD2, 0xD4, 0xDD, 0xDF, 0xE9, 0xEA, 0xEC, 0xF2, 0xF3, 0xF4,
	0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFD, 0x108, 0x109, 0x10C, 0x10E, 0x113, 0x116, 0x118, 0x120, 0x128, 0x129, 0x12A, 0x12B, 0x12C, 0x131, 0x139, 0x14E, 0x19C, 0x19E,
	0x19F, 0x1A3, 0x1A4, 0x1A7, 0x1AC, 0x1AE, 0x1AF};

static bool usable(int type) {
	for (uint16_t t : USE_TYPES)
		if (t == type)
			return true;
	return false;
}

static bool isFood(int type) {
	switch (type) {
	case 0x5F: case 0x60: case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x87: case 0xB4: case 0xB8: case 0xD1: case 0xD2: case 0x109:
		return true;
	default:
		return false;
	}
}

static bool isSearchable(int type) {
	switch (type) {
	case 0xBA: case 0xC0: case 0x10E: case 0x19C: case 0x19E: case 0x19F: case 0x1A7:
		return true;
	default:
		return false;
	}
}

static bool isLight(int type) {
	return type == 0x7A || type == 0x91 || type == 0xA4 || type == 0xCE || type == 0xFD;
}

int Game::actingActor() const {
	return _world.actors.partyRoster[_member];
}

bool Game::carriedObject(const World::Obj &o) const {
	return o.location() == ObjRecord::IN_INVENTORY || o.location() == ObjRecord::READIED;
}

// One of a stack is used up (a byte quantity above 1 counts down), anything else is deleted (sub_1AC65).
void Game::consumeOne(int idx) {
	World::Obj &o = _world.objects[idx];
	if (_world.isStackable(o.type) && o.quantity > 1)
		--o.quantity;
	else
		_world.deleteObject(idx);
}

// cmd_use (35809) after the target is chosen: what the object is called, then the handler of its type. The caller prints the next prompt.
void Game::useObject(int idx) {
	World::Obj &o = _world.objects[idx];
	bool carried = carriedObject(o);
	// cmd_use prints object_name alone (Martian Dreams: name_without_article of the thing's owner): the member's name, else the name of the tile, no article (compared with the running originals)
	message(_world.game == GameId::Ultima6 && o.type == 0x1AF ? std::string("horse") : bareName(o));
	message("\n");
	if (_world.game == GameId::MartianDreams || _world.game == GameId::SavageEmpire) {
		if (!carried && !_telekinesis) {
			if (_world.game == GameId::MartianDreams) { // sub_361AC: the reach of the first psychic power (a distance table, one square more for each level)
				int sx = _useSqX >= 0 ? _useSqX : o.x, sy = _useSqX >= 0 ? _useSqY : o.y;
				_useSqX = _useSqY = -1;
				if (!mdInReach(sx, sy))
					return;
			} else { // Savage Empire's cmd_use: one square (APPROX(79)); what is not usable is "Not possible." first, wherever it is (usable_types is asked before the reach, cmd_use 36039)
				int a = _world.actorObject(actingActor());
				if (a >= 0 && seUsable(o.type) && (std::abs((int)_world.objects[a].x - (int)o.x) > 1 || std::abs((int)_world.objects[a].y - (int)o.y) > 1)) {
					message("Out of range!\n");
					return;
				}
			}
		}
		if (_world.game == GameId::SavageEmpire)
			seUseObject(idx);
		else
			mdUseObject(idx);
		return;
	}
	if (!usable(o.type)) {
		message("\nNot usable\n");
		return;
	}
	if (_aboard && _world.game == GameId::Ultima6) { // sub_35785: aboard, the vehicles and a few other things (ds:1D59) are not to be used, but the vehicle itself and a ship from a skiff
		static const int NOT_ABOARD[10] = {0x1A7, 0x10E, 0xDD, 0x1A4, 0x1AE, 0x131, 0x19F, 0x19C, 0x19E, 0x4E};
		bool listed = false;
		for (int t : NOT_ABOARD)
			listed |= t == (int)o.type;
		if (listed && idx != _leaderObject && !(_world.objects[_leaderObject].type == 0x19E && o.type == 0x19C)) {
			message("\nNot while aboard ship!\n");
			return;
		}
	}
	if (!carried && !_telekinesis) {
		// within one square of the acting member, else "Out of range!"
		int a = _world.actorObject(actingActor());
		if (a >= 0 && (std::abs((int)_world.objects[a].x - (int)o.x) > 1 || std::abs((int)_world.objects[a].y - (int)o.y) > 1) && o.type != 0x1AE && o.type != 0x1AF && o.type != 0x1AC) {
			message("\nOut of range!\n");
			return;
		}
	}
	int type = o.type;
	if ((type >= 0x129 && type <= 0x12C) || type == 0x14E) {
		// cmd_use 35A27-35A9C: a door with something else lying on it, that is not to be ignored (tile flags3 0x10), and a secret door that is not on top, is "Not now!"
		std::vector<int> there;
		_world.objectsAt(o.x, o.y, o.z, there);
		if (!there.empty()) {
			const World::Obj &top = _world.objects[there.back()]; // sub_19C1A: the first object of the square in the chain, the top one (the last of objectsAt)
			bool notNow;
			if (type == 0x14E) {
				notNow = top.type != 0x14E;
			} else {
				int tile = _world.baseTile.firstTile[top.type] + top.frame;
				notNow = !(top.type >= 0x129 && top.type <= 0x12C) && !(_world.flags.flags3[tile & (TileFlags::TILES - 1)] & 0x10);
			}
			if (notNow) {
				message("\nNot now!\n");
				return;
			}
		}
	}
	if (type == 0x3E) {
		if (!useVortexCube())
			message("\nNo effect\n");
	} else if (type == 0x3F || type == 0x40) {
		// use_key_or_lockpick: on what?
		message("On ");
		_useItem = idx;
		_pending = 'k';
		return;
	} else if (isFood(type)) {
		message("\nYou eat the food.\n");
		consumeOne(idx);
	} else if (_world.game == GameId::Ultima6 && (type == 0x73 || type == 0x74 || type == 0x75)) { // use_drink (344FF): one is used up, the drunkenness goes up
		consumeOne(idx);
		_drunk = (_drunk + 1) & 0xFF;
		message("\nYou drink it.\n");
	} else if (isSearchable(type)) {
		if (!carried)
			searchHere(idx);
		else
			message("\nNot usable\n");
	} else if (type == 0x4E) {
		useStaff(idx);
	} else if (type == 0x62) {
		if (carried)
			message("\nNot usable\n");
		else
			useChest(idx, false, false, false);
	} else if (type >= 0x129 && type <= 0x12C) {
		message("\n");
		useKeyOnDoor(idx, false, false, false);
	} else if (isLight(type)) {
		extinguishLight(idx);
	} else if (type == 0xD4) {
		message("\nYou feel a breeze.\n");
	} else if (type == 0xA9) {
		sfx(0x16); // use_rubber_ducky
		message("\nSqueak!\n");
	} else if (type == 0x61) {
		message("\nYou study the scroll!\n");
		_scrollStudied = true;
	} else if (type == 0x113) {
		message("On whom: ");
		_useItem = idx;
		_pending = 'p';
		return;
	} else if (type == 0x1AC || type == 0xE9) {
		fillBucket(type == 0x1AC);
	} else if (type == 0xB5) {
		// use_churn: a bucket of milk becomes butter and an empty bucket
		int milk = findInInventory(0xB4);
		if (milk < 0) {
			message("\nYou need some milk.\n");
		} else {
			_world.deleteObject(milk);
			_world.addToInventory(actingActor(), 0x60, 0, 1);
			_world.addToInventory(actingActor(), 0xB2, 0, 1);
			message("\nDone\n");
		}
	} else if (type == 0xB6) {
		// use_beehive: a honey jar is filled
		int jar = findInInventory(0xB7);
		if (jar < 0) {
			message("\nYou need a honey jar.\n");
		} else {
			_world.objects[jar].type = 0xB8;
			message("\nDone\n");
		}
	} else if (type == 0x108) {
		useFishingPole();
	} else if (type == 0xDF) {
		// light_powder_keg: frame 0 is lit and explodes three minutes later (APPROX(51): the blast is simplified)
		if (o.frame != 0) {
			message("\nNo effect\n");
		} else if (_kegTimer) {
			message("\nNot now\n");
		} else {
			o.frame = 1;
			_kegTimer = 3;
			_kegObject = idx;
			message("\nPowder lit!\n");
		}
	} else if (type == 0xDD) {
		// use_cannon (330C5): "Fire!". From the cannon along its facing (frame 0 north, 1 east, 2 south, 3 west; ds:1D02/1D06) the first of the next five squares whose top thing is a person is the
		// target (six squares off when there is none); the ball (fly_missile through line_of_fire, tile 0x18F, reach 5) flies to it and stops at the last square it could enter. When it did not
		// get there the burst (blast_actors, whose list the cannon ignores) is a square further on; whatever is on top of the square the ball ended on, if it does not stack, takes 1-60 (actor_dies).
		// The cannon blows up no doors of itself (a door that is hit loses strength like any thing).
		message("\nFire!\n");
		static const int CX[4] = {0, 1, 0, -1}, CY[4] = {-1, 0, 1, 0};
		int dir = o.frame & 3, mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
		int di = 1;
		for (; di < 6; ++di) {
			std::vector<int> there;
			_world.objectsAt((o.x + CX[dir] * di) & mask, (o.y + CY[dir] * di) & mask, z, there);
			if (!there.empty() && _world.objects[there.back()].actor >= 0) // (the top thing of a square is the last of objectsAt)
				break;
		}
		std::vector<std::pair<int, int>> path;
		bool reached = _world.boltPath(z, o.x, o.y, o.x + CX[dir] * di, o.y + CY[dir] * di, 5, path);
		int ex = path.empty() ? o.x : path.back().first, ey = path.empty() ? o.y : path.back().second;
		flyMissiles(0x18F, 0, z, o.x, o.y, {{o.x + CX[dir] * di, o.y + CY[dir] * di}}, 5);
		if (!reached) {
			ex += CX[dir];
			ey += CY[dir];
			std::vector<int> ignored; // (blast_actors 0x189: the cannon takes no notice of who is in it)
			blastActors(ex, ey, ignored);
		}
		std::vector<int> top;
		_world.objectsAt(ex & mask, ey & mask, z, top);
		if (!top.empty()) {
			int hit = top.back();
			if (_world.objects[hit].actor >= 0)
				_combat.applyDamage(actingActor(), _world.objects[hit].actor, 1 + (int)(_rng.next() % 60));
			else if (!_world.isStackable(_world.objects[hit].type))
				hurtThing(hit, 1 + (int)(_rng.next() % 60));
		}
	} else if (type == 0x99 || type == 0x9C || type == 0x9D || type == 0x9E || type == 0x128) {
		// play_instrument (329EA): no text; the digit keys play notes until another key is pressed (cmd_use's table: the harp 0x9D plays effect 2, the harpsichord 0x9C 3, the lute 0x9E 0x12, the panpipes 0x99 0x13, the xylophone 0x128 0x14)
		_instrument = type == 0x9D ? 2 : type == 0x9C ? 3 : type == 0x9E ? 0x12 : type == 0x99 ? 0x13 : 0x14;
	} else if (type == 0xEC || type == 0x1A3) {
		// ring_bell: an animation and a sound, no text
		} else if (type == 0x5D) {
		// use_sextant (2536C): latitude and longitude in degrees ({ is the degree sign of the font), only on the surface and on level 5
		if (z != 0 && z != 5) {
			message("\nNot usable\n");
		} else {
			int sx = z ? x * 4 : x, sy = z ? y * 4 : y;
			int lat = (sy - 360) >> 3, lon = (sx - 304) >> 3;
			message("\n" + std::to_string(std::abs(lat)) + "{" + (lat > 0 ? "S" : "N"));
			message(", " + std::to_string(std::abs(lon)) + "{" + (lon > 0 ? "E\n" : "W\n"));
		}
	} else if (type == 0xEA) {
		// use_fountain (3452B): a wish that is one of five foods gives some food one time in five
		message("Make a wish?");
		_useItem = idx;
		_pending = 'w';
		return;
	} else if (type >= 0xF2 && type <= 0xF9) {
		message("Mantra: ");
		_useItem = idx;
		_textActive = true;
		_textBuf.clear();
		_textMax = 4;
		_textPurpose = 1;
		return;
	} else if (type == 0x4D) {
		// use_gems (3282F): the overhead map (sub_39866) is shown and one gem is used up
		_gem = true;
		consumeOne(idx);
		_world.spendMoves(actingActor(), 5);
		return;
	} else if (type == 0x120) {
		operateDrawbridge(idx);
	} else if (type == 0x1A4) {
		// sub_34053 (the balloon, on the surface or on level 5 only): it is used up and a balloon (0x1A7, frame 3) is set up on the first free square next to the user
		if (z != 0 && z != 5) {
			message("\nNot usable\n");
		} else {
			int a = _world.actorObject(actingActor());
			int ax = _world.objects[a].x, ay = _world.objects[a].y;
			_world.deleteObject(idx);
			bool placed = false;
			MoveRules rules;
			rules.partyMayShuffle = false;
			for (int dx = -1; dx <= 1 && !placed; ++dx)
				for (int dy = -1; dy <= 1 && !placed; ++dy) {
					if (!dx && !dy)
						continue;
					if (!_movement.check(ax + dx, ay + dy, z, _leaderObject, rules).passable)
						continue;
					World::Obj b;
					b.status = 0;
					b.x = (uint16_t)(ax + dx);
					b.y = (uint16_t)(ay + dy);
					b.z = (uint8_t)z;
					b.type = 0x1A7;
					b.frame = 3;
					b.quantity = 1;
					b.quality = 0;
					b.actor = -1;
					b.parent = -1;
					_world.objects.push_back(b);
					_world.addToMap((int)_world.objects.size() - 1);
					message("\nDone!\n");
					placed = true;
				}
			if (!placed)
				message("\nNo room!\n");
		}
	} else if (type == 0x139) {
		useSilverHorn();
	} else if (type == 0x116 || type == 0x118) {
		// operate_passthrough (35482): frame 0 is shut; opening slides it one square north (0x116) or west (0x118) and sets bit 1 of the frame, shutting slides it back
		// unless somebody stands in that square
		int f = o.frame, ox = o.x, oy = o.y, oz = o.z;
		if (f == 0) {
			_world.moveObject(idx, type == 0x116 ? ox : ox - 1, type == 0x116 ? oy - 1 : oy, oz);
			_world.objects[idx].frame = (uint8_t)(f | 2);
			message("\nOpen the passthrough.\n");
		} else {
			int nx = type == 0x116 ? ox : ox + 1, ny = type == 0x116 ? oy + 1 : oy;
			std::vector<int> there;
			_world.objectsAt(nx, ny, oz, there);
			bool blocked = false;
			for (int t : there)
				blocked |= _world.objects[t].actor >= 0;
			if (blocked) {
				message("\nNot now!\n");
			} else {
				_world.moveObject(idx, nx, ny, oz);
				_world.objects[idx].frame = (uint8_t)(f & 1);
				message("\nClose the passthrough.\n");
			}
		}
	} else if (type == 0x9B) {
		// use_crystal_ball (34FC5): the user (trap_victim) is hurt, 1-10 points, when a roll of 1-30 is below half of 45 less its intelligence (sub_323F1: a clever user is safe);
		// else a place given by latitude and longitude is shown until a key is pressed
		{
			int victim = actingActor();
			if (1 + (int)(_rng.next() % 30) < (45 - _world.actors.intelligence[victim]) / 2) {
				_combat.applyDamage(0, victim, 1 + (int)(_rng.next() % 10));
				message("\n");
				return;
			}
		}
		message("\nEnter degrees followed by N, S, E or W.\n\nAt latitude=");
		_textActive = true;
		_textBuf.clear();
		_textMax = 4;
		_textPurpose = 3;
		return;
	} else if (type == 0x9A) {
		message("Direction-");
		_useItem = idx;
		_pending = 'e';
		return;
	} else if (type == 0x67 || type == 0x68) {
		message("Direction:");
		_useItem = idx;
		_pending = 'v';
		return;
	} else if (type == 0x49) {
		buryMoonstone(idx);
	} else if (type == 0x57) {
		useOrb(idx);
		if (_pending)
			return;
	} else if (type == 0x10C || type == 0xAE) {
		useLever(idx);
	} else if (type == 0x14E) {
		World::Obj &d = _world.objects[idx];
		d.frame = (uint8_t)((d.frame == 1 || d.frame == 3) ? d.frame - 1 : d.frame + 1); // APPROX(46)
	} else if (type == 0x131) {
		if (_solo >= 0)
			message("\nNot in solo mode.\n"); // cmd_use 35DCD
		else
			useLadder(idx);
	} else if (type == 0x5A && !carried) {
		// use_torch (32661) for a torch that lies on the ground: with no hand free it cannot be held; one of a stack is split off (where it lies); the torch is lit (frame 1, status 0x80,
		// burning for 200 minutes) wherever it is
		Equipment::Slots slots = Equipment::of(_world, actingActor());
		if (slots.twoHanded || (slots.object[2] >= 0 && slots.object[5] >= 0)) {
			message("\nNo free hand to hold the torch.\n");
		} else {
			int target = idx;
			if (_world.objects[idx].quantity > 1) {
				World::Obj one = _world.objects[idx];
				--_world.objects[idx].quantity;
				one.quantity = 1;
				_world.objects.push_back(one);
				target = (int)_world.objects.size() - 1;
				_world.addToMap(target);
			}
			World::Obj &t = _world.objects[target];
			t.status |= 0x80;
			t.frame = 1;
			t.quantity = 200;
			message("\nTorch is lit.\n");
		}
	} else {
		message("\nNot usable\n");
	}
	_world.spendMoves(actingActor(), 5); // the common tail of cmd_use: spend_moves(5)
}

// use_key_on_door (320D4): `lock` locks or unlocks (a key was used), `magic` locks by magic, `unlock` unlocks by magic. Door frames: 0-3 open, 4-7 closed,
// 8-11 locked, 12-15 magically locked.
void Game::useKeyOnDoor(int idx, bool lock, bool magic, bool unlock) {
	World::Obj &o = _world.objects[idx];
	int f = o.frame;
	if (f < 4) {
		if (!lock && !magic && !unlock) {
			message("closed!\n");
			o.frame = (uint8_t)(f ^ 4);
		} else {
			message("Can't (Un)lock an opened door\n");
		}
	} else if (f < 8) {
		if (lock) {
			message("locked!\n");
			o.frame = (uint8_t)(f ^ 0xC);
		} else if (magic) {
			message("magically locked!\n");
			o.frame = (uint8_t)(f ^ 8);
		} else {
			if (trapIn(idx))
				triggerTrap(idx);
			else
				message("opened!\n");
			_world.objects[idx].frame = (uint8_t)(f ^ 4);
		}
	} else if (f < 12) {
		if (lock) {
			message("unlocked!\n");
			o.frame = (uint8_t)(f ^ 0xC);
		} else if (magic) {
			message("magically locked!\n");
			o.frame = (uint8_t)(f ^ 4);
		} else {
			message("locked\n");
		}
	} else if (unlock) {
		message("unlocked!\n");
		o.frame = (uint8_t)(f ^ 8);
	} else {
		message("magically locked!\n");
	}
}

// use_door (3224C), the chest: frame 0 open, 1 closed, 2 locked, 3 magically locked. Opening one lets its contents spill out (search_here).
void Game::useChest(int idx, bool lock, bool magic, bool unlock) {
	World::Obj &o = _world.objects[idx];
	int f = o.frame;
	message("\n");
	bool noEffect = false;
	if (f == 0) {
		if (lock || magic || unlock) {
			noEffect = true;
		} else {
			message("closed!\n");
			o.frame = 1;
		}
	} else if (f == 1) {
		if (!lock && !magic && !unlock) {
			if (trapIn(idx))
				triggerTrap(idx);
			message("opened!\n");
			_world.objects[idx].frame = 0;
			searchHere(idx);
		} else if (lock) {
			message("locked!\n");
			o.frame = 2;
		} else {
			noEffect = true;
			if (magic) {
				message("magically locked!\n");
				o.frame = 3;
				noEffect = false;
			}
		}
	} else if (f == 2) {
		if (lock) {
			message("unlocked!\n");
			o.frame = 1;
		} else if (magic) {
			message("magically locked!\n");
			o.frame = 3;
		} else {
			noEffect = true;
		}
	} else if (unlock) {
		message("unlocked!\n");
		o.frame = 1;
	} else {
		noEffect = true;
	}
	if (noEffect)
		message("No effect\n");
}

// search_here (30031): the contents of a container come out onto the square it stands on, named one by one.
void Game::searchHere(int idx) {
	World::Obj &o = _world.objects[idx];
	int a = _world.actorObject(actingActor());
	if (a < 0 || o.actor >= 0 || std::abs((int)_world.objects[a].x - (int)o.x) > 1 || std::abs((int)_world.objects[a].y - (int)o.y) > 1)
		return;
	if (_world.flags.flags1[(_world.baseTile.firstTile[o.type] + o.frame) & (TileFlags::TILES - 1)] & 0x08 || o.type == 0x39)
		return;
	message("\nSearching here, you find ");
	std::vector<int> contents;
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &c = _world.objects[i];
		if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx && c.type != 0x150 && c.type != 0x151)
			contents.push_back((int)i);
	}
	if (contents.empty()) {
		message("nothing.\n");
		return;
	}
	for (size_t n = 0; n < contents.size(); ++n) {
		World::Obj &c = _world.objects[contents[n]];
		message(Describe::object(_world, c));
		if (n + 2 < contents.size())
			message(", ");
		else if (n + 2 == contents.size())
			message(" and ");
		c.status = (uint8_t)(c.status & ~ObjRecord::LOCATION_MASK);
		c.parent = -1;
		c.x = o.x;
		c.y = o.y;
		c.z = o.z;
		_world.addToMap(contents[n]);
	}
	message(".\n");
}

// extinguish_light (32886): the name, then lit or doused (bit 0 of the frame).
void Game::extinguishLight(int idx) {
	World::Obj &o = _world.objects[idx];
	switch (o.type) {
	case 0xCE:
		message("brazier");
		break;
	case 0x91:
		message("candelabra");
		break;
	case 0xFD:
		message("campfire");
		break;
	case 0x7A:
		message("candle");
		break;
	default:
		message("fireplace");
		break;
	}
	if (o.frame & 1) {
		o.frame = (uint8_t)(o.frame & 2);
		message(" is doused.\n");
	} else {
		o.frame = (uint8_t)(o.frame | 1);
		message(" is lit.\n");
	}
}

// use_lever (33B09) and use_switch (33D02): the lever or switch turns over (frame ^ 1), and with a quality that is not 0 every doorway (type 0x12D) of the level with that
// quality has its barrier toggled: a lever's portcullis (0x136: frame 3 when the doorway's frame has bit 1, else 1; "can't close the portcullis" if somebody stands there),
// a switch's electric field (0xAF). The texts after "Switch the lever, " / "Operate the switch, " are "strange, nothing happened.", "you hear a noise." or the refusal.
void Game::useLever(int idx) {
	bool lever = _world.objects[idx].type == 0x10C;
	_world.objects[idx].frame = (uint8_t)(_world.objects[idx].frame ^ 1);
	int quality = _world.objects[idx].quality;
	int result = 0;
	message(lever ? "\nSwitch the lever, " : "\nOperate the switch, ");
	if (quality != 0) {
		int barrier = lever ? 0x136 : 0xAF;
		size_t count = _world.objects.size();
		for (size_t d = 0; d < count && result != 2; ++d) {
			const World::Obj door = _world.objects[d];
			if (door.deleted || door.type != 0x12D || !door.onMap() || door.z != z || door.quality != quality)
				continue;
			std::vector<int> there;
			_world.objectsAt(door.x, door.y, door.z, there);
			int existing = -1;
			bool occupied = false;
			for (int t : there) {
				if (_world.objects[t].type == barrier)
					existing = t;
				if (_world.objects[t].actor >= 0)
					occupied = true;
			}
			if (existing >= 0) {
				_world.deleteObject(existing);
				result = 1;
			} else if (lever && occupied) {
				result = 2;
			} else {
				World::Obj b = door;
				b.type = (uint16_t)barrier;
				b.quality = 0;
				b.frame = lever ? ((door.frame & 2) ? 3 : 1) : 0;
				b.status = 0;
				_world.objects.push_back(b);
				_world.addToMap((int)_world.objects.size() - 1);
				result = 1;
			}
		}
	}
	message(result == 1 ? "you hear a noise.\n" : result == 2 ? "can't close the portcullis.\n" : "strange, nothing happened.\n");
}

// climb_ladder (186DE): the squares come out exactly as the original computes them (surface chunk of the 4 x 4 around a dungeon ladder named by the quality bits); the sound and time
// advance are not done; the walking into the ladder (`gather_party`) is `travelParty`'s, the arrival (`arrive_party`: the followers take their places) changeLevel's
void Game::useLadder(int idx) {
	const World::Obj o = _world.objects[idx];
	int nx = o.x, ny = o.y, nz = o.z;
	bool down = z == 0 ? true : (z == 5 || o.frame == 1 ? false : true); // climb_ladder 186F2: on the surface always down, on level 5 always up, else by the ladder's frame
	if (down) { // down
		if (o.z == 0) {
			nx = (o.x & 0x07) | ((o.x >> 2) & 0xF8);
			ny = (o.y & 0x07) | ((o.y >> 2) & 0xF8);
		}
		nz = o.z + 1;
	} else { // up; the quality says which surface chunk of the 4 x 4 around the ladder to come up in
		if (o.z == 1) {
			nx = o.x / 8 * 8 * 4 + ((o.quality & 0x03) * 8) + (o.x - o.x / 8 * 8);
			ny = o.y / 8 * 8 * 4 + (((o.quality >> 2) & 0x03) * 8) + (o.y - o.y / 8 * 8);
		}
		nz = o.z - 1;
	}
	message("\n");
	travelParty(2, o.x, o.y, [this, nx, ny, nz]() { changeLevel(nx, ny, nz); }); // (gather_party 2: they walk into the ladder)
}

// The target of a key or lock pick (use_key_or_lockpick, 3241E): a door or a chest within one square.
void Game::useKeyOn(int tx, int ty) {
	int item = _useItem;
	_useItem = -1;
	struct Tail {
		Game &g;
		~Tail() {
			g._world.spendMoves(g.actingActor(), 5);
		}
	} tail{*this};
	World::Obj &key = _world.objects[item];
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int target = -1;
	for (size_t i = here.size(); i-- > 0;) {
		if (_world.objects[here[i]].actor < 0 && !_world.objects[here[i]].invisible()) {
			target = here[i];
			break;
		}
	}
	if (target < 0) {
		message("nothing\n");
		return;
	}
	World::Obj &t = _world.objects[target];
	message(Describe::object(_world, t));
	message("\n");
	if (!((t.type >= 0x129 && t.type <= 0x12C) || t.type == 0x62)) {
		message("No effect\n");
		return;
	}
	int actor = actingActor();
	if (key.type == 0x3F) {
		// a lock pick may break: a random 1-30 below (45 - dexterity) / 2 (sub_323C4)
		int roll = 1 + _rng.next() % 30;
		if (roll < (45 - _combat.adjustedDexterity(actor)) / 2) {
			sfx(0xD); // use_key_or_lockpick 32592
			message("\nKey broke.\n");
			consumeOne(item);
			return;
		}
	}
	bool fits = (key.type == 0x40 && t.quality != 0 && key.quality == t.quality) || (key.type == 0x3F && t.quality == 0);
	if (!fits) {
		message("\nNo effect\n");
		return;
	}
	if (t.type == 0x62)
		useChest(target, true, false, false);
	else {
		message("\n");
		useKeyOnDoor(target, true, false, false);
	}
}

// use_potion (32EC2) on a party member: what the potion does depends on its frame (the colour); a potion is used up unless nobody could be chosen.
void Game::usePotionOn(int actor) {
	int item = _useItem;
	_useItem = -1;
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	if (actor < 0 || k < 0) {
		message("nothing\n");
		return;
	}
	message(_combat.nameOf(actor));
	message("\n");
	if (!(a.status[actor] & 0x80)) {
		message("No effect\n");
		return;
	}
	int frame = _world.objects[item].frame;
	World::Obj &body = _world.objects[k];
	const CreatureStats *cs = Combat::stats(body.type);
	bool noEffect = false;
	switch (frame) {
	case 0: // wake up
		if (a.status[actor] & 0x04) {
			a.status[actor] &= ~0x04;
			body.type = a.baseObjFrame[actor] & 0x3FF;
			body.frame = (uint8_t)(a.baseObjFrame[actor] >> 10);
		} else {
			noEffect = true;
		}
		break;
	case 1: // cure poison
		if (a.status[actor] & 0x08)
			a.status[actor] &= ~0x08;
		else
			noEffect = true;
		break;
	case 2: { // heal: sub_2220D(6), 1-30 points
		if (a.status[actor] & 0x10)
			break;
		int roll = 1 + _rng.next() % 30;
		int most = ActorStats::maxHealth(_world, actor);
		a.hp[actor] = (uint8_t)(most > a.hp[actor] + roll ? a.hp[actor] + roll : most);
		break;
	}
	case 3: // poison
		if (cs && (cs->flags & 4)) {
			noEffect = true;
		} else {
			a.status[actor] |= 0x08;
			_combat.wakeSleeper(actor); // (use_potion 32FEB: the poison wakes a sleeper)
		}
		break;
	case 4: // sleep
		if (cs && (cs->flags & 0x80)) {
			noEffect = true;
		} else {
			_combat.fallAsleep(actor); // (wake_sleeper, the status, body_for_dead: the figure lies down)
		}
		break;
	case 5: // protection
		if (a.status[actor] & 0x01)
			noEffect = true;
		else
			a.status[actor] |= 0x01;
		break;
	case 6: // invisibility (the object status bit 2)
		if (body.status & 0x02)
			noEffect = true;
		else {
			body.status |= 0x02;
			sparkle(_world.actorObject(actor), true);
		}
		break;
	default: // 7: spell_xray(0x49), the same as the spell: the map shows through the walls, then "Done"
		_xray = 100;
		message("\nDone\n");
		break;
	}
	if (noEffect)
		message("\nNo effect\n");
	consumeOne(item);
	_world.spendMoves(actingActor(), 5);
}

// The first object of a type in the acting member's inventory (sub_19FA2), or -1.
int Game::findInInventory(int type) {
	std::vector<int> inv;
	_world.inventory(actingActor(), inv);
	for (int i : inv)
		if (_world.objects[i].type == type)
			return i;
	return -1;
}

// fill_bucket_milk (32D77) at a cow, fill_bucket_water (32CF1) at a well: an empty bucket (0xB2) becomes a bucket of milk (0xB4) or water (0xB3) if it can be carried.
void Game::fillBucket(bool milk) {
	int bucket = findInInventory(0xB2);
	if (bucket < 0) {
		message("\nYou need a bucket.\n");
		return;
	}
	int actor = actingActor();
	if (_world.actors.strength[actor] * 20 < _world.carriedWeight(actor) + 0x20) {
		message(milk ? "\nThe bucket of milk is too heavy for you.\n" : "\nThe bucket of water is too heavy for you.\n");
		return;
	}
	_world.deleteObject(bucket);
	_world.addToInventory(actor, milk ? 0xB4 : 0xB3, 0, 1);
	message("\nDone\n");
}

// use_fishing_pole (343D6): water (flag 1 of TILEFLAG) in the eight squares around the member; one fish a day, one try in five.
void Game::useFishingPole() {
	int a = _world.actorObject(actingActor());
	bool water = false;
	if (a >= 0) {
		int ax = _world.objects[a].x, ay = _world.objects[a].y;
		int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
		for (int dy = -1; dy <= 1 && !water; ++dy)
			for (int dx = -1; dx <= 1 && !water; ++dx) {
				if (!dx && !dy)
					continue;
				int f = _world.flags.flags1[_world.map.tile(z, (ax + dx) & mask, (ay + dy) & mask) & (TileFlags::TILES - 1)];
				water = f & 1;
			}
	}
	if (!water) {
		message("\nYou need to stand next to water.\n");
		return;
	}
	if (_fishedToday || _rng.next() % 5 != 0) {
		message("\nDidn't get a fish.\n");
		return;
	}
	int actor = actingActor();
	if (_world.actors.strength[actor] * 20 < _world.carriedWeight(actor) + 5) {
		message("\nGot it, but can't carry it.\n");
		return;
	}
	message("\nGot it!\n");
	_world.addToInventory(actor, 0x109, 0, 1);
	_fishedToday = true;
}

// attackable_actor_at (sub_2B8E1) when no person is on the square: the first thing from the top that can be a target (can_be_target, sub_2B827: not invisible, not the kind the tile flags
// say to ignore (flags3 bit 0x10), not the hidden 0x165 as it is, on the party's level)
int Game::attackableThing(int tx, int ty) const {
	std::vector<int> there;
	_world.objectsAt(tx, ty, z, there);
	for (size_t n = there.size(); n-- > 0;) { // (the top thing of a square is the last of objectsAt)
		int i = there[n];
		const World::Obj &o = _world.objects[i];
		if (o.deleted || o.actor >= 0 || (o.status & 0x02) || (o.type == 0x165 && o.frame == 0))
			continue;
		int tile = _world.baseTile.firstTile[o.type & (BaseTile::TYPES - 1)] + o.frame;
		if (_world.flags.flags3[tile & (TileFlags::TILES - 1)] & 0x10)
			continue;
		return i;
	}
	return -1;
}

// actor_dies (2C2E5) for a thing hit for `damage`: only what is not a stack and has a number in its quantity (the thing's strength) can be hurt; the doors that are magically locked (frame 12 up)
// and a chest that is magically locked (frame 3) cannot; what has more than the damage loses it, else it is "broken": a trap in it springs, a 0x7B stays as a broken one (frame 2, a sound,
// 10 karma) and anything else is gone, what it held lying where it stood
void Game::hurtThing(int idx, int damage) {
	World::Obj o = _world.objects[idx];
	if (o.type == 0x16E) { // a piece of a tangle vine: the vine (the high byte of its quantity) dies, with no body: no hit points, dead, no worktype, "Tangle vine killed!"
		int vine = o.quality;
		ObjList &al = _world.actors;
		al.hp[vine] = 0;
		al.status[vine] |= 0x10;
		int vk = _world.actorObject(vine);
		if (vk >= 0)
			_world.objects[vk].status &= ~0x02;
		al.worktype[vine] = 0;
		message("Tangle vine killed!\n");
		return;
	}
	if (_world.isStackable(o.type) || o.quantity == 0)
		return;
	if (o.type >= 0x129 && o.type <= 0x12C && o.frame >= 0x0C)
		return;
	if (o.type == 0x62 && o.frame == 3)
		return;
	if (o.quantity > damage) {
		_world.objects[idx].quantity = (uint8_t)(o.quantity - damage);
		return;
	}
	std::string name = Describe::object(_world, o);
	if (!name.empty())
		name[0] = (char)std::toupper((unsigned char)name[0]);
	message(name + " broken!\n");
	if (trapIn(idx))
		triggerTrap(idx);
	if (o.type == 0x7B) {
		sfx(0xF);
		_world.objects[idx].frame = 2;
		ObjList &al = _world.actors;
		if (al.globals.size() > 8)
			al.globals[8] = (uint8_t)(al.globals[8] > 10 ? al.globals[8] - 10 : 0);
		return;
	}
	for (size_t i = 0; i < _world.objects.size(); ++i) { // what it held is set down where it stood
		World::Obj &c = _world.objects[i];
		if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx) {
			c.status = (uint8_t)(c.status & ~ObjRecord::LOCATION_MASK);
			c.parent = -1;
			c.x = o.x;
			c.y = o.y;
			c.z = o.z;
			_world.addToMap((int)i);
		}
	}
	_world.deleteObject(idx);
}

// sub_21B03 with (0x16, 0x151): a trap is among what the thing holds
bool Game::trapIn(int idx) const {
	for (const World::Obj &o : _world.objects)
		if (!o.deleted && o.location() == ObjRecord::IN_CONTAINER && o.parent == idx && o.type == 0x151 && o.quality == 0x16)
			return true;
	return false;
}

// trigger_trap (31E3C): who opened it (the active member; for something carried, the one who carries it) is hit, by a roll of 0 to 3, by acid (1-20 hit points), poison, a bomb (1-20 for
// everyone in the blast about the thing) or gas (everyone in the blast is poisoned); the trap is used up
void Game::triggerTrap(int idx) {
	ObjList &a = _world.actors;
	const World::Obj o = _world.objects[idx];
	int victim = actingActor();
	int tx = o.x, ty = o.y;
	if (carriedObject(o)) {
		int k = _world.actorObject(victim);
		if (k >= 0) {
			tx = _world.objects[k].x;
			ty = _world.objects[k].y;
		}
	}
	int which = (int)(_rng.next() % 4);
	if (which == 0) {
		message("Acid!\n");
		_combat.applyDamage(0, victim, 1 + (int)(_rng.next() % 20));
		message("\n");
	} else if (which == 1) {
		message("Poison!\n");
		a.status[victim] |= 0x08;
		_combat.wakeSleeper(victim); // (a sleeper wakes)
	} else if (which == 2) {
		message("Bomb!\n");
		std::vector<int> hit;
		blastActors(tx, ty, hit, 0x17E);
		for (int t : hit)
			if (t < 0x100) {
				_combat.applyDamage(0, t, 1 + (int)(_rng.next() % 20));
				message("\n");
			}
	} else {
		message("Gas!\n");
		std::vector<int> hit;
		blastActors(tx, ty, hit, 0x17C);
		for (int t : hit)
			if (t < 0x100) {
				a.status[t] |= 0x08;
				_combat.wakeSleeper(t);
			}
	}
	for (size_t i = 0; i < _world.objects.size(); ++i) { // the trap is used up
		const World::Obj &c = _world.objects[i];
		if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx && c.type == 0x151 && c.quality == 0x16) {
			_world.deleteObject((int)i);
			break;
		}
	}
}

// sub_38962 (the explosion 0x189): the people on the squares sixteen scatter bolts (reach 3) from a square cross, and on the square itself
void Game::blastActors(int tx, int ty, std::vector<int> &out, int piece) {
	static const int8_t SX[16] = {2, 1, 0, 1, -1, -1, -2, -1, 0, -1, -2, -2, 2, 2, 1, 1}, SY[16] = {-1, 2, -2, -1, 2, -1, 0, 1, 2, -2, -1, 1, 1, 0, 1, -2};
	if (_world.game == GameId::Ultima6) { // the pieces fly
		std::vector<std::pair<int, int>> goals;
		for (int b = 0; b < 16; ++b)
			goals.push_back({tx + SX[b], ty + SY[b]});
		flyMissiles(piece, FLIGHT_BURST | FLIGHT_BANG, z, tx, ty, goals, 3);
	}
	bool hit[ObjList::ACTORS] = {};
	auto mark = [&](int qx, int qy) {
		std::vector<int> there;
		_world.objectsAt(qx, qy, z, there);
		for (int i : there) {
			int t = _world.objects[i].actor;
			if (t >= 0 && t < ObjList::ACTORS && !(_world.actors.status[t] & 0x10))
				hit[t] = true;
		}
	};
	for (int b = 0; b < 16; ++b) {
		std::vector<std::pair<int, int>> squares;
		_world.boltPath(z, tx, ty, tx + SX[b], ty + SY[b], 3, squares);
		for (const std::pair<int, int> &q : squares)
			mark(q.first, q.second);
	}
	mark(tx, ty);
	for (int t = 0; t < ObjList::ACTORS; ++t)
		if (hit[t])
			out.push_back(t);
}

// blow_up_door (33260): in the 5 x 5 squares round (cx, cy) a powder keg is lit and goes off at once (type 0xDF, frame 1: sub_333BB), and of the doors the first kind found there
// (0x12C, else 0x129, 0x12A, 0x12B) that is not of the unbreakable frames (frame bits 2 and 3 both set) goes: "The door is blown up!"
void Game::blowUpDoors(int cx, int cy) {
	int mask = z == 0 ? 0x3FF : 0xFF;
	auto find = [&](int type, int qx, int qy) {
		std::vector<int> there;
		_world.objectsAt(qx, qy, z, there);
		for (int i : there)
			if (_world.objects[i].type == type && _world.objects[i].actor < 0)
				return i;
		return -1;
	};
	for (int dy = -2; dy <= 2; ++dy)
		for (int dx = -2; dx <= 2; ++dx) {
			int qx = (cx + dx) & mask, qy = (cy + dy) & mask;
			int keg = find(0xDF, qx, qy);
			if (keg >= 0) {
				_world.objects[keg].frame = 1;
				explodeKegObject(keg);
			}
			int door = -1;
			static const int KINDS[4] = {0x12C, 0x129, 0x12A, 0x12B};
			for (int k = 0; k < 4 && door < 0; ++k) {
				int d = find(KINDS[k], qx, qy);
				if (d >= 0 && (_world.objects[d].frame & 0x0C) != 0x0C)
					door = d;
			}
			if (door >= 0 && (_world.objects[door].frame & 0x0C) != 0x0C) {
				_world.deleteObject(door);
				message("\nThe door is blown up!\n");
			}
		}
}

// sub_333BB: the keg goes (from where it lies, or from the one who carries it), what is in the blast takes 1-60 points of damage (people only: the damage routine does nothing to
// the things that stack), and the doors round it are blown up
void Game::explodeKegObject(int idx) {
	World::Obj keg = _world.objects[idx];
	int kx = keg.x, ky = keg.y, kz = keg.z;
	if (carriedObject(keg) && keg.parent >= 0) {
		int owner = _world.actorObject(keg.parent);
		if (owner >= 0) {
			kx = _world.objects[owner].x;
			ky = _world.objects[owner].y;
			kz = _world.objects[owner].z;
		}
	}
	_world.deleteObject(idx);
	(void)kz;
	blastAt(kx, ky);
}

// sub_333BB 33439 on: the people in the blast (blast_actors, 0x189) take 1-60 each, then the doors and kegs about the square go (blow_up_door)
void Game::blastAt(int kx, int ky) {
	std::vector<int> hit;
	blastActors(kx, ky, hit);
	for (int actor : hit)
		_combat.applyDamage(1, actor, 1 + (int)(_rng.next() % 60));
	blowUpDoors(kx, ky);
}

// sub_1312A, after a command in which advance_time set the flag (one call in eight) and draw_map_view found a volcano (0x133) or a fumarole (0xAB) among the things of the 12 x 12 squares
// from five before the party to six after it (the last one it came to; with several in view the order of the original's lists is not known here, so the last object is taken): a volcano
// shakes the screen (sub_3914D with 2, ten times: two random numbers and the rumble effect 8 each), a fumarole does it too or, one time in two, erupts: a fumarole is made on its square
// and goes off like a keg (sub_333BB). APPROX(51): the shake itself is not drawn, and this runs at the end of advance_time rather than after the command.
void Game::volcanoRumble() {
	if (!_quake)
		return;
	_quake = false;
	int found = -1;
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &o = _world.objects[i];
		if (!o.deleted && o.onMap() && o.actor < 0 && (o.type == 0x133 || o.type == 0xAB) && o.z == z && o.x >= x - 5 && o.x <= x + 6 && o.y >= y - 5 && o.y <= y + 6)
			found = (int)i;
	}
	if (found < 0)
		return;
	const World::Obj o = _world.objects[found];
	if (o.type == 0xAB && _rng.next() % 2 == 0) {
		blastAt(o.x, o.y);
		return;
	}
	for (int i = 0; i < 10; ++i) {
		_rng.next(); // random_range(14, 18), twice: where the screen is thrown
		_rng.next();
		sfx(8, 0);
	}
}

void Game::explodeKeg() {
	if (_kegObject < 0)
		return;
	int keg = _kegObject;
	_kegObject = -1;
	explodeKegObject(keg);
}

// read_book (6B7A): "\n\n", then the text of BOOK.DAT for the object's quality. In the text `&...&` marks a translation (shown only once a scroll has been
// studied), `<...>` runic letters (the glyphs with the high bit), `*` a wait for a key.
// APPROX(52): the wait for a key at `*` (and the window's page breaks, flag 0x10) is a blank line; the other escape characters (%, ^, \, @) are dropped
void Game::readBook(int idx) {
	pageLines(); // read_book
	message("\n\n");
	std::string t = _world.bookText(_world.objects[idx].quality);
	bool translation = false, runic = false;
	std::string out;
	for (char c : t) {
		if (c == '&') {
			translation = !translation;
		} else if (translation && !_scrollStudied) {
			continue;
		} else if (c == '<') {
			runic = true;
		} else if (c == '>') {
			runic = false;
		} else if (c == '*') {
			out += (char)TextWindow::MARK_PAGE;
		} else if (c == '%' || c == '^' || c == '\\' || c == '@') {
			continue;
		} else {
			out += runic && (uint8_t)c > 0x20 ? (char)((uint8_t)c | 0x80) : c;
		}
	}
	message(out);
}

std::string Game::bareName(const World::Obj &o) const {
	if (o.actor < 0)
		return Describe::tileName(_world, _world.baseTile.firstTile[o.type] + o.frame, _world.game == GameId::Ultima6 && _world.quantityOf(o) > 1);
	const ObjList &a = _world.actors;
	for (int m = 0; m < a.partySize; ++m)
		if (a.partyRoster[m] == o.actor)
			return mdMemberName(o.actor); // a member of the party: his name; any other person: what his type is ("shaman")
	std::string n = Describe::object(_world, o);
	for (const char *art : {"a ", "an ", "the "})
		if (n.compare(0, std::strlen(art), art) == 0)
			return n.substr(std::strlen(art));
	return n;
}

std::string Game::talkName(int actor) const {
	const int k = _world.actorObject(actor);
	if (k < 0 || (_world.actors.talkFlags[actor] & 1))
		return mdMemberName(actor);
	return bareName(_world.objects[k]);
}

// cmd_drop (sub_30B6A), after the object has been chosen in the inventory: its name; an amulet that is worn cannot be taken off and a lit torch burns out (sub_1E8B6); a stack
// asks "How many? " (ask_quantity); then "Location: " takes a square from the cursor.
void Game::dropStart(int idx) {
	bool fromCommand = _dropPending;
	_dropPending = false;
	World::Obj &o = _world.objects[idx];
	message(bareName(o) + "\n"); // (the originals say "knife" and "Orb of the Moons", not "1 knife" or "the Orb of the Moons")
	if (fromCommand) {
		_inventory = false;
		_invShown = _world.game != GameId::Ultima6;
		if (_invShown)
			_pageMember = _member;
	}
	if (_world.game == GameId::MartianDreams) { // sub_15BFE / sub_3213D: radium burns whoever has no tongs, telekinesis or is not the mechanical man; a worn torch burns out, gloves (0x0F) "won't come off"
		int actor = actingActor();
		if (o.type == 0x1C0 || o.type == 0x1C1) {
			Equipment::Slots slots = Equipment::of(_world, actor);
			bool tongs = false;
			for (int h : {2, 5})
				tongs |= slots.object[h] >= 0 && _world.objects[slots.object[h]].type == 0x88;
			if (!mdPsychic(actor, 0) && actor != 6 && !tongs) {
				_world.actors.status[actor] |= 8;
				message("OUCH. It is very hot.\n");
			}
		}
		if (o.location() == ObjRecord::READIED && o.type == 0x6E && o.frame == 0) {
			_world.deleteObject(idx);
			message("\nA torch burns out.\n");
			prompt();
			return;
		}
		if (o.location() == ObjRecord::READIED && o.type == 0x0F) {
			message("They won't come off!\n");
			prompt();
			return;
		}
	} else if (o.location() == ObjRecord::READIED && o.type == 0x4C) {
		message("\nMagical energy prevents you from removing the amulet.\n");
		prompt();
		return;
	}
	if (_world.game != GameId::MartianDreams && o.location() == ObjRecord::READIED && o.type == 0x5A && o.frame == 1) {
		_world.deleteObject(idx);
		message("\nA torch burned out.\n");
		prompt();
		return;
	}
	int have = _world.isStackable(o.type) ? _world.quantityOf(o) : 1;
	_dropItem = idx;
	if (have > 1 && o.location() != ObjRecord::READIED) { // ask_quantity
		message("How many? ");
		_inventory = false;
		_textActive = true;
		_textBuf.clear();
		_textMax = 3;
		_textPurpose = 5;
		return;
	}
	dropWhere(1);
}

// "Location: " and the cursor for the place the object goes to.
void Game::dropWhere(int count) {
	_dropCount = count;
	_inventory = false;
	message("Location: ");
	_pending = 'd';
	_cursor = true;
	_cursorHidden = _noCross;
	_cx = _cy = 5;
}

// sub_309C0: the first thing on the square, from the top, that is a surface (flags3 bit 2) puts the dropped object on it; anything that blocks (flags1 bit 2) before one does not.
bool Game::dropSurface(int tx, int ty) const {
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	for (size_t i = here.size(); i-- > 0;) {
		int tile = _world.baseTile.firstTile[_world.objects[here[i]].type] + _world.objects[here[i]].frame;
		if (_world.flags.flags3[tile & (TileFlags::TILES - 1)] & 2)
			return true;
		if (_world.flags.flags1[tile & (TileFlags::TILES - 1)] & 2)
			return false;
	}
	return false;
}

// sub_2F739 / sub_2F712: a container (types 0x62, 0x63, 0x39, 0xBA, 0xBC, 0xBF, 0xC0, 0x153, 0x3E) takes things, except 0x39 and 0x153 and, shut (a frame but 0), 0x62, 0xBA and 0xC0;
// the object itself must be none of the three that hold things themselves.
bool Game::dropRecipient(int target, int item) const {
	static const int HOLDERS[9] = {0x62, 0x63, 0x39, 0xBA, 0xBC, 0xBF, 0xC0, 0x153, 0x3E};
	if (target < 0)
		return false;
	if (_world.game == GameId::MartianDreams) { // sub_1485A: a shut-frame (0) container of the list at ds:0D60 (not the body 0x155) takes what is not a container itself and not a lit light (frame above 0 of 0x6D 0x6F 0x71 0x73 0x75); ice (0x100) goes into an empty bucket (0xA0)
		static const uint16_t MD_HOLDERS[15] = {0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, 0x59, 0x130, 0x8B, 0x155, 0x101, 0x68, 0x11C, 0x11D};
		const World::Obj &t = _world.objects[target];
		const World::Obj &d = _world.objects[item];
		if (d.type == 0x100 && t.type == 0xA0 && t.frame == 0)
			return true;
		bool holder = false, itemHolder = false;
		for (uint16_t h : MD_HOLDERS) {
			holder |= t.type == h;
			itemHolder |= d.type == h;
		}
		if (!holder || t.frame != 0 || t.type == 0x155 || itemHolder)
			return false;
		for (int lamp : {0x6D, 0x6F, 0x71, 0x73, 0x75})
			if (d.type == lamp && d.frame > 0)
				return false;
		int count = 0;
		for (const World::Obj &c : _world.objects)
			count += !c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == target;
		return count < 16;
	}
	if (_world.game == GameId::SavageEmpire) { // container_takes_item (sub_2E693): the containers are the types of ds:1122, with fewer than 16 things in them; a 0x3B or 0x3C takes only the things of the list at ds:115A, a 0x61 those
		// too and only when it is empty or holds that kind already, a 0xBC only while it is shut (frame 0), the others anything that is not a container itself
		static const uint16_t CONTAINERS[9] = {0x3B, 0x3C, 0x102, 0xB5, 0xBC, 0xB7, 0xB6, 0xB8, 0x61};
		static const uint16_t TAKEN[11] = {0x36, 0x37, 0x38, 0x5D, 0x6C, 0x6D, 0x7B, 0x81, 0x82, 0xCC, 0xA};
		auto in = [](const uint16_t *list, int n, int type) {
			for (int i = 0; i < n; ++i)
				if (list[i] == type)
					return true;
			return false;
		};
		const World::Obj &ct = _world.objects[target];
		const int it = _world.objects[item].type;
		if (!in(CONTAINERS, 9, ct.type))
			return false;
		int count = 0, first = -1;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj &c = _world.objects[i];
			if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == target) {
				++count;
				if (first < 0)
					first = (int)i;
			}
		}
		if (count >= 16)
			return false;
		switch (ct.type) {
		case 0x3B:
		case 0x3C:
			return in(TAKEN, 11, it);
		case 0x61:
			return in(TAKEN, 11, it) && (first < 0 || _world.objects[first].type == it);
		case 0xBC:
			return ct.frame == 0;
		default:
			return !in(CONTAINERS, 9, it);
		}
	}
	const World::Obj &t = _world.objects[target];
	bool holder = false;
	for (int h : HOLDERS)
		holder |= t.type == h;
	if (!holder || t.type == 0x39 || t.type == 0x153)
		return false;
	if ((t.type == 0x62 || t.type == 0xBA || t.type == 0xC0) && t.frame != 0)
		return false;
	int it = _world.objects[item].type;
	return it != 0x62 && it != 0xBA && it != 0xC0;
}

// The place has been chosen: it must be somewhere the object can lie (can_actor_enter), a surface, or a container that takes it, and be in the line of sight within 8 squares; the
// throw costs 3 moves; from further than one square a glass thing breaks (sub_2F7BC); otherwise it goes into the container, or onto the square, and is free to take (sub_2F82E).
// APPROX(32): the flight of the object is not drawn (sub_2BB2F), and neither is the sound of breaking
void Game::dropAt(int tx, int ty) {
	int idx = _dropItem, count = _dropCount;
	_dropItem = -1;
	int member = actingActor(), mk = _world.actorObject(member);
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int target = here.empty() ? -1 : here.back(); // sub_19C1A: the top thing there
	message("\n"); // cmd_drop ends the "Location: " line once the cursor has answered (all three games)
	// cmd_drop 2F66B (Savage Empire): into water or a pit with nothing on it the thing flies and is gone
	if (_world.game == GameId::SavageEmpire && idx >= 0 && mk >= 0 && _world.seLostAt(z, tx, ty)) {
		std::vector<std::pair<int, int>> path;
		if (_world.boltPath(z, _world.objects[mk].x, _world.objects[mk].y, tx, ty, 8, path)) {
			World::Obj &thing = _world.objects[idx];
			flyMissiles(_world.baseTile.firstTile[thing.type] + thing.frame, 0, z, _world.objects[mk].x, _world.objects[mk].y, {{tx, ty}}, 8);
			const int have = _world.quantityOf(thing);
			if (_world.isStackable(thing.type) && count < have)
				_world.setQuantity(thing, have - count);
			else
				_world.deleteObject(idx);
			prompt();
			return;
		}
	}
	if (_world.game == GameId::MartianDreams && idx >= 0 && mk >= 0) { // cmd_drop 15E1A-15F9C, in its order: a living person there, the line of fire, water
		auto refuse = [this](const char *text) {
			message(text);
			sfx(5);
			prompt();
		};
		for (int i : here)
			if (_world.objects[i].actor >= 0)
				return refuse("That is not possible.\n");
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(z, _world.objects[mk].x, _world.objects[mk].y, tx, ty, 8, path))
			return refuse("Blocked!\n");
		World::Obj &thing = _world.objects[idx];
		if (thing.type != 0x18B && _world.mdLostAt(z, tx, ty)) {
			flyMissiles(_world.baseTile.firstTile[thing.type] + thing.frame, 0, z, _world.objects[mk].x, _world.objects[mk].y, {{tx, ty}}, 8);
			const int have = _world.quantityOf(thing);
			if (_world.isStackable(thing.type) && count < have)
				_world.setQuantity(thing, have - count);
			else
				_world.deleteObject(idx);
			prompt();
			return;
		}
	}
	bool ok = false;
	MoveRules rules;
	if (idx >= 0 && mk >= 0) {
		ok = _movement.check(tx, ty, z, idx, rules).passable || dropSurface(tx, ty) || (target >= 0 && dropRecipient(target, idx));
		std::vector<std::pair<int, int>> path;
		if (ok)
			ok = _world.boltPath(z, _world.objects[mk].x, _world.objects[mk].y, tx, ty, 8, path);
	}
	if (!ok) {
		if (_world.game == GameId::MartianDreams) {
			message("That is not possible.\n");
			sfx(5);
		} else {
			message(_world.game == GameId::SavageEmpire ? "Not possible.\n" : "\nNot possible\n");
		}
		prompt();
		return;
	}
	{ // cmd_drop: the thing is seen flying to where it is put (line_of_fire)
		const World::Obj &thing = _world.objects[idx];
		flyMissiles(_world.baseTile.firstTile[thing.type] + thing.frame, 0, z, _world.objects[mk].x, _world.objects[mk].y, {{tx, ty}}, 8);
	}
	World::Obj &o = _world.objects[idx];
	bool stack = _world.isStackable(o.type);
	int type = o.type;
	if (o.location() == ObjRecord::READIED)
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
	_world.spendMoves(member, 3);
	int mx = _world.objects[mk].x, my = _world.objects[mk].y;
	bool near = std::abs(tx - mx) <= 1 && std::abs(ty - my) <= 1;
	static const int GLASS[15] = {0x53, 0x5C, 0x9B, 0x7B, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0xB7, 0xB8, 0x113, 0xA1, 0x1A1};
	bool glass = false;
	for (int g : GLASS)
		glass |= type == g;
	if (_world.game == GameId::MartianDreams) { // sub_2025D: only the 0x133 breaks, and only beyond the telepath's reach (his level, none without the first power)
		int reach = mdPsychic(member, 0) ? _world.actors.level[member] : 0;
		int d = mdDistance(mx, my, tx, ty);
		glass = type == 0x133;
		near = !(d > 1 && reach < d);
	}
	if (_world.game == GameId::SavageEmpire) { // sub_2F530 / sub_2E77B: what breaks when thrown from further than one square is the list at ds:1170 (the unlit grenade 0x89 too)
		static const uint16_t FRAGILE[13] = {0x3, 0x6, 0x19, 0x3B, 0x3C, 0x5F, 0x61, 0x84, 0x85, 0xB5, 0xB8, 0x89, 0x3F};
		glass = false;
		for (uint16_t f : FRAGILE)
			glass |= type == f;
	}
	if (!near && glass && _world.game == GameId::SavageEmpire) { // the soft clay pot (0x84) leaves a mess (0xC0), the rest only "It broke!"
		if (stack) {
			int left = _world.quantityOf(o) - count;
			if (left > 0)
				_world.setQuantity(o, left);
			else
				_world.deleteObject(idx);
		} else {
			_world.deleteObject(idx);
		}
		if (type == 0x84) {
			seMake(0xC0, tx, ty, z, 1);
			message("\nThe soft clay pot went squish.\n");
		} else {
			message("\nIt broke!\n");
		}
		sfx(0xF);
		prompt();
		return;
	}
	if (_world.game == GameId::SavageEmpire && type == 0xF1 && !(target >= 0 && dropRecipient(target, idx) && !dropSurface(tx, ty))) { // an activated device goes off where it is put (sub_29AC1)
		_world.deleteObject(idx);
		seExplode(tx, ty, true);
		prompt();
		return;
	}
	if (!near && glass) {
		if (stack) {
			int left = _world.quantityOf(o) - count;
			if (left > 0)
				_world.setQuantity(o, left);
			else
				_world.deleteObject(idx);
		} else if (type == 0x1A1 || type == 0x7B) { // the broken one lies there
			o.frame = type == 0x1A1 ? 1 : 2;
			dropPlace(idx, 1, tx, ty, -1);
		} else {
			_world.deleteObject(idx);
		}
		sfx(0xF);
		message("\nIt broke!\n");
		prompt();
		return;
	}
	if (_world.game == GameId::MartianDreams) {
		if (target >= 0 && type == 0x100 && _world.objects[target].type == 0xA0 && _world.objects[target].frame == 0) { // ice into an empty bucket
			_world.deleteObject(idx);
			_world.objects[target].frame = 2;
			prompt();
			return;
		}
		if ((type == 0x13A || type == 0xCE) && !dropSurface(tx, ty)) { // (sub_15913: only onto a surface)
			std::string name = Describe::object(_world, _world.objects[idx]);
			for (const char *art : {"a ", "an ", "the "})
				if (name.compare(0, strlen(art), art) == 0) {
					name = name.substr(strlen(art));
					break;
				}
			message("The " + name + " cannot be dropped on the ground.\n");
			prompt();
			return;
		}
	}
	dropPlace(idx, count, tx, ty, target >= 0 && dropRecipient(target, idx) && !dropSurface(tx, ty) ? target : -1);
	prompt();
}

// Puts `count` of an object into a container (a stack joins the one of its kind there) or onto a square, and marks it free to take.
void Game::dropPlace(int idx, int count, int tx, int ty, int recipient, bool free) {
	World::Obj &o = _world.objects[idx];
	int have = _world.quantityOf(o);
	int placed = idx;
	if (_world.isStackable(o.type) && count < have) {
		World::Obj part = o;
		_world.setQuantity(part, count);
		_world.setQuantity(o, have - count);
		_world.objects.push_back(part);
		placed = (int)_world.objects.size() - 1;
	}
	if (recipient >= 0) {
		if (_world.isStackable(_world.objects[placed].type)) {
			for (size_t i = 0; i < _world.objects.size(); ++i) {
				World::Obj &c = _world.objects[i];
				if ((int)i != placed && !c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == recipient && c.type == _world.objects[placed].type && c.frame == _world.objects[placed].frame) {
					_world.setQuantity(c, _world.quantityOf(c) + _world.quantityOf(_world.objects[placed]));
					if (free)
						c.status |= 0x01;
					_world.deleteObject(placed);
					return;
				}
			}
		}
		World::Obj &d = _world.objects[placed];
		d.status = (uint8_t)((d.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER | (free ? 0x01 : 0));
		d.parent = recipient;
		d.x = d.y = 0;
		d.z = 0;
		return;
	}
	World::Obj &d = _world.objects[placed];
	d.status = (uint8_t)((d.status & ~ObjRecord::LOCATION_MASK) | 0x01);
	d.parent = -1;
	d.x = (uint16_t)tx;
	d.y = (uint16_t)ty;
	d.z = (uint8_t)z;
	_world.addToMap(placed);
}

// A line of text typed after a prompt (sub_1737A): letters and digits are echoed, Backspace takes one back, Enter ends it, Escape gives it up.
void Game::textKey(int key) {
	if (key == KEY_ENTER || key == KEY_ESC) {
		bool escaped = key == KEY_ESC;
		if (escaped)
			_textBuf.clear();
		_textActive = false;
		message("\n");
		if (_textPurpose == 6) { // Gate Travel
			int n = _textBuf.empty() ? 0 : std::atoi(_textBuf.c_str()); // sub_2F895 reads the digits (up to four were typed)
			if (n >= 1 && n <= 8)
				gateTo(n - 1);
			prompt(); // a gate that is not there, or no number: the original only plays the failing sound (sub_36E85)
			return;
		}
		if (_textPurpose == 5 || _textPurpose == 8) { // ask_quantity: nothing typed is all of them (sub_2F895: -1); more than there are, or none, is "0   " and ends the dropping
			int idx = _dropItem;
			int have = idx >= 0 ? _world.quantityOf(_world.objects[idx]) : 0;
			int n = _textBuf.empty() ? (escaped ? -2 : have) : std::atoi(_textBuf.c_str());
			if (n < 1 || n > have) {
				_dropItem = -1;
				message("0   \n");
				prompt();
				return;
			}
			if (_textBuf.empty())
				message(std::to_string(n) + "\n");
			if (_textPurpose == 8)
				moveWhere(n);
			else
				dropWhere(n);
			return;
		}
		if (_textPurpose == 2) {
			wishDone(_textBuf);
		} else if (_textPurpose == 3) { // the crystal ball's latitude, then the longitude
			int lat;
			if (!degrees(_textBuf, 'S', 'N', lat) || lat > 0x50 || lat < -44) {
				message("0   \n");
			} else {
				_crystalLat = lat;
				message("\n  longitude=");
				_textActive = true;
				_textBuf.clear();
				_textMax = 4;
				_textPurpose = 4;
				return;
			}
		} else if (_textPurpose == 4) {
			int lon;
			if (!degrees(_textBuf, 'E', 'W', lon) || lon > 0x58 || lon < -37) {
				message("0   \n");
			} else {
				message("\n");
				int vx = lon * 8 + 0x130, vy = _crystalLat * 8 + 0x168;
				if (z != 0) {
					vx >>= 2;
					vy >>= 2;
				}
				_peekX = vx;
				_peekY = vy;
				_peek = true;
				_world.spendMoves(actingActor(), 5);
				return;
			}
		} else {
			shrineChant(_textBuf);
		}
		prompt();
	} else if (key == KEY_BACKSPACE) {
		if (!_textBuf.empty()) {
			_textBuf.erase(_textBuf.size() - 1);
			message("");
		}
	} else if (key >= 32 && key < 127 && (int)_textBuf.size() < _textMax) {
		_textBuf += (char)key;
		message(std::string(1, (char)key));
	}
}

// use_fountain: the wish (Food, Mutton, Wine, Fruit or Meat) is looked up case-blind; one try in five gives a food (0x81) if it can be carried.
void Game::wishDone(const std::string &wish) {
	static const char *const WORDS[6] = {"food", "mutton", "wine", "fruit", "meat", ""};
	std::string t = wish;
	for (char &c : t)
		c = (char)std::tolower((unsigned char)c);
	bool known = false;
	for (const char *w : WORDS)
		known |= t == w;
	if (!known) {
		message("\n\nNo effect\n");
	} else if (_rng.next() % 5 != 0) {
		message("\n\nFailed\n");
	} else {
		int actor = actingActor();
		message("\n\nYou got food");
		if (_world.actors.strength[actor] * 20 < _world.carriedWeight(actor) + 2) {
			message(", but you can't carry it.\n");
		} else {
			_world.addToInventory(actor, 0x81, 0, 1);
			message(".\n");
		}
	}
	_world.spendMoves(actingActor(), 5);
}

// use_shrine (34228): the mantra must be that of this rune's virtue (Ahm, Mu, Ra, Beh, Cah, Summ, Om, Lum); then a moonstone of the colour of the virtue within a square of the
// acting member is the key: the spawners around (sub_3419B) are cleared. "Done" when that happened, else "No effect".
// APPROX(58): sub_3419B's clearing of the creature spawners (eggs of type 0x14F holding 0x16A/0x16B) in the 40 x 40 around is done for those eggs; the object of type 0x33 at the stone is deleted as the original does
void Game::shrineChant(const std::string &mantra) {
	int item = _useItem;
	_useItem = -1;
	static const char *const MANTRAS[8] = {"Ahm", "Mu", "Ra", "Beh", "Cah", "Summ", "Om", "Lum"};
	int virtue = _world.objects[item].type - 0xF2, said = 8;
	for (int i = 0; i < 8; ++i) {
		std::string m = MANTRAS[i], t = mantra;
		for (char &c : m)
			c = (char)std::tolower((unsigned char)c);
		for (char &c : t)
			c = (char)std::tolower((unsigned char)c);
		if (m == t) {
			said = i;
			break;
		}
	}
	if (said == 8 || said != virtue) {
		message("\nWrong mantra!\n");
		_world.spendMoves(actingActor(), 5);
		return;
	}
	int a = _world.actorObject(actingActor());
	bool done = false;
	if (a >= 0) {
		int ax = _world.objects[a].x, ay = _world.objects[a].y;
		for (int dx = -1; dx <= 1 && !done; ++dx)
			for (int dy = -1; dy <= 1 && !done; ++dy) {
				if (dx == 1 && dy == 1)
					continue;
				std::vector<int> here;
				_world.objectsAt(ax + dx, ay + dy, z, here);
				int stone = -1;
				for (int i : here)
					if (_world.objects[i].type == 0x49 && _world.objects[i].frame == virtue)
						stone = i;
				if (stone < 0)
					continue;
				for (int i : here)
					if (_world.objects[i].type == 0x33)
						_world.deleteObject(i);
				int sx = _world.objects[stone].x, sy = _world.objects[stone].y;
				for (size_t e = 0; e < _world.objects.size(); ++e) {
					const World::Obj &egg = _world.objects[e];
					if (egg.deleted || egg.type != 0x14F || !egg.onMap() || egg.z != z || std::abs((int)egg.x - sx) > 20 || std::abs((int)egg.y - sy) > 20)
						continue;
					bool spawner = false;
					for (size_t c = 0; c < _world.objects.size(); ++c)
						if (!_world.objects[c].deleted && _world.objects[c].location() == ObjRecord::IN_CONTAINER && _world.objects[c].parent == (int)e &&
							(_world.objects[c].type == 0x16A || _world.objects[c].type == 0x16B))
							spawner = true;
					if (spawner)
						_world.deleteObject((int)e);
				}
				done = true;
			}
	}
	message(done ? "\nDone\n" : "\nNo effect\n");
	_world.spendMoves(actingActor(), 5);
}

// What a minute does to the conditions of every actor (advance_time 135C3-1373E): protection and invisibility wear off one minute in 64 and curses one in 16 when a roll of
// 1-30 reaches the actor's intelligence (less 3 when cursed, at least 1); paralysis one minute in 4 against its strength; sleep (except the sleep of a schedule, worktype 0x91)
// ends one minute in 16 and the actor takes its own picture again.
void Game::actorStatusDecay(int only) {
	ObjList &a = _world.actors;
	auto roll = [&](int hi) { return 1 + (int)(_rng.next() % hi); };
	if (_world.game == GameId::Ultima6) { // advance_time 135C3-1373E exactly: each test in the original's order, the numbers (adjusted_intelligence, adjusted_strength) worked out afresh each time
		for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
			if (only >= 0 && actor != only)
				continue;
			int k = _world.actorObject(actor);
			if (k < 0 || _world.objects[k].deleted)
				continue;
			World::Obj &o = _world.objects[k];
			bool ring = false; // a member wearing the ring of invisibility (0x102) keeps his invisibility
			if ((a.status[actor] & 0x80) && (o.status & 0x02)) { // (looked for only when it matters: this is done for every minute that passes)
				std::vector<int> inv;
				_world.inventory(actor, inv, false);
				for (int i : inv)
					ring |= !_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::READIED && _world.objects[i].type == 0x102;
			}
			if ((o.status & 0x02) && !ring && _rng.next() % 64 == 0 && _combat.adjustedIntelligence(actor) <= roll(30))
				o.status &= ~0x02;
			if ((a.status[actor] & 0x01) && _rng.next() % 64 == 0 && _combat.adjustedIntelligence(actor) <= roll(30))
				a.status[actor] &= ~0x01;
			if ((o.status & 0x40) && _rng.next() % 16 == 0 && _combat.adjustedIntelligence(actor) >= roll(30))
				o.status &= ~0x40;
			if ((o.status & 0x04) && _rng.next() % 8 == 0 && _combat.adjustedIntelligence(actor) >= roll(30))
				endCharm(actor);
			if ((a.status[actor] & 0x02) && _rng.next() % 4 == 0 && _combat.adjustedStrength(actor) >= roll(30))
				a.status[actor] &= ~0x02;
			if ((a.status[actor] & 0x04) && a.worktype[actor] != 0x91 && _rng.next() % 16 == 0) {
				a.status[actor] &= ~0x04;
				a.movementFlags[actor] |= 8;
				o.type = a.baseObjFrame[actor] & 0x3FF;
				o.frame = (uint8_t)(a.baseObjFrame[actor] >> 10);
			}
			if ((a.status[actor] & 0x08) && !(a.status[actor] & 0x01) && _rng.next() % 8 == 0) // poison: a hit point now and then, for everybody
				_combat.applyDamage(actor, actor, 1);
			a.movementFlags[actor] &= 0xF7;
		}
		return;
	}
	for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
		if (only >= 0 && actor != only)
			continue;
		int k = _world.actorObject(actor);
		if (k < 0 || _world.objects[k].deleted)
			continue;
		World::Obj &o = _world.objects[k];
		int intel = a.intelligence[actor];
		if (o.status & 0x40)
			intel = std::max(1, intel - 3);
		if ((o.status & 0x02) && _rng.next() % 64 == 0 && !(intel > roll(30)))
			o.status &= ~0x02;
		if ((a.status[actor] & 0x01) && _rng.next() % 64 == 0 && !(intel > roll(30)))
			a.status[actor] &= ~0x01;
		if ((o.status & 0x40) && _rng.next() % 16 == 0 && !(intel > roll(30)))
			o.status &= ~0x40;
		if ((o.status & 0x04) && _rng.next() % 8 == 0 && !(intel > roll(30)))
			endCharm(actor);
		if ((a.status[actor] & 0x02) && _rng.next() % 4 == 0 && !(_combat.adjustedStrength(actor) > roll(30)))
			a.status[actor] &= ~0x02;
		if ((a.status[actor] & 0x04) && a.worktype[actor] != 0x91 && _rng.next() % 16 == 0) {
			a.status[actor] &= ~0x04;
			o.type = a.baseObjFrame[actor] & 0x3FF;
			o.frame = (uint8_t)(a.baseObjFrame[actor] >> 10);
		}
	}
}

// operate_drawbridge (339CD) with sub_335D7: the bridge pieces (type 0x10D) that have the crank's quality are looked for; the first one's frame says what is done. Frame 3 (the
// flat bridge: rows of 3, 4 ... 4, 5 below the moat's edge) is raised into one row above of 6, 7 ... 7, 8 and the rest of its rows are taken away ("Close the drawbridge.";
// "Can't close" if somebody stands on it); frame 6 is lowered again over the squares whose terrain is not one of 16, 28, 32, 44, 214 ("Open the drawbridge."; "Can't open" if
// something stands there); the landing at the edge of the water is laid too. APPROX(68): the animation/sound calls are not done
void Game::operateDrawbridge(int crank) {
	int quality = _world.objects[crank].quality;
	auto findAt = [&](int px, int py) {
		std::vector<int> there;
		_world.objectsAt(px, py, z, there);
		for (int t : there)
			if (_world.objects[t].type == 0x10D)
				return t;
		return -1;
	};
	auto blocked = [&](int px, int py) {
		std::vector<int> there;
		_world.objectsAt(px, py, z, there);
		for (int t : there)
			if (_world.objects[t].type != 0x10D)
				return true;
		return false;
	};
	auto make = [&](int px, int py, int frame) {
		World::Obj o;
		o.status = 0;
		o.x = (uint16_t)px;
		o.y = (uint16_t)py;
		o.z = (uint8_t)z;
		o.type = 0x10D;
		o.frame = (uint8_t)frame;
		o.quantity = 1;
		o.quality = 0;
		o.actor = -1;
		o.parent = -1;
		_world.objects.push_back(o);
		_world.addToMap((int)_world.objects.size() - 1);
		return (int)_world.objects.size() - 1;
	};
	int first = -1;
	for (size_t i = 0; i < _world.objects.size(); ++i)
		if (!_world.objects[i].deleted && _world.objects[i].onMap() && _world.objects[i].type == 0x10D && _world.objects[i].quality == quality && _world.objects[i].z == z) {
			first = (int)i;
			break;
		}
	if (first < 0) {
		message("\nNo correspondent drawbridge\n");
		return;
	}
	int frame = _world.objects[first].frame, x0 = _world.objects[first].x, y0 = _world.objects[first].y;
	static const int WATERISH[5] = {16, 28, 32, 44, 214};
	auto edge = [&](int px, int py) {
		int t = _world.map.tile(z, px, py) & 0xFF;
		for (int w : WATERISH)
			if (w == t)
				return true;
		return false;
	};
	int code = 0;
	if (frame == 3) {
		// can the bridge be raised? nobody may stand on any of its squares
		bool clear = true;
		for (int row = y0; findAt(x0, row) >= 0 && clear; ++row)
			for (int col = x0; findAt(col, row) >= 0; ++col)
				if (blocked(col, row)) {
					clear = false;
					break;
				}
		if (!clear) {
			code = 3;
		} else {
			int length = 0;
			while (findAt(x0 + length, y0) >= 0)
				++length;
			// the rows go; the raised bridge stands in the row above: 6 at the left end, 7 between and 8 at the right end
			std::vector<int> gone;
			for (int row = y0; findAt(x0, row) >= 0; ++row)
				for (int col = x0; findAt(col, row) >= 0; ++col)
					gone.push_back(findAt(col, row));
			for (int g : gone)
				_world.deleteObject(g);
			_world.objects[make(x0 - 1, y0 - 1, 6)].quality = (uint8_t)quality;
			for (int col = x0; col < x0 + length - 1; ++col)
				make(col, y0 - 1, 7);
			make(x0 + length - 1, y0 - 1, 8);
			code = 1;
		}
	} else if (frame == 6) {
		int count = 1;
		for (int col = x0; findAt(col, y0) >= 0; ++col)
			++count;
		bool clear = true;
		for (int row = y0 + 1; !edge(x0 + 1, row) && clear && row < y0 + 64; ++row)
			for (int e = 0; e < count - 4; ++e)
				if (blocked(x0 + 1 + e, row)) {
					clear = false;
					break;
				}
		if (!clear) {
			code = 4;
		} else {
			std::vector<int> gone;
			for (int col = x0; findAt(col, y0) >= 0; ++col)
				gone.push_back(findAt(col, y0));
			for (int g : gone)
				_world.deleteObject(g);
			int row = y0 + 1;
			for (; !edge(x0 + 1, row) && row < y0 + 64; ++row) {
				_world.objects[make(x0 + 1, row, 3)].quality = (uint8_t)quality;
				for (int e = 0; e < count - 4; ++e)
					make(x0 + 2 + e, row, 4);
				make(x0 + 2 + (count - 4), row, 5);
			}
			// the landing at the water's edge (sub_335D7 3389E-339B9): frame 0, then frames 1 and 2 across, and whatever stands on those squares is put back on top of the piece
			// (sub_334E9 finds the first thing that is not a bridge piece, put_thing_on_square lays it on its own square again)
			auto relay = [&](int px, int py) {
				std::vector<int> there;
				_world.objectsAt(px, py, z, there);
				for (int t : there)
					if (_world.objects[t].type != 0x10D) {
						_world.moveObject(t, _world.objects[t].x, _world.objects[t].y, z);
						break;
					}
			};
			if (edge(x0 + 1, row)) {
				make(x0 + 1, row, 0);
				relay(x0 + 1, row);
				for (int e = 0; e < count - 4; ++e) {
					make(x0 + 2 + e, row, 1);
					relay(x0 + 2 + e, row);
				}
				make(x0 + 2 + (count - 4), row, 2);
				relay(x0 + 2 + (count - 4), row);
			}
			code = 2;
		}
	}
	static const char *const TEXT[5] = {"\nStrange, nothing happened.\n", "\nClose the drawbridge.\n", "\nOpen the drawbridge.\n", "\nCan't close the drawbridge.\n",
										"\nCan't open the drawbridge.\n"};
	message(TEXT[code]);
}

// sub_39866 / sub_397A4: the 40 x 40 squares around the party as cells of 4 x 4 pixels at 8,8, drawn on every other pixel: dry walls 7, water 9, harmful ground 12, other ground 10, the
// party white on the other pixels; underground only what has been seen is shown (here: nothing is known, all of it is). APPROX(61): the window is the 40 x 40 around the party (the original
// uses the terrain cache), objects that are not harmful or blocking are left out as there; the colour numbers are those of the game's palette
void Game::drawGem(Framebuffer &screen) const {
	screen.fillRect(8, 8, 160, 160, 0);
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	auto classify = [&](int tile) {
		uint8_t f = _world.flags.flags1[tile & (TileFlags::TILES - 1)];
		if (f & 8)
			return 12;
		if (f & 2)
			return (f & 1) ? 9 : 7;
		return -1;
	};
	auto cell = [&](int cx, int cy, int colour, int phase) {
		for (int v = 0; v < 4; ++v)
			for (int u = 0; u < 4; ++u)
				if (((v + u) & 1) == phase)
					screen.pixels()[(8 + cy * 4 + v) * Framebuffer::WIDTH + 8 + cx * 4 + u] = (uint8_t)colour;
	};
	for (int cy = 0; cy < 40; ++cy)
		for (int cx = 0; cx < 40; ++cx) {
			int wx = (x - 20 + cx) & mask, wy = (y - 20 + cy) & mask;
			int c = classify(_world.map.tile(z, wx, wy));
			cell(cx, cy, c < 0 ? 10 : c, 1);
		}
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &o = _world.objects[i];
		if (o.deleted || !o.onMap() || o.z != z)
			continue;
		int cx = ((int)o.x - (x - 20)) & mask, cy = ((int)o.y - (y - 20)) & mask;
		if (cx >= 40 || cy >= 40)
			continue;
		if (o.actor >= 0 && (_world.actors.status[o.actor] & 0x80)) {
			cell(cx, cy, 15, 0);
			continue;
		}
		int c = classify(_world.baseTile.firstTile[o.type] + o.frame);
		if (c >= 0)
			cell(cx, cy, c, 1);
	}
}

// sub_2B0B8 / sub_2B1AC: "Begin combat!" gives every member (but the one the player controls) the combat worktype kept in the objlist (+0x12F1: 3 front, 4 rear, 5 flank ...);
// "Break off combat!" makes the living members followers (worktype 1) again and the dead ones motionless (0).
// Nothing else starts or ends combat: the flag (byte_40512) is written only here, so the companions never fight unless the player says so; solo mode answers
// "Not in solo mode!" to this key.
void Game::toggleCombat() {
	ObjList &a = _world.actors;
	if (!_combatMode && _aboard) {
		message("Not while aboard ship!\n");
		return;
	}
	_combatMode = !_combatMode;
	if (_world.game == GameId::SavageEmpire && a.globals.size() > 0x78)
		a.globals[0x78] = _combatMode ? 1 : 0; // byte_422C0 (Savage Empire's totems, helpers and the lit rooms read it)
	else if (_world.game == GameId::MartianDreams && a.globals.size() > 0x34)
		a.globals[0x34] = _combatMode ? 1 : 0; // byte_41154 (Martian Dreams' battle frenzy elixir reads it)
	message(_combatMode ? "Begin combat!\n" : "Break off combat!\n");
	chooseMusic(); // sub_2B0B8 plays ENGAGE, sub_2B1AC chooses again
	for (int m = 1; m < a.partySize; ++m) {
		int actor = a.partyRoster[m];
		if (a.status[actor] & 0x10)
			a.worktype[actor] = 0;
		else
		{
			const uint8_t kept = _world.keptWorktype(actor); // (sub_2822A of Savage Empire, sub_17ECB of Martian Dreams)
			a.worktype[actor] = _combatMode ? (kept ? kept : 3) : 1;
		}
	}
}

// sub_2B04E: a charm ends: the side the actor had before (kept in its movement flags' bits 0x60) comes back and the charm bit (object status 4) goes.
void Game::endCharm(int actor) {
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	a.status[actor] = (uint8_t)((a.status[actor] & 0x9F) | (a.movementFlags[actor] & 0x60));
	_world.objects[k].status &= ~0x04;
	if (_world.game == GameId::Ultima6) { // sub_2B04E: a member of the party goes back to the good side; the worktype is the one of before the fight (objlist 12F1) in combat, else the follower's (party mode) or none (solo)
		if (a.status[actor] & 0x80)
			a.status[actor] = (uint8_t)((a.status[actor] & 0x9F) | 0x40);
		a.worktype[actor] = _combatMode ? a.unknown12f1[actor] : (uint8_t)(_solo < 0 ? 1 : 0);
	}
	if (_world.game == GameId::SavageEmpire) { // end_charm (sub_281BB): a member of the party goes back to the good side, and the worktype is the combat one (in a fight) or the follower's (party mode) or none (solo)
		if (a.status[actor] & 0x80)
			a.status[actor] = (uint8_t)((a.status[actor] & 0x9F) | 0x40);
		if (_world.actors.globals.size() > 0x78 && _world.actors.globals[0x78])
			a.worktype[actor] = a.unknown13f1[actor];
		else
			a.worktype[actor] = _solo < 0 ? 1 : 0;
	}
}

// use_silver_horn (3525F): three times a spot is looked for at the edge of the view (a random side, a random place along it) where a silver serpent (0x19D) and the
// squares around it can be entered; an egg with a serpent there is hatched at once (status 0x60: the serpent fights both sides). Not while serpents are about.
// APPROX(62): the egg is skipped and the serpent made directly; its placement search and the egg's counts (4-8 inside, one hatched) follow the disassembly only roughly
void Game::useSilverHorn() {
	for (int actor = Creatures::FIRST_TEMP_ACTOR; actor < ObjList::ACTORS; ++actor) {
		int k = _world.actorObject(actor);
		if (k >= 0 && !_world.objects[k].deleted && _world.objects[k].type == 0x19D) {
			message("\nNot now!\n");
			return;
		}
	}
	int made = 0;
	MoveRules rules;
	rules.partyMayShuffle = false;
	for (int i = 0; i < 3; ++i) {
		for (int tries = 0; tries < 8; ++tries) {
			int side = _rng.next() % 4, r = _rng.next() % 11;
			int sx = side == 1 ? x + r - 6 : side == 2 ? x + 7 : side == 3 ? x + r - 6 : x - 7;
			int sy = side == 1 ? y - 7 : side == 2 ? y + r - 6 : side == 3 ? y + 6 : y + r - 6;
			static const int OFF[6][2] = {{0, 0}, {-1, 0}, {0, 1}, {-1, 1}, {1, 0}, {0, -1}};
			bool open = true;
			for (const auto &o : OFF)
				open &= _movement.check(sx + o[0], sy + o[1], z, _leaderObject, rules).passable;
			if (!open)
				continue;
			int actor = _creatures.spawn(0x19D, 0x08, sx, sy, z);
			if (actor >= 0) {
				_world.actors.status[actor] = (uint8_t)((_world.actors.status[actor] & 0x9F) | 0x60);
				++made;
			}
			break;
		}
	}
	message(made ? "\nSilver snakes are generated!\n" : "\nNone generated!\n");
}

// A number of degrees followed by a letter (sub_2F895): `plus` makes it positive, `minus` negative.
bool Game::degrees(const std::string &s, char plus, char minus, int &out) {
	size_t i = 0;
	int n = 0;
	while (i < s.size() && ((unsigned char)s[i] >= '0' && (unsigned char)s[i] <= '9'))
		n = n * 10 + (s[i++] - '0');
	if (i == 0 || i >= s.size())
		return false;
	char c = (char)std::toupper((unsigned char)s[i]);
	if (c == plus)
		out = n;
	else if (c == minus)
		out = -n;
	else
		return false;
	return true;
}

// use_telescope (35127): the view goes out from the telescope in the chosen direction, up to 40 squares or until a terrain tile of 0xFC or more, and stays there until a key is pressed.
// APPROX(61): the original scrolls the view square by square; here the last view is shown at once
void Game::telescopeAt(int key) {
	int item = _useItem;
	_useItem = -1;
	static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	int dir = key == KEY_UP ? 0 : key == KEY_RIGHT ? 2 : key == KEY_DOWN ? 4 : key == KEY_LEFT ? 6 : -1;
	if (dir < 0) {
		message("nowhere.\n");
		prompt();
		return;
	}
	message(std::string(NAMES[dir]) + ".\n");
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	int vx = _world.objects[item].x, vy = _world.objects[item].y;
	_world.spendMoves(actingActor(), 5);
	// the raw view dissolves in at the telescope, goes out square by square, and dissolves back to the party (no key is waited for)
	_peek = true;
	_peekX = vx;
	_peekY = vy;
	dissolve();
	for (int steps = 0x28; steps >= 0; --steps) {
		vx = (vx + DX[dir]) & mask;
		vy = (vy + DY[dir]) & mask;
		_peekX = vx;
		_peekY = vy;
		if (animationFrame)
			for (int hold = 0; hold < 4; ++hold) // (a redraw of the original for each square)
				animationFrame();
		if ((_world.map.tile(z, vx, vy) & 0xFF) >= 0xFC)
			break;
	}
	_peek = false;
	dissolve();
	message("\nDone\n");
	prompt();
}

// use_shovel (34656): "Direction:", then the square next to the user is dug at. On the surface at 707,835 a hole (type 0x134, quality 0x13) appears if there is none yet;
// in the caves (levels 1-4, terrain tiles 108-111) one try in 32 finds a water fountain (0xEA) and one in ten a gold nugget (0x59); anything else fails.
// (sub_334B1(x, y, z, 0x134): a hole already there is looked for among the things on that square)
void Game::digAt(int key) {
	int item = _useItem;
	_useItem = -1;
	(void)item;
	static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	int dir = key == KEY_UP ? 0 : key == KEY_RIGHT ? 2 : key == KEY_DOWN ? 4 : key == KEY_LEFT ? 6 : -1;
	if (dir < 0) {
		message("nowhere.\n");
		prompt();
		return;
	}
	message(std::string(NAMES[dir]) + ".\n");
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	int tx = (x + DX[dir]) & mask, ty = (y + DY[dir]) & mask;
	int tile = _world.map.tile(z, tx, ty) & 0xFF;
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	bool hole = false;
	for (int i : here)
		hole |= _world.objects[i].type == 0x134;
	auto place = [&](int type, int frame, int quality, int quantity) {
		World::Obj o;
		o.status = 0;
		o.x = (uint16_t)tx;
		o.y = (uint16_t)ty;
		o.z = (uint8_t)z;
		o.type = (uint16_t)type;
		o.frame = (uint8_t)frame;
		o.quantity = (uint8_t)quantity;
		o.quality = (uint8_t)quality;
		o.actor = -1;
		o.parent = -1;
		_world.objects.push_back(o);
		_world.addToMap((int)_world.objects.size() - 1);
	};
	if (z == 0 && tx == 707 && ty == 835 && !hole) {
		place(0x134, 0, 0x13, 1);
		message("\nYou dig a hole.\n");
	} else if (z >= 1 && z <= 4 && tile >= 108 && tile <= 111) {
		if (_rng.next() % 32 == 0) {
			place(0xEA, 0, 0, 1);
			message("\nYou find a water fountain.\n");
		} else if (_rng.next() % 10 == 0) {
			place(0x59, 0, 0, 1);
			message("\nYou find a gold nugget.\n");
		} else {
			message("\nFailed\n");
		}
	} else {
		message("\nNo effect\n");
	}
	_world.spendMoves(actingActor(), 5);
	prompt();
}

// The Move command (sub_3151B), first half: the top thing on the chosen square (a person counts); within one square of the party, else "Out of range!"; "To " asks where to.
// APPROX(54): the cursor feedback of the original (sub_146A9, sub_263D4) is left out, and the inventory half (sub_3151B from loc_318D9) hands things to party members (`moveGive`) and into and out of containers (`moveInto`)
void Game::moveSelect(int tx, int ty) {
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int pick = -1;
	if (_world.game != GameId::Ultima6) { // the cursor's choice (target_at_square, sub_188F1)
		pick = seTargetAt(tx, ty);
	} else {
		for (size_t i = here.size(); i-- > 0;) {
			if (!_world.objects[here[i]].invisible()) {
				pick = here[i];
				break;
			}
		}
	}
	if (pick < 0) {
		message("nothing!\n");
		prompt();
		return;
	}
	const World::Obj &o = _world.objects[pick];
	message(bareName(o)); // object_name alone (cmd_move of all three games): a member's name, else the tile's, no article (compared with the running originals)
	message("\n");
	int a = _world.actorObject(actingActor());
	if (_world.game == GameId::MartianDreams && !carriedObject(o)) { // sub_16E45: the psychic reach of Use, radium that burns, and a fixture that is not loose
		if (a >= 0 && mdReach() < mdDistance(_world.objects[a].x, _world.objects[a].y, o.x, o.y)) {
			message("Out of range!\n");
			sfx(5);
			prompt();
			return;
		}
		int actor = actingActor();
		if (o.type == 0x1C0 || o.type == 0x1C1) {
			Equipment::Slots slots = Equipment::of(_world, actor);
			bool tongs = false;
			for (int h : {2, 5})
				tongs |= slots.object[h] >= 0 && _world.objects[slots.object[h]].type == 0x88;
			if (!mdPsychic(actor, 0) && actor != 6 && !tongs) {
				_world.actors.status[actor] |= 8;
				message("OUCH. It is very hot.\n");
			}
		}
		if ((o.type == 0x19B || o.type == 0x1CA) && !(o.quality & 1)) {
			message("It is fastened securely.\n");
			prompt();
			return;
		}
		_useItem = pick;
		_pending = 'm';
		message("Where? ");
		return;
	}
	if (a >= 0 && (std::abs((int)_world.objects[a].x - (int)o.x) > 1 || std::abs((int)_world.objects[a].y - (int)o.y) > 1)) {
		message("\nOut of range!\n");
		prompt();
		return;
	}
	_useItem = pick;
	_pending = 'm';
	message("To ");
}

// sub_3143B: whether the square a step from (x, y) in direction dir is closed to the object: it must be somewhere the object can lie (can_actor_enter) or a surface (sub_309C0);
// for a diagonal step one of the two squares beside the way must be as well.
bool Game::moveBlocked(int idx, int x, int y, int dir) {
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1}; // ds:01A2 / 01AA
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	MoveRules rules;
	auto open = [&](int sx, int sy) {
		sx &= mask;
		sy &= mask;
		return _movement.check(sx, sy, z, idx, rules).passable || dropSurface(sx, sy);
	};
	if (!open(x + DX[dir], y + DY[dir]))
		return true;
	if (!(dir & 1))
		return false;
	return !(open(x + DX[(dir + 7) & 7] , y + DY[(dir + 7) & 7]) || open(x + DX[(dir + 1) & 7], y + DY[(dir + 1) & 7]));
}

// The second half: a direction (the arrow keys and the number pad), then the thing moves one square: a person has to be overpowered ("Failed"), a thing goes into a
// container on the square that takes it, or onto the square if that is open ("Blocked" if not); a cannon turns to face the way it is pushed before it moves.
void Game::moveTo(int key) {
	int idx = _useItem;
	_useItem = -1;
	static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
	if (_world.game == GameId::Ultima6 && key >= '0' && key <= '9')
		key = KEY_NONE; // (a digit is no direction: "nowhere." in the running original; the keypad without Num Lock gives arrows)
	int dir = key == KEY_UP || key == '8' ? 0 : key == '9' || key == KEY_PGUP ? 1 : key == KEY_RIGHT || key == '6' ? 2 : key == '3' || key == KEY_PGDN ? 3 : key == KEY_DOWN || key == '2' ? 4 : key == '1' || key == KEY_END ? 5 : key == KEY_LEFT || key == '4' ? 6 : key == '7' || key == KEY_HOME ? 7 : -1;
	if (dir < 0) {
		message("nowhere.\n");
		prompt();
		return;
	}
	message(std::string(NAMES[dir]) + ".\n");
	World::Obj &o = _world.objects[idx];
	int w = _world.weightOf(idx) + _world.contentsWeight(idx);
	bool reduced = o.type == 0x58 || (o.type >= 0x41 && o.type <= 0x48);
	if (_world.game == GameId::MartianDreams) { // sub_16E45: the things that weigh a tenth (ds:0DB2) may weigh 0, a weight of 0xFF is too much
		static const uint16_t TENTH[18] = {0x39, 0x3A, 0x3B, 0x3C, 0x3F, 0x40, 0x5B, 0x5D, 0x5C, 0x6B, 0x83, 0x49, 0x4A, 0x4B, 0x4D, 0x14B, 0x18, 0x84};
		reduced = false;
		for (uint16_t t : TENTH)
			reduced |= o.type == t;
		if ((w == 0 && !reduced) || w >= 10000) {
			message("That is not possible.\n");
			sfx(5);
			prompt();
			return;
		}
	} else if (_world.game == GameId::SavageEmpire) { // sub_302B8: a thing whose weight in the table at ds:4709C is 0 is "Not possible." (the types that may weigh 0 are the list at ds:08DF)
		static const uint16_t ZERO_OK[17] = {0x29, 0x36, 0x37, 0x38, 0x47, 0x40, 0x49, 0x4A, 0x7B, 0x81, 0x82, 0x86, 0xBF, 0x45, 0x78, 0x48, 0x30};
		reduced = false;
		for (uint16_t t : ZERO_OK)
			reduced |= o.type == t;
		if (w == 0 && !reduced) {
			message("Not possible.\n");
			prompt();
			return;
		}
	} else if ((w == 0 && !reduced) || o.type == 0x19B) {
		message("\nNot possible\n");
		prompt();
		return;
	}
	int member = actingActor();
	if (o.actor >= 0) { // sub_212AC: the person's strength against the pusher's
		int chance = (_combat.adjustedStrength(o.actor) / 2 + 30 - _combat.adjustedStrength(member)) / 2;
		bool fails = chance > 1 + (int)(_rng.next() % 30) || o.actor == member || ((o.frame & 3) == 3 && o.type != 0x153);
		if (fails) {
			message(_world.game != GameId::Ultima6 ? "Failed.\n" : "\nFailed\n");
			if (_world.game == GameId::MartianDreams)
				sfx(5);
			prompt();
			return;
		}
	}
	_world.spendMoves(member, 5);
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	int ox = o.x, oy = o.y;
	int nx = (ox + DX[dir]) & mask, ny = (oy + DY[dir]) & mask;
	if (_world.game == GameId::MartianDreams && o.type != 0x18B && _world.mdLostAt(z, nx, ny)) { // cmd_move 1723D: the same for Martian Dreams
		if (o.actor >= 0)
			message("Failed.\n");
		else
			_world.deleteObject(idx);
		prompt();
		return;
	}
	if (_world.game == GameId::SavageEmpire && _world.seLostAt(z, nx, ny)) { // cmd_move 30565: a person will not go into water or a pit; a thing pushed in is gone
		if (o.actor >= 0)
			message("Failed.\n");
		else
			_world.deleteObject(idx);
		prompt();
		return;
	}
	std::vector<int> there;
	_world.objectsAt(nx, ny, z, there);
	int occupant = there.empty() ? -1 : there.back();
	if (_world.game == GameId::MartianDreams) { // sub_16E45: ice goes into an empty bucket; a panel (0x13A) or 0xCE is only moved onto a surface
		if (occupant >= 0 && o.type == 0x100 && _world.objects[occupant].type == 0xA0 && _world.objects[occupant].frame == 0) {
			_world.deleteObject(idx);
			_world.objects[occupant].frame = 2;
			prompt();
			return;
		}
		if ((o.type == 0x13A || o.type == 0xCE) && !dropSurface(nx, ny)) {
			std::string name = Describe::object(_world, o);
			for (const char *art : {"a ", "an ", "the "})
				if (name.compare(0, strlen(art), art) == 0) {
					name = name.substr(strlen(art));
					break;
				}
			message("The " + name + " cannot be moved onto the ground.\n");
			prompt();
			return;
		}
	}
	if (occupant >= 0 && dropRecipient(occupant, idx) && w < 0xFF) { // a container takes it
		dropPlace(idx, 1, nx, ny, occupant, false);
		prompt();
		return;
	}
	bool turns = o.type == 0xDD && o.frame != (dir >> 1); // a cannon
	if (moveBlocked(idx, ox, oy, dir)) {
		message(_world.game != GameId::Ultima6 ? "Blocked!\n" : "\nBlocked\n");
		if (_world.game == GameId::MartianDreams)
			sfx(5);
		if (turns)
			o.frame = (uint8_t)((dir >> 1) & 3);
	} else if (turns) {
		o.frame = (uint8_t)((dir >> 1) & 3);
	} else {
		_world.moveObject(idx, nx, ny, z);
	}
	prompt();
}

// The inventory half of Move: the thing chosen in the pack, then "To " and a party member (sub_3151B from loc_318D9). A worn amulet stays, a lit torch burns out (sub_1E8B6);
// the owner must be near (sub_1EE03: within four squares of the party); a stack asks "How many? "; the amulet cannot be given (the text comes after "To ").
void Game::moveItemStart(int idx, bool named) {
	World::Obj &o = _world.objects[idx];
	message((named ? "Move-" : "") + bareName(o) + "\n");
	if (o.location() == ObjRecord::READIED && o.type == 0x4C && _world.game == GameId::Ultima6) {
		message("\nMagical energy prevents you from removing the amulet.\n");
		prompt();
		return;
	}
	if (o.location() == ObjRecord::READIED && o.type == 0x5A && o.frame == 1 && _world.game == GameId::Ultima6) {
		_world.deleteObject(idx);
		message("\nA torch burned out.\n");
		prompt();
		return;
	}
	if (!memberNear(actingActor())) {
		message(_world.game == GameId::Ultima6 ? "\nThis person is not around!\n" : "\nThat person isn't here!\n");
		prompt();
		return;
	}
	_dropItem = idx;
	int have = _world.isStackable(o.type) ? _world.quantityOf(o) : 1;
	if (have > 1 && o.location() != ObjRecord::READIED) { // ask_quantity
		message("How many? ");
		_textActive = true;
		_textBuf.clear();
		_textMax = 3;
		_textPurpose = 8;
		return;
	}
	moveWhere(1);
}

void Game::moveWhere(int count) {
	_dropCount = count;
	message(_world.game == GameId::MartianDreams ? "Where? " : "To ");
	if (_world.objects[_dropItem].type == 0x4C && _world.game == GameId::Ultima6) {
		_dropItem = -1;
		message("\n\nMagical energy prevents you from removing the amulet.\n");
		prompt();
		return;
	}
	if (_world.game != GameId::Ultima6) { // cmd_move (SE 302B8, MD 16E45): the target is chosen with the cursor (a person, a container carried on the member's page, Savage Empire's stand)
		_pending = 'q';
		_inventory = false;
		_cursor = true;
		_cx = _cy = 5;
		return;
	}
	if (_world.game == GameId::Ultima6 && !_inventory) { // cmd_move: a cross on the map waits for who or what takes it (read_command_key), the panel staying at work
		_pending = 'q';
		_cursor = true;
		_cursorHidden = _noCross;
		_cx = _cy = 5;
		return;
	}
	_moveTarget = true;
}

// sub_1EE03: a person is around when within four squares of the party (and on its level)
bool Game::memberNear(int actor) const {
	int k = _world.actorObject(actor);
	if (k < 0 || _world.objects[k].deleted)
		return false;
	const World::Obj &o = _world.objects[k];
	return o.z == z && o.x > x - 5 && o.x < x + 5 && o.y > y - 5 && o.y < y + 5;
}

// The party member chosen (by number) to receive the thing: "Out of range!" if not near; the owner itself is "yourself."; otherwise the name and ".", the receiver must be in the party
// ("Only within the party!") and strong enough ("Can't carry!"); the thing leaves the owner (unreadied) and joins the receiver's pack; 5 moves.
void Game::moveGive(int target) {
	int idx = _dropItem, count = _dropCount;
	_dropItem = -1;
	_moveTarget = false;
	if (target < 0 || target >= _world.actors.partySize) {
		message("nobody.\n");
		prompt();
		return;
	}
	const int receiver = _world.actors.partyRoster[target], member = actingActor();
	int from = member; // who holds the thing: the member of the page it was chosen on, who need not be the one in control (cmd_move compares with word_3DD03's member)
	if (idx >= 0) {
		int top = idx;
		while (_world.objects[top].location() == ObjRecord::IN_CONTAINER && _world.objects[top].parent >= 0)
			top = _world.objects[top].parent;
		if (carriedObject(_world.objects[top]))
			from = _world.objects[top].parent;
	}
	if (!memberNear(receiver)) {
		message("\n\nOut of range!\n");
		prompt();
		return;
	}
	if (receiver == from) {
		message("yourself.\n");
		_world.spendMoves(member, 5);
		prompt();
		return;
	}
	message(std::string((const char *)_world.actors.partyNames[target]) + ".\n");
	if (!(_world.actors.status[receiver] & 0x80)) {
		message("\nOnly within the party!\n");
		prompt();
		return;
	}
	World::Obj &o = _world.objects[idx];
	bool stack = _world.isStackable(o.type);
	int weight = stack ? _world.weightOfType(o.type, count) : _world.weightOf(idx) + _world.contentsWeight(idx);
	if (_world.actors.strength[receiver] * 20 < weight + _world.carriedWeight(receiver)) {
		message("\nCan't carry!\n");
		prompt();
		return;
	}
	if (o.location() == ObjRecord::READIED)
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
	if (stack) {
		int have = _world.quantityOf(o), type = o.type, quality = o.quality;
		_world.addToInventory(receiver, type, quality, count);
		if (count >= have)
			_world.deleteObject(idx);
		else
			_world.setQuantity(_world.objects[idx], have - count);
	} else {
		o.parent = receiver;
	}
	_world.spendMoves(member, 5);
	prompt();
}

// cmd_move 31C24-31EF2, the inventory half once the place is chosen: into a container of the pack (or, with the open one, out of it); the things that are refused and the words are the original's.
// The place is chosen with the arrow keys and Enter (own: the original's cursor), '0' being the container that is open.
void Game::moveInto(int dest) {
	int idx = _dropItem, count = _dropCount;
	_dropItem = -1;
	_moveTarget = false;
	if (dest < 0 || idx < 0 || !(_world.objects[dest].status & 0x18)) {
		message("nobody.\n");
		prompt();
		return;
	}
	auto holderOf = [&](int i) { // outermost_holder: up through the containers to the person
		while (_world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent >= 0)
			i = _world.objects[i].parent;
		return _world.objects[i].parent;
	};
	World::Obj &d = _world.objects[dest];
	World::Obj &o = _world.objects[idx];
	if (!isContainerType(d.type)) {
		message("\n\nnot a container\n");
	} else if (holderOf(dest) != holderOf(idx)) {
		message("\n\nCan't move to another person's bag.\n");
	} else if (o.location() == ObjRecord::READIED) {
		message("\n\nYou have to unready it first.\n");
	} else if (dest == idx) {
		message("\n\nHow can a container go into itself!\n");
	} else if (d.type == 0x39 && o.type != 0x3A) {
		message("\n\nOnly spells can go into the spellbook.\n");
	} else if (d.type == 0x3E && o.type != 0x49) {
		message("\n\nOnly moonstones can go into the vortex cube.\n");
	} else {
		bool out = o.location() == ObjRecord::IN_CONTAINER && o.parent == dest;
		if (out && d.type == 0x39 && o.type == 0x3A) {
			message("\n\nSpells are not suppose to be taken out from the Spellbook.\n");
			prompt();
			return;
		}
		message(out ? "out of " : "into ");
		_world.spendMoves(actingActor(), 5);
		int recipient = dest; // where it goes: the container, or (out of it) what holds the container
		if (out && d.location() != ObjRecord::IN_CONTAINER) {
			int actor = d.parent, type = o.type, quality = o.quality, have = _world.quantityOf(o);
			if (_world.isStackable(type)) {
				_world.addToInventory(actor, type, quality, count);
				if (count >= have)
					_world.deleteObject(idx);
				else
					_world.setQuantity(o, have - count);
			} else {
				o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
				o.parent = actor;
			}
		} else {
			if (out)
				recipient = d.parent;
			dropPlace(idx, count, 0, 0, recipient, false);
		}
		message(Describe::object(_world, d) + "\n");
	}
	prompt();
}

// sub_32BC7, using a staff: it must be readied; its first charge (0x150, the quality is the spell) names the spell, which is cast as if by the Avatar but at no cost
// ("With Kal Wis Ylem", then as cast_spell_effect), and the charge is used up
void Game::useStaff(int idx) {
	if ((_world.objects[idx].status & 0x18) != 0x18) {
		message("\nNot readied.\n");
		return;
	}
	int charge = -1;
	for (size_t i = 0; i < _world.objects.size() && charge < 0; ++i) {
		const World::Obj &c = _world.objects[i];
		if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx && c.type == 0x150)
			charge = (int)i;
	}
	if (charge < 0) {
		message("\nNo effect\n");
		return;
	}
	const Magic::SpellInfo *spell = Magic::byIndex(_world.objects[charge].quality);
	_world.deleteObject(charge);
	if (!spell) {
		message("\nNo effect\n");
		return;
	}
	message("With " + Magic::words(*spell) + "\n");
	castSpell(spell, actingActor(), false);
}

// The Use command's target: the objects on the square the player points at (cmd_use selects the top one).
bool Game::targetPending() const { // ('g' is Martian Dreams' Get, chosen with the cursor)
	return _pending == 'G' || _pending == 'g' || _pending == 'U' || _pending == 'M' || _pending == 'L' || _pending == 't' || _pending == 'a' || _pending == 'q';
}

// A click on a thing or an empty place of the page while a command waits (every case tried in the running original)
void Game::aimAt(int item) {
	const int cmd = _pending;
	_pending = 0;
	_cursor = false;
	_cursorHidden = false;
	if (cmd == 'q') { // the thing that takes what "Move-" holds
		if (_world.game == GameId::Ultima6)
			moveInto(item);
		else
			seMoveItemOnto(item, 0, 0);
		return;
	}
	if (cmd == 'L') {
		if (item >= 0) {
			look(0, 0, item);
			return;
		}
		message(_world.game == GameId::Ultima6 ? "Thou dost see nothing.\n" : _world.game == GameId::SavageEmpire ? "You see nothing.\n" : "You see nothing!\n.\n");
	} else if (cmd == 'a') {
		message("what?\n");
	} else if (cmd == 't') {
		message("nothing!\n");
	} else if (item < 0 || cmd == 'G' || cmd == 'g') {
		message(_world.game == GameId::Ultima6 ? "nothing\n" : "nothing!\n");
	} else if (cmd == 'M') {
		moveItemStart(item, false);
		return;
	} else {
		useObject(item);
		if (_pending || _instrument)
			return;
	}
	prompt();
}

void Game::useAt(int tx, int ty) {
	if (useHorse(tx, ty)) {
		prompt();
		return;
	}
	if (boardOrLeave(tx, ty)) {
		prompt();
		return;
	}
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int pick = -1;
	if (_world.game == GameId::SavageEmpire) { // cmd_use (35E7x): what the cursor chose (target_at_square); a person other than the turtles and their riders is replaced by the thing on his square (main_part_of_object)
		pick = seTargetAt(tx, ty);
		if (pick >= 0) {
			const World::Obj &o = _world.objects[pick];
			if (o.actor >= 0 && o.type != 0x12E && o.type != 0x133 && !(_aboard && o.type == 0xED)) // (the raft with the party on it works as before)
				pick = seMainPart(pick, false);
		}
		here.clear();
	}
	if (_world.game == GameId::MartianDreams) { // sub_361AC: what the cursor chose (sub_188F1, the spill included); a person is replaced by the top thing on his square
		pick = seTargetAt(tx, ty);
		if (pick >= 0 && _world.objects[pick].actor >= 0)
			pick = mdThingAt(_world.objects[pick].x, _world.objects[pick].y);
		here.clear();
		_useSqX = tx;
		_useSqY = ty;
	}
	for (size_t i = here.size(); i-- > 0;) {
		const World::Obj &o = _world.objects[here[i]];
		bool turtle = _world.game == GameId::SavageEmpire && (o.type == 0x12E || o.type == 0x133 || (_aboard && o.type == 0xED)); // (the turtles, their riders and the raft with the party on it are actors that Savage Empire's Use works on)
		if ((o.actor >= 0 && !turtle) || o.invisible())
			continue;
		if (pick < 0)
			pick = here[i];
		if (_world.game == GameId::MartianDreams ? mdUsable(o.type) : _world.game == GameId::SavageEmpire ? seUsable(o.type) : usable(o.type)) {
			pick = here[i];
			break;
		}
	}
	if (pick < 0) {
		if (_world.game == GameId::SavageEmpire)
			seUseTerrain(tx, ty);
		else
			message(_world.game == GameId::MartianDreams ? "nothing!\n" : "nothing\n");
	} else {
		useObject(pick);
	}
	_useSqX = _useSqY = -1;
	if (!_pending && !_instrument)
		prompt();
}

} // namespace Ultima6
} // namespace Ultima6
