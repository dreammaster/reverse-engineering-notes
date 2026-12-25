#include "ultima6/session.h"

#include "ultima6/describe.h"
#include "ultima6/equipment.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

// The party follows its leader (sub_275BD): each member steps into the square the member ahead of it has just left.
// APPROX(4): not the original's exact behaviour, see docs/approximations.md
// sub_26D19: a follower that has been swallowed (movement flag 0x10) is held unless a strength test (a number from 1 to 30 under its strength) frees it ("<name> regurgitated!");
// if not it is hurt for 1-15 and loses its moves. True while it is held.
bool Game::heldFollower(int actor) {
	ObjList &a = _world.actors;
	if (!(a.movementFlags[actor] & 0x10))
		return false;
	if (a.worktype[actor] == 2)
		message("\n" + _combat.nameOf(actor) + ":\nARGH!\n");
	int roll = 1 + (int)(_rng.next() % 30);
	if (roll < _combat.adjustedStrength(actor)) {
		message(_combat.nameOf(actor) + " regurgitated!\n");
		a.movementFlags[actor] &= ~0x10;
		return false;
	}
	_combat.applyDamage(actor, actor, 1 + (int)(_rng.next() % 15));
	a.moves[actor] = 0;
	return true;
}

// sub_26DC6: whether a square is a good one for the follower in a slot of the formation: some follower of an earlier slot stands next to it (within one square, counting the rider's
// tile of a horse) and none on it (a horse 0x162 may share)
int Game::formationBusy(int slot, int x, int y) {
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	const ObjList &a = _world.actors;
	int own = _world.actorObject(_formation[slot]);
	bool ownHorse = own >= 0 && _world.objects[own].type == 0x162;
	int good = 0;
	for (int s = 0; s < slot; ++s) {
		int k = _world.actorObject(_formation[s]);
		if (k < 0)
			continue;
		const World::Obj &p = _world.objects[k];
		int px = (int)p.x - x, py = (int)p.y - y;
		if (px == 0 && py == 0 && p.type != 0x162 && !ownHorse)
			return 0;
		if (px > -2 && px < 2 && py > -2 && py < 2)
			good = 1;
		if (p.type == 0x1AF) {
			int d = p.frame & 6;
			px -= DX[d];
			py -= DY[d];
			if (px == 0 && py == 0 && !ownHorse)
				return 0;
			if (px > -2 && px < 2 && py > -2 && py < 2)
				good = 1;
		}
	}
	(void)a;
	return good;
}

// sub_26F03, after the party has moved: the followers (worktype 1) take their places behind the leader. Slot n lies back[n] squares behind the leader, lateral[n] to the side, in the
// way the leader faces; a follower in a slot that has a neighbour in an earlier slot stays, in the second pass moving only if its place lies ahead of it (mode 0), else it takes the
// one of the eight squares round it that it may enter and lies nearest its place (one next to an earlier follower counts most). Each follower is charged 5 moves.
void Game::followLeader(int mode) {
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	static const int LATERAL[11] = {0, -1, 1, 0, -2, 2, -1, 1, -3, 3, 0}, BACK[11] = {0, 1, 1, 2, 2, 2, 3, 3, 3, 3, 1};
	ObjList &a = _world.actors;
	if (_aboard)
		return;
	if (_solo >= 0)
		return; // the others stand where they are
	int leader = a.partyRoster[0], lk = _world.actorObject(leader);
	if (lk < 0)
		return;
	_formation[0] = leader; // the first slot of the original's table (ds:C102 in Martian Dreams) holds the leader; the loop below only fills the others
	int lx = _world.objects[lk].x, ly = _world.objects[lk].y, lt = _world.objects[lk].type;
	const bool spinoffPeople = (_world.game == GameId::SavageEmpire && ((lt >= 0x136 && lt <= 0x146) || lt == 0x12D)) || (_world.game == GameId::MartianDreams && lt >= 0x156 && lt <= 0x166);
	int heading = (lt >= 0x178 && lt <= 0x19A) || lt == 0x16B || (spinoffPeople && _world.game != GameId::MartianDreams) ? (_world.objects[lk].frame >> 1) & 6 : (a.movementFlags[leader] & 7) & 6;
	MoveRules rules;
	rules.partyMayShuffle = _world.game == GameId::MartianDreams; // (sub_27A46 does not clear the permission to change places, word_40EE3, which sub_26F03 of Ultima VI clears: a follower may step onto another member's square, which then steps off it in its own turn)
	int mask = z == 0 ? 0x3FF : 0xFF;
	for (int pass = 0; pass < 2; ++pass) {
		int slot = 1;
		for (int r = 0; r < a.partySize; ++r) {
			int si = a.partyRoster[r];
			if (slot < 16)
				_formation[slot] = si;
			if (slot > 10)
				break;
			int tx = lx - DX[heading] * BACK[slot] - DY[heading] * LATERAL[slot], ty = ly + DX[heading] * LATERAL[slot] - DY[heading] * BACK[slot];
			int k = _world.actorObject(si);
			if (si == leader || k < 0 || _world.objects[k].z != z || a.worktype[si] != 1 || heldFollower(si) || (a.status[si] & 0x16) || (a.movementFlags[si] & 0x10))
				continue;
			int saved = (int8_t)a.moves[si];
			int fx = _world.objects[k].x, fy = _world.objects[k].y;
			bool move;
			if (!formationBusy(slot, fx, fy))
				move = true;
			else if (pass != 1)
				move = false;
			else if (mode != 0)
				move = !(tx == fx && ty == fy);
			else
				move = (tx - fx) * DX[heading] + (ty - fy) * DY[heading] > 0;
			if (move) {
				bool here = formationBusy(slot, fx, fy) != 0;
				int best = -1, bestScore = 0;
				for (int d = 0; d < 8; ++d) {
					int nx = (fx + DX[d]) & mask, ny = (fy + DY[d]) & mask;
					if (!_movement.check(nx, ny, z, k, rules).passable)
						continue;
					int score = 0x100;
					if (formationBusy(slot, nx, ny))
						score += 0x100;
					else if (here)
						score = 0;
					score -= std::abs(nx - tx) + std::abs(ny - ty);
					if (score > bestScore) {
						bestScore = score;
						best = d;
					}
				}
				if (best >= 0) {
					_world.moveObject(k, (fx + DX[best]) & mask, (fy + DY[best]) & mask, z);
					a.movementFlags[si] = (uint8_t)((a.movementFlags[si] & ~7) | best); // the way it faces
					_actors.face(si, best, true);
				}
			}
			a.moves[si] = (uint8_t)saved;
			_world.spendMoves(si, 5);
			++slot;
		}
	}
}
// cmd_attack / sub_2D7B5 / sub_2D865: "Attack with <weapon>-" and the cursor, once for each weapon in the attacker's hands ("with bare hands-" with none, "with ship cannons-" on a ship)
void Game::attackWeapon() {
	if (_attackWeapons.empty()) {
		message(_aboard ? "with ship cannons-" : "with bare hands-");
	} else {
		const World::Obj &w = _world.objects[_attackWeapons[_attackIndex]];
		message("with " + Describe::tileName(_world, _world.baseTile.firstTile[w.type] + w.frame, false) + "-"); // (get_object_name: the name alone, no article; the running original says "with sword-")
	}
	_pending = 'a';
	_cursor = true;
	_cx = _cy = 5;
}

// sub_2D865 and perform_attack: a bow wants arrows and a crossbow bolts ("Out of arrows!", "Out of bolts!"); the target is named ("pass." for oneself, "nothing!" for an empty square,
// the terrain else); beyond the weapon's reach "Out of range!"; a weapon that hits costs one arrow or bolt either way. Then the next weapon is asked about, and the blows cost 10 moves.
// APPROX(18): the flight of missiles is World::boltPath, not sub_37CBD's own; the boomerang and the Zu Ylem's effect are not done (see docs/approximations.md row 18)
void Game::attackAt(int tx, int ty) {
	int attacker = _world.actors.partyRoster[_member];
	int weaponIdx = _attackIndex < _attackWeapons.size() ? _attackWeapons[_attackIndex] : -1;
	int weapon = weaponIdx >= 0 ? _world.objects[weaponIdx].type : _aboard && _world.objects[_leaderObject].type == 0x19C ? 0x19C : _world.objects[_world.actorObject(attacker)].type; // a ship fires its cannons
	if (_world.game != GameId::Ultima6)
		message("\n"); // (Ultima VI names the target on the line of "Attack with sword-": the running original says "sword-pass.")
	// the arrows and bolts
	const bool mdGame = _world.game == GameId::MartianDreams;
	const bool seGame = _world.game == GameId::SavageEmpire;
	int ammo = mdGame ? Combat::mdAmmo(weapon) : seGame ? Combat::seAmmo(weapon) : (weapon == 0x29 || weapon == 0x36) ? 0x37 : (weapon == 0x2A || weapon == 0x32) ? 0x38 : 0;
	bool done = false;
	if (seGame && weapon == 0x32 && weaponIdx >= 0 && _world.objects[weaponIdx].frame == 0) { // sub_2B9E7: a flintlock must be loaded (frame 1); a shot empties it
		message("Flintlock not loaded!\n");
		done = true;
	}
	if (mdGame && weaponIdx >= 0) { // sub_1ADCA: a thrown stack that is gone, a ray gun without charges (or, set to 2, with fewer than 4)
		const World::Obj &wo = _world.objects[weaponIdx];
		if (((weapon == 0x81 || weapon == 0x105) && wo.quantity == 0) || ((weapon == 0xF0 || weapon == 0xF1) && (wo.quantity == 0 || (wo.quality == 2 && wo.quantity < 4)))) {
			message("Out of ammunition!\n");
			done = true;
		}
	}
	int have = 0;
	if (ammo) {
		std::vector<int> inv;
		_world.inventory(attacker, inv);
		for (int i : inv)
			if (_world.objects[i].type == ammo)
				have += _world.quantityOf(_world.objects[i]);
	}
	if (ammo && have == 0) { // none to be had: the weapon is skipped
		if (seGame) // sub_2B9E7
			message(weapon == 0x1F ? "Out of arrows!\n" : weapon == 0x20 ? "Out of darts!\n" : weapon == 0x25 ? "Out of spears!\n" : "Out of ammunition!\n");
		else
			message(mdGame ? (weapon == 0x30 ? "Out of arrows!\n" : "Out of ammunition!\n") : ammo == 0x37 ? "Out of arrows!\n" : "Out of bolts!\n");
		done = true;
	}
	int target = -1, thing = -1;
	std::vector<int> here;
	if (seGame && !done) { // sub_2B9E7 and attack_with_weapon: the square is named and the blow goes there, person, thing or nothing
		seAttackCommand(attacker, weapon, tx, ty);
		done = true;
	}
	if (mdGame && !done) { // weapon_ammo_spend and attack_with_weapon (ray_gun_setting): the same
		mdAttackCommand(attacker, weapon, tx, ty);
		done = true;
	}
	if (!done) {
		_world.objectsAt(tx, ty, z, here);
		for (int i : here)
			if (_world.objects[i].actor >= 0)
				target = _world.objects[i].actor;
		if (target == attacker) {
			message("pass.\n");
			done = true;
		} else if (target >= 0) {
			message(_combat.nameOf(target) + ".\n");
		} else if (mdGame && mdBreakableAt(tx, ty) >= 0) { // sub_1A45C's thing branch: a pod, a window ... is struck
			int thing = mdBreakableAt(tx, ty);
			message(Describe::object(_world, _world.objects[thing]) + ".\n");
			const World::Obj &me = _world.objects[_world.actorObject(attacker)];
			if (std::max(std::abs(tx - me.x), std::abs(ty - me.y)) > Combat::rangeOf(weapon)) {
				message("Out of range!\n");
				sfx(0xC);
			} else {
				mdHitThing(attacker, thing, weapon);
			}
		} else if (_world.game == GameId::Ultima6 && (thing = attackableThing(tx, ty)) >= 0) { // attackable_actor_at: a thing, when nobody is there
			message(bareName(_world.objects[thing]) + ".\n"); // (no article: "Attack with sword-carpet.")
		} else {
			message("nothing!\n");
		}
	}
	if (!done && thing >= 0) {
		// perform_attack for a thing: it is always hit (combat_hit_check), by a roll of 1 up to what the weapon does; no armour; a missile uses up its arrow or bolt
		const World::Obj &me = _world.objects[_world.actorObject(attacker)];
		const World::Obj tobj = _world.objects[thing];
		int dx = std::abs((int)tobj.x - x), dy = std::abs((int)tobj.y - y);
		static const uint8_t DIST2[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {1, 1, 2, 3, 4, 5, 6, 7}, {2, 2, 2, 3, 4, 5, 6, 7}, {3, 3, 3, 4, 5, 6, 7, 7},
											{4, 4, 4, 5, 6, 7, 7, 8}, {5, 5, 5, 6, 7, 7, 8, 8}, {6, 6, 6, 7, 7, 8, 8, 8}, {7, 7, 7, 7, 8, 8, 8, 8}};
		(void)me;
		if (dx >= 8 || dy >= 8 || DIST2[dx][dy] > Combat::rangeOf(weapon)) {
			message("Out of range!\n");
			sfx(0xC);
		} else {
			// what flies at a thing is seen on its way (and the boomerang coming back)
			const int fx = me.x, fy = me.y, shape = Combat::flies(weapon, tx - fx, ty - fy) ? _combat.missileShape(attacker, weapon, weaponIdx) : 0;
			if (shape && _world.game == GameId::Ultima6) {
				flyMissiles(shape, 0, z, fx, fy, {{tx, ty}}, std::max(Combat::rangeOf(weapon), Combat::distance(std::abs(tx - fx), std::abs(ty - fy))));
				if (weapon == 0x31)
					flyMissiles(shape, FLIGHT_RETURN, z, tx, ty, {{fx, fy}}, 100);
			}
			if (ammo)
				_world.removeFromInventory(attacker, ammo, 0, weapon == 0x32 ? 3 : 1);
			int maxDamage = Combat::weaponDamageOf(weapon);
			if (maxDamage < 0) {
				const CreatureStats *own = Combat::stats(weapon);
				maxDamage = own ? own->dmg : 1;
			}
			int damage = maxDamage == -1 ? 1 : (maxDamage > 1 && maxDamage < 255) ? 1 + (int)(_rng.next() % maxDamage) : maxDamage;
			hurtThing(thing, damage);
		}
	}
	// (Ultima VI: a square with nobody and nothing to strike is attacked as well, a missile flies there)
	if (!done && (target >= 0 || (_world.game == GameId::Ultima6 && thing < 0))) {
		int k = target >= 0 ? _world.actorObject(target) : -1;
		const int aimX = k >= 0 ? (int)_world.objects[k].x : tx, aimY = k >= 0 ? (int)_world.objects[k].y : ty;
		int dx = std::abs(aimX - x), dy = std::abs(aimY - y);
		static const uint8_t DIST[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {1, 1, 2, 3, 4, 5, 6, 7}, {2, 2, 2, 3, 4, 5, 6, 7}, {3, 3, 3, 4, 5, 6, 7, 7},
										   {4, 4, 4, 5, 6, 7, 7, 8}, {5, 5, 5, 6, 7, 7, 8, 8}, {6, 6, 6, 7, 7, 8, 8, 8}, {7, 7, 7, 7, 8, 8, 8, 8}};
		if (dx >= 8 || dy >= 8 || DIST[dx][dy] > Combat::rangeOf(weapon)) {
			message("Out of range!\n");
			sfx(0xC); // sub_2D865 2D9F3
		} else {
			if (weapon != 0x19C) { // perform_attack 2D1DE: the attacker turns to the target, along the longer way (west, east, north or south)
				int fx = aimX - (int)_world.objects[_world.actorObject(attacker)].x, fy = aimY - (int)_world.objects[_world.actorObject(attacker)].y;
				int fdir = std::abs(fx) > std::abs(fy) ? (fx < 0 ? 6 : 2) : (fy < 0 ? 0 : 4);
				_world.actors.movementFlags[attacker] = (uint8_t)((_world.actors.movementFlags[attacker] & 0xF8) | fdir); // (the facing is kept in the movement flags, perform_attack 2D293)
				_actors.face(attacker, fdir);
			}
			const World::Obj &from = _world.objects[_world.actorObject(attacker)];
			int opp = Combat::flies(weapon, aimX - (int)from.x, aimY - (int)from.y) ? _combat.interferer(attacker, _timeStop > 0) : -1;
			if (opp >= 0) { // perform_attack 2D248 and sub_2D865 2D9B2: somebody next to the shooter, who struck it, stops the shot
				sfx(0xC);
				message(_combat.nameOf(opp) + " interferes!\n");
			} else if (_world.game == GameId::MartianDreams && (weapon == 0x2B || weapon == 0x2D || weapon == 0xF0 || weapon == 0xF1)) {
				// sub_1A6F2: the setting (the quality of the gun) of a 0x2D or a ray gun chooses the bolt (below 2) and the ray (not 1); the bolt of a 0x2D takes a cartridge 0x3B, its ray and a 0x2B's a
				// cartridge 0x3A, a ray gun's ray 4 charges (it fires only with that many left)
				int q = weaponIdx >= 0 ? _world.objects[weaponIdx].quality : 0;
				bool bolt = weapon == 0x2D && q < 2, ray = weapon == 0x2B || q != 1 || weapon == 0xF0 || weapon == 0xF1; // APPROX(97): a ray gun at setting 1 fires its ray free
				if (weapon == 0x2D && bolt && _world.removeFromInventory(attacker, 0x3B, 0, 1) == 0)
					bolt = false;
				if ((weapon == 0x2B || weapon == 0x2D) && ray && _world.removeFromInventory(attacker, 0x3A, 0, 1) == 0)
					ray = false;
				if ((weapon == 0xF0 || weapon == 0xF1) && weaponIdx >= 0) {
					if (q != 1 && _world.objects[weaponIdx].quantity < 4)
						ray = false;
					else if (q != 1)
						_world.objects[weaponIdx].quantity = (uint8_t)(_world.objects[weaponIdx].quantity - 4);
				}
				if (bolt)
					_combat.attackWith(attacker, target, weapon, true);
				if (ray)
					mdRayShot(attacker, weapon, tx, ty); // sub_18A64: the ray guns
				if (!bolt && !ray)
					message("Out of ammunition!\n");
			} else {
				_combat.attackWith(attacker, target, weapon, true, -1, tx, ty);
			}
		}
	}
	_world.spendMoves(attacker, 10); // sub_2DA99: sub_26CC4(attacker, 0x0A)
	if (_world.actors.hp[1] == 0 && (_world.actors.status[1] & 0x10))
		avatarDied();
	if (++_attackIndex < _attackWeapons.size()) { // the next weapon in the hands
		message("\nAttack ");
		attackWeapon();
		return;
	}
	prompt();
}

// Keys while the inventory is on show: select, ready or unready, drop, leave.
// APPROX(28): not the original's exact behaviour, see docs/approximations.md
// use_vortex_cube: the Codex at the end of the game is complete when both lenses lie in the Codex chamber's pedestals; using the cube then ends the game.
// APPROX(49): the check for the three objects and the text come from END.EXE's documentation (docs/u6_ending.md); the handler itself is not traced
bool Game::useVortexCube() {
	struct Need {
		int type, x, y;
	};
	static const Need NEEDED[3] = {{0x18A, 921, 851}, {0x18C, 925, 851}, {0x3B, 923, 851}};
	for (const Need &n : NEEDED) {
		bool found = false;
		for (const World::Obj &o : _world.objects)
			found |= !o.deleted && o.onMap() && o.type == n.type && o.x == n.x && o.y == n.y;
		if (!found)
			return false;
	}
	message("\nThe Codex has vanished!\n");
	_ending = 1;
	return true;
}

void Game::timePlayed(int &years, int &months, int &days) const {
	days = gameClock.day - 4;
	months = gameClock.month - 7;
	years = gameClock.year - 161;
	if (days < 0) {
		days += 28;
		--months;
	}
	if (months < 0) {
		months += 13;
		--years;
	}
	if (years < 0)
		years = months = days = 0;
}

// cmd_ready: "Ready-" and the name; only things with a place can be readied ("Can't be readied!"); the readied weights must stay within ten times the strength ("Too heavy!"); the place
// (Equipment::target) must be free ("No place to put!"). A ring of invisibility (0x102) makes its wearer invisible.
// the storm cloak (0x51) stops the casting (byte_404B9, "No magic at this time!"); its storm on the screen (redraw_screen 12A54) is not drawn
void Game::readyObject(int idx) {
	int actor = _world.actors.partyRoster[_member];
	World::Obj &o = _world.objects[idx];
	const bool se = _world.game == GameId::SavageEmpire; // sub_1F404
	message("Ready-"); // (two strings, as cmd_ready prints them: the second one wraps by itself)
	message(std::string(o.type == (se ? 0xD0 : 0x5A) || (se && o.type == 0xD1) ? "torch" : bareName(o)) + "\n"); // (cmd_ready prints the name without article and quantity: "Ready-arrow")
	int cls = Equipment::slotClassOf(_world, idx);
	if (cls < 0) {
		message("\nCan't be readied!\n");
		prompt();
		return;
	}
	if (se && (o.type == 0x89 || o.type == 0x32 || o.type == 0x28) && actor != 7 && actor != 4 && actor != 1 && actor != 5) { // only the four who know them use the modern weapons
		message("\n" + std::string((const char *)_world.actors.partyNames[_member]) + " can't use modern weapons!\n");
		prompt();
		return;
	}
	int bare = _world.flags.block3[o.type & (TileFlags::BLOCK3 - 1)];
	if (!se && bare + Equipment::readiedWeight(_world, actor) > _world.actors.strength[actor] * 10) {
		message("\nToo heavy!\n");
		prompt();
		return;
	}
	Equipment::Slots slots = Equipment::of(_world, actor);
	const bool u6 = _world.game == GameId::Ultima6;
	const int place = u6 ? Equipment::readyTarget(slots, cls) : Equipment::target(_world, slots, cls);
	if (slots.object[place] >= 0 || (u6 && place == 5 && slots.twoHanded)) { // (a two-handed thing leaves its mark, a 1, in slot 5)
		message("\nNo place to put!\n");
		prompt();
		return;
	}
	if (se && _world.isStackable(o.type) && o.quantity > 1) { // one of a stack is readied, the rest stays in the pack
		World::Obj one = o;
		--o.quantity;
		one.quantity = 1;
		one.status = (uint8_t)((one.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
		_world.objects.push_back(one);
		prompt();
		return;
	}
	if (_world.game == GameId::Ultima6 && o.type == 0x5A) { // cmd_ready 1E7F1-1E82B: a torch is not taken out of its stack: one is given (give_thing, readied, frame 0) and the stack loses one
		World::Obj one = o;
		one.quantity = 1;
		one.frame = 0;
		one.status = (uint8_t)((one.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
		if (o.quantity > 1)
			--o.quantity;
		else
			_world.deleteObject(idx);
		_world.objects.push_back(one);
		prompt();
		return;
	}
	o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
	if (o.type == 0x51 && _world.game == GameId::Ultima6) {
		setNoMagicTimer(0x14); // cmd_ready 1E889: byte_404B9 = 0x14
		sparkle(_world.actorObject(actor), true);
	}
	if (o.type == 0x102) {
		int k = _world.actorObject(actor);
		if (k >= 0)
			_world.objects[k].status |= 0x02;
	}
	prompt();
}

// cmd_unready: "Unready-" and the name; an amulet stays on (sub_1E8B6)
void Game::unreadyObject(int idx) {
	World::Obj &o = _world.objects[idx];
	message("Unready-" + bareName(o) + "\n");
	if (o.type == 0x4C) {
		message("\nMagical energy prevents you from removing the amulet.\n");
	} else if (_world.game == GameId::Ultima6 && o.type == 0x5A) { // cmd_unready 1EA1E-1EA4F: the torch in hand is used up and one is added to the stack in the pack (sub_1B701)
		int holder = _world.actors.partyRoster[_member];
		_world.deleteObject(idx);
		_world.addToInventory(holder, 0x5A, 0, 1);
	} else {
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
		if (o.type == 0x51 && _world.game == GameId::Ultima6) {
			setNoMagicTimer(0); // sub_1E937
			sparkle(_world.actorObject(_world.actors.partyRoster[_member]), true);
		}
		if (o.type == 0x102) { // the invisibility ring is off
			int k = _world.actorObject(_world.actors.partyRoster[_member]);
			if (k >= 0)
				_world.objects[k].status &= ~0x02;
		}
	}
	prompt();
}

// Ultima VI's cursor on the member's page while "Drop-" waits (sub_16399, the grid byte_3DCE9 / byte_3DCEA; it starts on the first place of the pack): seven columns, the three of the doll (the middle
// place of the middle row holds the person and is stepped over) and the four of the pack, three rows, with the name's place above and the buttons' row below. Enter or D takes what lies there ("nothing"
// from an empty place), Escape and the space bar take the cross away, any other key gives up with "what?" (tried in the running original)
// sub_16399 (16B6C-16CA8): the cross on a member's page moves over a grid of seven columns (the doll in the first three, its middle stepped over) and rows -1 (the picture) to 3 (the buttons)
bool Game::moveCross(int key) {
	int dx = 0, dy = 0;
	switch (key) {
	case KEY_UP: dy = -1; break;
	case KEY_DOWN: dy = 1; break;
	case KEY_LEFT: dx = -1; break;
	case KEY_RIGHT: dx = 1; break;
	case KEY_HOME: dx = dy = -1; break;
	case KEY_PGUP: dx = 1; dy = -1; break;
	case KEY_END: dx = -1; dy = 1; break;
	case KEY_PGDN: dx = dy = 1; break;
	default: return false;
	}
	Equipment::Slots slots = Equipment::of(_world, _world.actors.partyRoster[_member]);
	int equipped = 0;
	for (int o : slots.object)
		equipped += o >= 0;
	const int packCount = (int)_items.size() - equipped;
	// Ultima VI's pack has 3 rows of 4; Martian Dreams and Savage Empire show 4, the fourth beside nothing of the doll, so that a step up or down into it goes to its first place (the running original)
	const int rows = packRows();
	int nx = _dropCol + dx, ny = _dropRow + dy;
	if (ny == 3 && ny < rows && nx >= 0 && nx < 3 && dy)
		nx = 3;
	if (nx >= 0 && nx < 7 && ny >= 0 && ny < rows && (nx >= 3 || ny < 3)) {
		if (nx == 1 && ny == 1) {
			nx += dx;
			ny += dy;
		}
		_dropCol = nx;
		_dropRow = ny;
	} else if ((nx <= 2 || nx >= 7) && ny < rows) {
		// the edge of the page: the cross stays
	} else if (ny >= rows) {
		if (key == KEY_DOWN && packCount - _packScroll > rows * 4) {
			_packScroll += 4;
			_dropCol = nx;
		} else {
			_dropRow = rows;
			_dropCol = std::max(0, std::min(4, nx));
		}
	} else if (ny < 0) {
		if (_packScroll) {
			_packScroll = std::max(0, _packScroll - 4);
			_dropCol = nx;
		} else {
			_dropRow = -1;
		}
	}
	return true;
}

void Game::crossPoint(int &px, int &py) const {
	static const int DOLL_Y[3][3] = {{24, 40, 56}, {16, 40, 64}, {24, 40, 56}};
	const bool u6 = _world.game == GameId::Ultima6;
	const int shift = u6 ? 0 : 8; // the doll and the buttons of Martian Dreams' and Savage Empire's page are 8 to the right, their buttons at y 102; the pack is in the same place
	const bool buttons = _dropRow >= packRows();
	px = _dropRow < 0 ? 272 : buttons ? 176 + shift + _dropCol * 16 : _dropCol < 3 ? 176 + shift + _dropCol * 24 : 200 + _dropCol * 16;
	py = _dropRow < 0 ? 16 : buttons ? (u6 ? 88 : 102) : _dropCol < 3 ? DOLL_Y[_dropCol][_dropRow] : 32 + _dropRow * 16;
}

void Game::statsButtonPoint(int &px, int &py) const { // the button of the stats page under the cross of "Drop-"
	const bool u6 = _world.game == GameId::Ultima6;
	px = (u6 ? 176 : 184) + std::min(_dropCol, 3) * 16;
	py = u6 ? 88 : 102;
}

bool Game::dropCursorKey(int key) {
	static const int SLOT[3][3] = {{1, 0, 4}, {2, -1, 5}, {3, 7, 6}};
	Equipment::Slots slots = Equipment::of(_world, _world.actors.partyRoster[_member]);
	int equipped = 0;
	for (int o : slots.object)
		equipped += o >= 0;
	const int packCount = (int)_items.size() - equipped;
	// the panel's keys go on working: the page turns to the stats or the list and back, to another member's, the combat mode changes
	const int size = _world.actors.partySize;
	if ((key == '*' || key == '/') && _dropView != 2) {
		_dropView = key == '/' ? 2 : _dropView == 1 ? 0 : 1;
		if (_dropView == 1) { // the cross goes to the button in its column, and stays on the buttons when the page comes back
			_dropRow = packRows();
			_dropCol = std::max(0, std::min(3, _dropCol));
		}
		_panelStats = _dropView == 1;
		_panelMember = _member;
		return true;
	}
	if ((key == '+' || key == '-') && _dropView != 2) {
		_member = std::max(0, std::min(size - 1, _member + (key == '+' ? 1 : -1)));
		_panelMember = _member;
		_holder = -1;
		_packScroll = 0;
		return true;
	}
	if (!_cursorHidden && _dropView == 1 && (key == KEY_LEFT || key == KEY_RIGHT)) {
		_dropCol = std::max(0, std::min(3, std::min(_dropCol, 3) + (key == KEY_RIGHT ? 1 : -1)));
		return true;
	}
	if (!_cursorHidden && _dropView == 1 && (key == KEY_UP || key == KEY_DOWN))
		return true;
	if (!_cursorHidden && _dropView == 1 && key == KEY_ENTER) { // the button under the cross
		int px, py;
		statsButtonPoint(px, py);
		const int code = mouseKey(px, py, false);
		return !code || handleKey(code);
	}
	if (!_cursorHidden && !_dropView && moveCross(key))
		return true;
	if (!_cursorHidden && _dropView != 2 && (key == KEY_ESC || key == KEY_SPACE)) { // (the list has no cross: Escape ends the choice at once)
		_cursorHidden = true;
		return true;
	}
	if (!_cursorHidden && !_dropView) {
		if (key == KEY_ENTER || key == 'd' || key == 'D') {
			if (_dropRow >= packRows()) { // on the buttons: the button is pressed and the choice goes on
				int px, py;
				crossPoint(px, py);
				const int code = mouseKey(px, py, false);
				return !code || handleKey(code);
			}
			int item = -1;
			if (_dropRow >= 0 && _dropRow < packRows()) {
				if (_dropCol < 3)
					item = slots.object[SLOT[_dropRow][_dropCol]];
				else if (_packScroll + _dropRow * 4 + _dropCol - 3 < packCount)
					item = _items[equipped + _packScroll + _dropRow * 4 + _dropCol - 3];
			}
			if (item >= 0) {
				dropStart(item);
				return true;
			}
			_dropPending = false;
			_inventory = false;
			message(_world.game == GameId::Ultima6 ? "nothing\n" : "nothing!\n");
			prompt();
			return true;
		}
	}
	_dropPending = false;
	_inventory = false;
	_cursorHidden = false;
	message("what?\n");
	prompt();
	return true;
}

// sub_1595D: a container of the pack opened on the member's page
void Game::openPackContainer(int idx) {
	const World::Obj &o = _world.objects[idx];
	if (o.type == 0x62 && (o.frame & 2)) {
		message("It's locked.\n");
		return;
	}
	if (o.type == 0x62 && o.frame == 1 && trapIn(idx)) // a trapped chest goes off as it is opened (15BC2), then opens all the same
		triggerTrap(idx);
	_holder = idx;
	_selected = 0;
	_packScroll = 0;
}

bool Game::inventoryKey(int key) {
	if (_holder >= 0) { // the container must still be in the member's hands, else the pack view shows the person again
		int top = _holder; // up through the containers to the thing that a person holds
		while (_world.objects[top].location() == ObjRecord::IN_CONTAINER && _world.objects[top].parent >= 0)
			top = _world.objects[top].parent;
		int loc = _world.objects[top].location();
		if (_world.objects[_holder].deleted || _stealing >= 0 || (loc != ObjRecord::IN_INVENTORY && loc != ObjRecord::READIED))
			_holder = -1;
	}
	inventoryItems(_world, _stealing >= 0 ? 100 + _stealing : _member, _items, _holder);
	int count = (int)_items.size();
	if (_dropPending)
		return dropCursorKey(key);
	if (_stealing >= 0 && (key == KEY_ESC || key == KEY_SPACE)) { // "Which object: " and nothing is chosen
		_stealing = -1;
		_inventory = false;
		message("nothing\n");
		prompt();
		return true;
	}
	if (_moveTarget) { // "To ": a party member by number, a container of the pack chosen with the arrow keys and Enter (cmd_move 31C24: the cursor's click on it), '0' the one that is open (the click on its picture: out of it), anything else is nobody
		bool arrow = key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN;
		if (key >= '1' && key <= '8') {
			moveGive(key - '1');
			return true;
		}
		if (key == KEY_ENTER && _world.game == GameId::Ultima6) {
			moveInto(_selected < count ? _items[_selected] : -1);
			return true;
		}
		if (key == '0' && _holder >= 0 && _world.game == GameId::Ultima6) {
			moveInto(_holder);
			return true;
		}
		if (!arrow) {
			moveGive(-1);
			return true;
		}
	}
	if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN)
		_invMouse = false;
	switch (key) {
	case KEY_LEFT:
		_selected = std::max(0, _selected - 1);
		break;
	case KEY_RIGHT:
		_selected = std::min(std::max(0, count - 1), _selected + 1);
		break;
	case KEY_UP: { // what is readied is a column of places, the pack a grid four across
		int eq = 0;
		for (int i : _items)
			eq += _world.objects[i].location() == ObjRecord::READIED;
		if (_selected >= eq + 4)
			_selected -= 4;
		else if (_selected >= eq && eq > 0)
			_selected = eq - 1;
		else
			_selected = std::max(0, _selected - 1);
		break;
	}
	case KEY_DOWN: {
		int eq = 0;
		for (int i : _items)
			eq += _world.objects[i].location() == ObjRecord::READIED;
		if (_selected >= eq)
			_selected = std::min(std::max(0, count - 1), _selected + 4);
		else
			_selected = std::min(std::max(0, count - 1), _selected + 1);
		break;
	}
	case KEY_ENTER:
		if (_stealing >= 0) {
			stealItem(_selected < count ? _items[_selected] : -1);
			break;
		}
		if (_dropPending) {
			if (_selected < count)
				dropStart(_items[_selected]);
			break;
		}
		if (_selected < count) {
			World::Obj &o = _world.objects[_items[_selected]];
			int actor = _world.actors.partyRoster[_member];
			if (isPackContainer(_world, _items[_selected]) && o.location() != ObjRecord::READIED) { // sub_1595D: a click on a container opens it (event 0xA0); a locked chest does not
				openPackContainer(_items[_selected]);
				break;
			}
			if (_world.game == GameId::Ultima6 && o.type == 90 && (o.frame & 1)) { // a lit torch: put it out
				int idx = _items[_selected];
				_world.deleteObject(idx);
				_world.addToInventory(actor, 90, 0, 1);
				message("\nA torch is doused.\n");
			} else if (_world.game == GameId::Ultima6 && o.type == 90) { // light one of the torches, which burns for a while in the hand
				// use_torch (32661): both hands full means no light; the torch burns for 200 minutes (0xC8)
				Equipment::Slots slots = Equipment::of(_world, actor);
				if (slots.twoHanded || (slots.object[2] >= 0 && slots.object[5] >= 0)) {
					message("\nNo free hand to hold the torch.\n");
					break;
				}
				World::Obj lit = o;
				_world.removeFromInventory(actor, 90, 0, 1);
				lit.frame = 1;
				lit.quantity = 200;
				lit.deleted = false;
				lit.status = (uint8_t)((lit.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
				lit.parent = actor;
				_world.objects.push_back(lit);
				message("\nTorch is lit.\n");
			} else if (o.location() == ObjRecord::READIED) {
				unreadyObject(_items[_selected]);
			} else if (Equipment::slotClassOf(_world, _items[_selected]) >= 0) {
				readyObject(_items[_selected]);
			} else {
				int idx = _items[_selected];
				useObject(idx);
				if (_pending || _instrument) // a key, lock pick or potion asks for its target on the map
					_inventory = false;
				inventoryItems(_world, _member, _items);
				_selected = std::max(0, std::min(_selected, (int)_items.size() - 1));
			}
		}
		break;
	case 'd':
	case 'D':
		if (_selected < count)
			dropStart(_items[_selected]);
		break;
	case 'm':
	case 'M':
		if (_selected < count)
			moveItemStart(_items[_selected]);
		break;
	case KEY_ESC:
	case 'i':
	case 'I':
	case KEY_SPACE:
		if (_holder >= 0) { // the way back up of event 0x9F: to the container it lies in, else to the person
			const World::Obj &c = _world.objects[_holder];
			_holder = c.location() == ObjRecord::IN_CONTAINER ? c.parent : -1;
			_selected = 0;
			_packScroll = 0;
			break;
		}
		_inventory = false;
		if (_dropPending) { // sub_17099 gave no object: "what?"
			_dropPending = false;
			message("what?\n");
		}
		prompt();
		break;
	default:
		break;
	}
	return true;
}

// Pickpocket (sub_24235) after "Which object: ": the thing chosen must be one the victim carries; an amulet that is worn cannot be taken ("Magical energy prevents you from removing the
// amulet.") and a torch that is lit burns out in the taking; the thief must be able to carry it ("Can't carry!"); a ring or cloak of invisibility stops working for its wearer;
// the thing goes into the thief's pack, "Success", and 5 karma are lost
void Game::stealItem(int idx) {
	int victim = _stealing, thief = actingActor();
	_stealing = -1;
	_inventory = false;
	if (idx < 0) {
		message("nothing\n");
		prompt();
		return;
	}
	World::Obj &o = _world.objects[idx];
	message(Describe::object(_world, o) + "\n");
	if (!(o.status & 0x18)) {
		message("\nNo effect\n");
		prompt();
		return;
	}
	if ((o.status & 0x18) == 0x18 && o.type == 0x4C) {
		message("\nMagical energy prevents you from removing the amulet.\n");
		prompt();
		return;
	}
	if ((o.status & 0x18) == 0x18 && o.type == 0x5A && o.frame == 1) {
		_world.deleteObject(idx);
		message("\nA torch burned out.\n");
		prompt();
		return;
	}
	if (_world.carriedWeight(thief) + _world.weightOf(idx) > _world.actors.strength[thief] * 20) {
		message("\nCan't carry!\n");
		prompt();
		return;
	}
	if ((o.status & 0x18) == 0x18 && o.type == 0x102)
		_world.objects[_world.actorObject(victim)].status &= ~0x02;
	{ // (cmd_pickpocket 242xx: the thing flies from its owner to the thief)
		const int from = _world.actorObject(victim), to = _world.actorObject(thief);
		if (from >= 0 && to >= 0)
			flyMissiles(_world.baseTile.firstTile[o.type] + o.frame, 0, z, _world.objects[from].x, _world.objects[from].y, {{_world.objects[to].x, _world.objects[to].y}}, 8);
	}
	int type = o.type, quality = o.quality, quantity = _world.quantityOf(o);
	if (_world.isStackable(type)) {
		_world.deleteObject(idx);
		_world.addToInventory(thief, type, quality, quantity);
	} else {
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
		o.parent = thief;
	}
	message("\nSuccess\n");
	if (_world.actors.globals.size() > 8)
		_world.actors.globals[8] = (uint8_t)(_world.actors.globals[8] > 5 ? _world.actors.globals[8] - 5 : 0);
	prompt();
}

// What a minute does to the party (as the original's time advance does it): poison hurts now and then, swamps poison, fire, traps and
// force fields burn, and the lit torch that is carried burns down.
// APPROX(9): not the original's exact behaviour, see docs/approximations.md
void Game::partyHazards(int only, int minutes) {
	if (_world.game == GameId::MartianDreams || _world.game == GameId::SavageEmpire)
		return; // sub_22B27 does it (md_hazards.cpp): the tiles are those of Mars; Savage Empire's advance of time (seAdvanceTime) has its own
	ObjList &a = _world.actors;
	for (int m = 0; m < a.partySize; ++m) {
		int actor = a.partyRoster[m];
		if (only >= 0 && actor != only)
			continue;
		int k = _world.actorObject(actor);
		if (k < 0 || _world.objects[k].deleted || a.hp[actor] == 0)
			continue;
		if (minutes == 1 && _world.game != GameId::MartianDreams && _world.game != GameId::Ultima6 && (a.status[actor] & 0x08) && !(a.status[actor] & 0x01) && _rng.next() % 8 == 0) // poisoned and not protected: 1 hp now and then (sub_13305 13716)
			_combat.applyDamage(actor, actor, 1);
		// a lit torch in hand burns down
		std::vector<int> inv;
		_world.inventory(actor, inv, false);
		// sub_13305 (133E5-135AD), for the things held in the hands: a lit torch loses a minute of its burn time half of the time and is gone
		// when it has none ("A torch burned out."); a regeneration ring (0x101) gives a hit point a minute; the invisibility ring (0x102), the
		// regeneration ring and the storm cloak (0x51) vanish now and then ("A ring has vanished!")
		for (int i : inv) {
			World::Obj &t = _world.objects[i];
			if (t.location() != ObjRecord::READIED)
				continue;
			const char *vanished = nullptr;
			if (t.type == 0x5A && (t.frame & 1)) {
				if (_rng.next() % 2) {
					if (t.quantity > minutes) {
						t.quantity = (uint8_t)(t.quantity - minutes);
					} else {
						message("A torch burned out.\n");
						_world.deleteObject(i);
					}
				}
			} else if (t.type == 0x102) {
				if (_rng.next() % 1001 == 429)
					vanished = "ring";
			} else if (t.type == 0x101) {
				a.hp[actor] = (uint8_t)std::min<int>(ActorStats::maxHealth(_world, actor), a.hp[actor] + minutes);
				if (_rng.next() % 1001 == 734)
					vanished = "ring";
			} else if (t.type == 0x51) {
				if (_rng.next() % 1001 == 588) {
					vanished = "cloak";
					setNoMagicTimer(0);
				} else if (_world.game == GameId::Ultima6) {
					setNoMagicTimer(1); // advance_time 13573 and 13763
				}
			}
			if (vanished) {
				if (t.type == 0x102 && k >= 0)
					_world.objects[k].status &= 0xFD; // the vanished ring of invisibility makes its wearer seen
				_world.deleteObject(i);
				if (t.type == 0x102 && _world.game == GameId::Ultima6)
					dissolve(); // (134C3: the wearer is seen again)
				sfx(0xC); // advance_time 135AD
				message(std::string("A ") + vanished + " has vanished!\n");
			}
		}
	}
}

// sub_12F9B (advance_time calls it once for each actor): an actor on the level of the party and within the 40 x 40 squares round it, that is not a balloon, boat or ship, not of a class
// that flies over the squares (flag 0x100) and has not been dealt with already (movement flag 8), is hurt by the square it stands on if the terrain has the flag 8 of the first set of tile
// flags, else by the first thing there, from the top, that has it (which is shown by it: the invisible bit goes).
void Game::tileHazard(int actor) {
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0 || _world.objects[k].deleted)
		return;
	const World::Obj &me = _world.objects[k];
	int type = me.type;
	if (type == 0x1A7 || type == 0x19E || type == 0x19F || type == 0x19C)
		return;
	int cls = MovementClasses::classOf(type);
	if (cls >= 0 && (MovementClasses::flags(cls) & 0x100))
		return;
	if (a.movementFlags[actor] & 8 || me.z != z)
		return;
	const int mask = z == 0 ? 0x3FF : 0xFF;
	const int ox = (x - 16) & 0x3F8, oy = (y - 16) & 0x3F8;
	const int ax = me.x & 0x3FF, ay = me.y & 0x3FF;
	if (((ax - ox) & mask) >= 0x28 || ((ay - oy) & mask) >= 0x28)
		return;
	int terrain = _world.map.tile(z, ax & mask, ay & mask) & 0xFF;
	if (_world.flags.flags1[terrain & (TileFlags::TILES - 1)] & 8) {
		applyTileDamage(actor, terrain);
		return;
	}
	std::vector<int> here;
	_world.objectsAt(ax, ay, z, here);
	for (size_t n = here.size(); n-- > 0;) { // (from the top)
		int i = here[n];
		if (i == k || _world.objects[i].deleted)
			continue;
		int tile = _world.baseTile.firstTile[_world.objects[i].type] + _world.objects[i].frame;
		if (_world.flags.flags1[tile & (TileFlags::TILES - 1)] & 8) {
			_world.objects[i].status &= 0xFD;
			applyTileDamage(actor, tile);
			return;
		}
	}
}

// apply_tile_damage (sub_12CD2, 12CD2-12F8F): what the tile does to the actor. Swamps (2-5) and the poison field (1165) poison one who does not wear swamp boots (0x1C), is not protected
// (status 1) and is not of a class that is proof against poison (class flag 4); fire, lava and the like (220-223, 890, 1124, 1125, 1130, 1131, 1164, 1193; the class flag 8 is proof
// against them) take 1-8 hit points, 1-30 for 1164, twice for the class flag 0x10; 562, 731 and 1458-1463 (not for a 0x16E) 1-8 and 732 and 1010 1-30 from one not protected; a web (564)
// holds one who is not protected when his strength is less than a roll of 1-30, unless it is a spider (0x169); the sleep field (1167) puts to sleep one who is not protected, not of a
// class with the flag 1 and not asleep already.
void Game::applyTileDamage(int actor, int tile) {
	ObjList &a = _world.actors;
	a.movementFlags[actor] |= 8;
	if (a.status[actor] & 0x10)
		return;
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	int type = _world.objects[k].type;
	int cls = MovementClasses::classOf(type);
	const int cflags = cls >= 0 ? MovementClasses::flags(cls) : 0;
	const bool protectedActor = a.status[actor] & 1;
	auto roll = [&](int lo, int hi) { return lo + (int)(_rng.next() % (unsigned)(hi - lo + 1)); };
	switch (tile) {
	case 2:
	case 3:
	case 4:
	case 5:
	case 1165: {
		if (tile != 1165) {
			std::vector<int> held;
			_world.inventory(actor, held, false);
			for (int i : held)
				if (_world.objects[i].type == 0x1C && _world.objects[i].location() == ObjRecord::READIED)
					return; // swamp boots
		}
		if (protectedActor || (cflags & 4) || (a.status[actor] & 8))
			return;
		message(_combat.nameOf(actor) + " poisoned!\n");
		_combat.wakeSleeper(actor);
		a.status[actor] |= 8;
		break;
	}
	case 220:
	case 221:
	case 222:
	case 223:
	case 890:
	case 1124:
	case 1125:
	case 1130:
	case 1131:
	case 1164:
	case 1193: {
		if (protectedActor || (cflags & 8))
			return;
		int dmg = tile == 1164 ? roll(1, 30) : roll(1, 8);
		if (cflags & 0x10)
			dmg *= 2;
		_combat.applyDamage(actor, actor, dmg);
		break;
	}
	case 1458:
	case 1459:
	case 1460:
	case 1461:
	case 1462:
	case 1463:
		if (type == 0x16E)
			return;
		// fall through
	case 562:
	case 731:
		if (!protectedActor)
			_combat.applyDamage(actor, actor, roll(1, 8));
		break;
	case 732:
	case 1010:
		if (!protectedActor)
			_combat.applyDamage(actor, actor, roll(1, 30));
		break;
	case 564: // a web
		if (protectedActor || _combat.adjustedStrength(actor) >= roll(1, 30) || type == 0x169)
			return;
		a.status[actor] |= 2;
		message(_combat.nameOf(actor) + " is stuck in a web!\n");
		break;
	case 1167: // the sleep field
		if (protectedActor || (cflags & 1) || (a.status[actor] & 4))
			return;
		_combat.fallAsleep(actor);
		break;
	default:
		break;
	}
}

// A ship (0x19C) is three objects in a line: bow, middle and stern. The high nibble of the tile flags1 of each part says which neighbours it is linked to (0x80 north, 0x40 east, 0x20
// south, 0x10 west; the middle has two, an end one); the frames are mid - 8 (bow), mid (9, 11, 13 or 15 for north, east, south and west) and mid + 8 (stern). Returns the middle part
// of the ship a part belongs to and the bow and stern (-1 when not found).
bool Game::shipParts(int part, int &mid, int &bow, int &stern) {
	static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
	mid = part;
	bow = stern = -1;
	World::Obj p = _world.objects[part];
	if (p.type != 0x19C)
		return false;
	auto links = [&](const World::Obj &o) {
		return _world.flags.flags1[(_world.baseTile.firstTile[o.type] + o.frame) & (TileFlags::TILES - 1)] & 0xF0;
	};
	auto partAt = [&](int px, int py) {
		std::vector<int> here;
		_world.objectsAt(px, py, z, here);
		for (int i : here)
			if (_world.objects[i].type == 0x19C && _world.objects[i].actor < 0)
				return i;
		return -1;
	};
	int mask = z == 0 ? 0x3FF : 0xFF;
	int f = links(p);
	if (f == 0x80 || f == 0x40 || f == 0x20 || f == 0x10) { // an end: the middle lies the way it is linked
		int d = f == 0x80 ? 0 : f == 0x40 ? 1 : f == 0x20 ? 2 : 3;
		int m = partAt((p.x + DX[d]) & mask, (p.y + DY[d]) & mask);
		if (m < 0)
			return false;
		mid = m;
	}
	const World::Obj &m = _world.objects[mid];
	for (int d = 0; d < 4; ++d) {
		int i = partAt((m.x + DX[d]) & mask, (m.y + DY[d]) & mask);
		if (i < 0)
			continue;
		if (_world.objects[i].frame == m.frame - 8)
			bow = i;
		else if (_world.objects[i].frame == m.frame + 8)
			stern = i;
	}
	return bow >= 0 && stern >= 0;
}

// sub_274B5: the vehicle the party leaves is made as a thing on the party's square (a ship, a balloon; a skiff or raft that is to be stowed is not)
int Game::dropVehicle(int type, int frame, int quality, int quantity) {
	World::Obj boat;
	boat.status = 0;
	boat.x = _world.objects[_leaderObject].x;
	boat.y = _world.objects[_leaderObject].y;
	boat.z = _world.objects[_leaderObject].z;
	boat.type = (uint16_t)type;
	boat.frame = (uint8_t)frame;
	boat.quantity = (uint8_t)quantity;
	boat.quality = (uint8_t)quality;
	boat.actor = -1;
	boat.parent = -1;
	_world.objects.push_back(boat);
	_world.addToMap((int)_world.objects.size() - 1);
	return (int)_world.objects.size() - 1;
}

// use_vehicle (34919) with cmd_use's refusal sub_35785 before it: using the vehicle the party is aboard (its own square) leaves it, where there is land at its side (shore_is_enterable:
// the two sides of a ship, all eight squares round another vehicle); the party stays on its square and the vehicle is left there (a balloon becomes the deflated 0x1A4). Away from land a
// ship with a skiff or raft stowed in it launches that and the party boards it; otherwise "Only next to land.". Using another vehicle boards it (board_vehicle): while aboard only a ship from a skiff
// (the skiff is stowed in the ship), "Not while aboard ship!" for the rest; a ship needs its deed and the middle part must be within a square. No "Boarded." or "Disembarked." is said.
bool Game::useVehicle(int tx, int ty) {
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	World::Obj &me = _world.objects[_leaderObject];
	bool own = _aboard && tx == x && ty == y;
	int pick = -1;
	if (!own) {
		std::vector<int> here;
		_world.objectsAt(tx, ty, z, here);
		for (int i : here) {
			const World::Obj &v = _world.objects[i];
			if (v.actor < 0 && (v.type == 414 || v.type == 415 || v.type == 412 || v.type == 423)) {
				pick = i;
				break;
			}
		}
		if (pick < 0)
			return false;
	}
	int mid = pick, bow = -1, stern = -1;
	if (!own && _world.objects[pick].type == 0x19C) {
		if (!shipParts(pick, mid, bow, stern)) {
			message("\nNot usable\n");
			return true;
		}
	}
	message(Describe::object(_world, own ? me : _world.objects[mid]) + "\n");
	if (!own && _aboard && !(me.type == 0x19E && _world.objects[mid].type == 0x19C)) { // sub_35785
		message("\nNot while aboard ship!\n");
		return true;
	}
	if (_solo >= 0) {
		message("Not in solo mode!\n");
		return true;
	}
	if (own) {
		auto enter = [&](int sx, int sy) { // can_actor_enter for the leader on foot
			int vehicleType = me.type, vehicleFrame = me.frame;
			me.type = (uint16_t)_footType;
			me.frame = (uint8_t)_footFrame;
			MoveRules rules;
			int mask = z == 0 ? 0x3FF : 0xFF;
			bool ok = _movement.check(sx & mask, sy & mask, z, _leaderObject, rules).passable;
			me.type = (uint16_t)vehicleType;
			me.frame = (uint8_t)vehicleFrame;
			return ok;
		};
		bool land = false;
		if (me.type == 0x19C) {
			int di = me.frame & 2;
			land = enter(x + DX[(di + 2) & 7], y + DY[(di + 2) & 7]) || enter(x + DX[(di + 6) & 7], y + DY[(di + 6) & 7]);
		} else {
			for (int k = 0; k < 8 && !land; ++k)
				land = enter(x + DX[k], y + DY[k]);
		}
		const ObjList &a = _world.actors;
		if (land) {
			int type = me.type;
			int made = dropVehicle(type, me.frame, type == 0x19C ? _shipQuality : 0, type == 0x19C ? _shipQuantity : 1);
			if (type == 0x1A7) { // the balloon is spent
				_world.objects[made].type = 0x1A4;
				_world.objects[made].frame = 0;
			}
			me.type = (uint16_t)_footType;
			me.frame = (uint8_t)_footFrame;
			me.quality = 0;
			me.quantity = 1;
			_aboard = false;
			_shipBow = _shipStern = -1;
			for (int i = 0; i < a.partySize; ++i) {
				int k = _world.actorObject(a.partyRoster[i]);
				if (k >= 0) {
					_world.objects[k].status &= ~0x02;
					_world.moveObject(k, x, y, z);
				}
			}
			chooseMusic();
			return true;
		}
		size_t found = _stowed.size();
		for (size_t i = 0; i < _stowed.size() && found == _stowed.size(); ++i)
			if (_stowed[i].first == 0x19E)
				found = i;
		if (me.type == 0x19C && found != _stowed.size()) { // the skiff is launched and boarded (sub_274B5 with 0)
			for (size_t i = 0; i < _stowed.size(); ++i) {
				if (_stowed[i].first == 0x19E || _stowed[i].first == 0x19F) {
					found = i;
					break;
				}
			}
			dropVehicle(0x19C, me.frame, _shipQuality, _shipQuantity);
			me.type = (uint16_t)_stowed[found].first;
			me.quality = 0;
			me.quantity = 1;
			me.frame = (uint8_t)_stowed[found].second;
			_stowed.erase(_stowed.begin() + (long)found);
			_shipBow = _shipStern = -1;
			chooseMusic();
			return true;
		}
		message("\nOnly next to land.\n");
		return true;
	}
	const World::Obj &b = _world.objects[mid];
	if ((b.type == 0x19C || b.type == 0x19E) && b.quality != 0) {
		bool deed = false;
		for (int m = 0; m < _world.actors.partySize && !deed; ++m) {
			std::vector<int> inv;
			_world.inventory(_world.actors.partyRoster[m], inv, true);
			for (int k : inv)
				deed |= _world.objects[k].type == 0x95 && _world.objects[k].quality == b.quality;
		}
		if (!deed) {
			message("\nA deed is required.\n");
			return true;
		}
	}
	if (std::abs(x - (int)b.x) > 1 || std::abs(y - (int)b.y) > 1) {
		message("\nOut of range!\n");
		return true;
	}
	if (_aboard) { // board_vehicle leaves the vehicle first: a skiff or raft goes into the new one
		_stowed.push_back(std::make_pair((int)me.type, (int)me.frame));
		me.type = (uint16_t)_footType;
		me.frame = (uint8_t)_footFrame;
		_aboard = false;
	}
	if (_combatMode) { // sub_2B1AC: the fight is over (the members follow again, the dead ones stay)
		_combatMode = false;
		ObjList &al = _world.actors;
		for (int m = 1; m < al.partySize; ++m) {
			int actor = al.partyRoster[m];
			int k = _world.actorObject(actor);
			if (al.status[actor] & 0x10)
				al.worktype[actor] = 0;
			else if (!(k >= 0 && (_world.objects[k].status & 0x04)))
				al.worktype[actor] = 1;
		}
	}
	_footType = me.type;
	_footFrame = me.frame;
	me.type = b.type;
	me.frame = b.frame;
	me.quality = b.quality;
	me.quantity = b.quantity;
	_shipQuality = b.quality;
	_shipQuantity = b.quantity;
	_shipBow = bow;
	_shipStern = stern;
	int vx = b.x, vy = b.y;
	_world.deleteObject(mid);
	_aboard = true;
	chooseMusic();
	const ObjList &a = _world.actors;
	for (int m = 1; m < a.partySize; ++m) {
		int k = _world.actorObject(a.partyRoster[m]);
		if (k >= 0)
			_world.objects[k].status |= 0x02; // aboard, out of sight
	}
	_world.moveObject(_leaderObject, vx, vy, z);
	x = vx;
	y = vy;
	return true;
}

// Skiffs (414), rafts (415), ships (412) and balloons (423): using one boards it, with the whole party aboard; using the shore from aboard puts the party ashore.
// A ship needs its deed (a deed, type 0x95, whose quality is the ship's) if it has a number, and is sailed as its middle part with the bow and stern following it
// (use_boat 34919, sub_2722E, sub_274B5 are Ultima VI's useVehicle above; this is what Martian Dreams and Savage Empire still use).
// APPROX(30): not the original's exact behaviour, see docs/approximations.md
bool Game::boardOrLeave(int tx, int ty) {
	if (_world.game == GameId::Ultima6)
		return useVehicle(tx, ty);
	if (_world.game == GameId::MartianDreams)
		return false; // (Martian Dreams has no vessels to board: 0x1A7 is a porthole there; its barges are driven from a lever)
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	World::Obj &me = _world.objects[_leaderObject];
	if (_aboard) {
		int vehicleType = me.type, vehicleFrame = me.frame;
		me.type = (uint16_t)_footType;
		me.frame = (uint8_t)_footFrame;
		MoveRules rules;
		bool ok = _movement.check(tx, ty, z, _leaderObject, rules).passable;
		me.type = (uint16_t)vehicleType;
		me.frame = (uint8_t)vehicleFrame;
		if (!ok) {
			if (vehicleType == 0x19C) {
				message("\nOnly next to land.\n");
				return true;
			}
			return false;
		}
		me.type = (uint16_t)_footType;
		me.frame = (uint8_t)_footFrame;
		// the vehicle stays where it was; the party steps ashore
		World::Obj boat;
		boat.status = 0;
		boat.x = me.x;
		boat.y = me.y;
		boat.z = me.z;
		boat.type = (uint16_t)vehicleType;
		boat.frame = (uint8_t)vehicleFrame;
		boat.quantity = (uint8_t)(vehicleType == 0x19C ? _shipQuantity : 1);
		boat.quality = (uint8_t)(vehicleType == 0x19C ? _shipQuality : 0);
		boat.actor = -1;
		boat.parent = -1;
		_world.objects.push_back(boat);
		_world.addToMap((int)_world.objects.size() - 1);
		_aboard = false;
		_shipBow = _shipStern = -1;
		chooseMusic();
		const ObjList &a = _world.actors;
		for (int i = 0; i < a.partySize; ++i) {
			int k = _world.actorObject(a.partyRoster[i]);
			if (k >= 0) {
				_world.objects[k].status &= ~0x02;
				_world.moveObject(k, tx, ty, z);
			}
		}
		x = tx;
		y = ty;
		message("\nDisembarked.\n");
		return true;
	}
	for (int i : here) {
		World::Obj &v = _world.objects[i];
		if (v.actor >= 0 || (v.type != 414 && v.type != 415 && v.type != 412 && v.type != 423))
			continue;
		if (_solo >= 0) { // use_boat 34990
			message("Not in solo mode!\n");
			return true;
		}
		int boardAt = i, bow = -1, stern = -1;
		if (v.type == 0x19C) {
			int mid;
			if (!shipParts(i, mid, bow, stern)) {
				message("\nNot usable\n");
				return true;
			}
			boardAt = mid;
		}
		const World::Obj &b = _world.objects[boardAt];
		if ((b.type == 0x19C || b.type == 0x19E) && b.quality != 0) {
			bool deed = false;
			for (int m = 0; m < _world.actors.partySize && !deed; ++m) {
				std::vector<int> inv;
				_world.inventory(_world.actors.partyRoster[m], inv, true);
				for (int k : inv)
					deed |= _world.objects[k].type == 0x95 && _world.objects[k].quality == b.quality;
			}
			if (!deed) {
				message("\nA deed is required.\n");
				return true;
			}
		}
		_footType = me.type;
		_footFrame = me.frame;
		me.type = b.type;
		me.frame = b.frame;
		_shipQuality = b.quality;
		_shipQuantity = b.quantity;
		_shipBow = bow;
		_shipStern = stern;
		int vx = b.x, vy = b.y;
		_world.deleteObject(boardAt);
		_aboard = true;
		chooseMusic();
		const ObjList &a = _world.actors;
		for (int m = 1; m < a.partySize; ++m) {
			int k = _world.actorObject(a.partyRoster[m]);
			if (k >= 0)
				_world.objects[k].status |= 0x02; // aboard, out of sight
		}
		_world.moveObject(_leaderObject, vx, vy, z);
		x = vx;
		y = vy;
		message("\nBoarded.\n");
		return true;
	}
	return false;
}

// sub_263D4 for a ship under way: the heading (0 north, 1 east, 2 south, 3 west) after a step in a direction 0-7; a diagonal step keeps the heading if it lies on either side of
// the diagonal and turns the ship about otherwise
int Game::shipHeading(int dir) const {
	int heading = (_world.objects[_leaderObject].frame - 9) / 2 & 3;
	if (!(dir & 1))
		return dir >> 1;
	int q = dir >> 1;
	return ((q - heading + 1) & 3) <= 1 ? heading : (heading + 2) & 3;
}

// The bow and stern squares of a ship whose middle is at (mx, my) heading h
void Game::shipEnds(int mx, int my, int h, int &bx, int &by, int &sx, int &sy) const {
	static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
	int mask = z == 0 ? 0x3FF : 0xFF;
	bx = (mx + DX[h]) & mask;
	by = (my + DY[h]) & mask;
	sx = (mx - DX[h]) & mask;
	sy = (my - DY[h]) & mask;
}

// the bow and stern follow the middle, and are turned with it
void Game::moveShipParts(int h) {
	int bx, by, sx, sy;
	shipEnds(x, y, h, bx, by, sx, sy);
	_world.objects[_leaderObject].frame = (uint8_t)(9 + 2 * h);
	if (_shipBow >= 0) {
		_world.moveObject(_shipBow, bx, by, z);
		_world.objects[_shipBow].frame = (uint8_t)(1 + 2 * h);
	}
	if (_shipStern >= 0) {
		_world.moveObject(_shipStern, sx, sy, z);
		_world.objects[_shipStern].frame = (uint8_t)(17 + 2 * h);
	}
}

// cmd_cast 25A56-25CE7 with the keys of sub_16399: the page of the spellbook is on the panel; north and south move the marker, east and west turn the page, Enter casts the spell the
// marker is at, or, after typing the letters of its words (up to four, each shown as its syllable), the spell they stand for; Space and Escape give up. Spells that need a target then ask
// for one with the cursor.
// APPROX(23): the keys are the keyboard's own, the original is played with the mouse; the effects of the spells are approximated (APPROX 24)
void Game::castKey(int key) {
	int caster = _world.actors.partyRoster[_member];
	if (key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT || key == KEY_RIGHT) {
		_magic.viewDirection(_book, caster, key == KEY_UP ? 0 : key == KEY_RIGHT ? 2 : key == KEY_DOWN ? 4 : 6);
		return;
	}
	if (key == KEY_BACKSPACE || key == 127) {
		if (_castTyped > 0) {
			--_castTyped;
			message(std::string(Magic::syllable(_castWord[_castTyped]).size() + 1, '\b'));
		}
		return;
	}
	if (key != KEY_ENTER && key != KEY_ESC && key != ' ') {
		int letter = std::toupper(key) - 'A';
		if (key < 128 && letter >= 0 && letter < 26 && _castTyped < 4) {
			_castWord[_castTyped++] = letter;
			message(Magic::syllable(letter) + " ");
		}
		return;
	}
	_pending = 0;
	int spellIndex = -1;
	if (key == KEY_ENTER) {
		if (_castTyped) { // sub_15F18: the spell whose letters these are, among the spells of the books
			_castLetters = 0;
			for (int i = 0; i < _castTyped; ++i)
				_castLetters |= 1u << _castWord[i];
			spellIndex = _magic.spellOfLetters(_book, _castLetters);
			if (spellIndex < 0)
				message("\nThat spell is not in thy spellbook!\n");
			message("\n");
		} else {
			spellIndex = _world.objects[_book.book[0] >= 0 ? _book.book[0] : _book.book[1]].quality;
		}
		if (spellIndex >= 0) {
			_magic.chooseSpell(_book, spellIndex);
			_magic.buildView(_book);
			_magic.layoutView(_book, caster);
			if (Magic::viewRow(_book, spellIndex) < 0)
				spellIndex = -1;
		}
	}
	const Magic::SpellInfo *spell = spellIndex >= 0 ? Magic::byIndex(spellIndex) : nullptr;
	bool typed = _castTyped > 0;
	_castTyped = 0;
	if (_enchantStaff >= 0) { // spell_enchant 249A7-24A59: the spell's words are shown and a charge of it (0x150, the quality being the spell) is put in the staff
		int staff = _enchantStaff;
		_enchantStaff = -1;
		if (!spell) {
			message("none\n");
		} else {
			message(Magic::words(*spell));
			World::Obj charge;
			charge.status = ObjRecord::IN_CONTAINER;
			charge.x = charge.y = 0;
			charge.z = 0;
			charge.type = 0x150;
			charge.frame = 0;
			charge.quantity = 1;
			charge.quality = (uint8_t)spell->index();
			charge.actor = -1;
			charge.parent = staff;
			_world.objects.push_back(charge);
		}
		message("\n");
		prompt();
		return;
	}
	if (!spell) {
		message("nothing\n");
		prompt();
		return;
	}
	// the spell and its words are printed first (only its name if the words were typed), then the level, magic points and reagents are checked, then they are paid (before the target is
	// chosen), then the effect asks for its target
	message(typed ? std::string("(") + spell->name + ")" : _magic.announce(*spell));
	if (!_magic.checkCost(caster, *spell)) {
		message("\n");
		prompt();
		return;
	}
	_magic.pay(caster, *spell);
	castSpell(spell, caster);
}

// cast_spell_effect: a spell that needs no target works at once, the others ask for one with the cursor
void Game::castSpell(const Magic::SpellInfo *spell, int caster, bool promptAfter) {
	_spell = spell;
	if (spell->select == Magic::SEL_NONE) {
		if (!spellSpecial(*spell, caster, x, y, caster))
			_magic.cast(caster, *spell, caster);
		_world.spendMoves(caster, spell->circle * 3 + 10); // cmd_cast: sub_26CC4(caster, circle * 3 + 10)
		if (promptAfter && _pending != 'W' && !_eye)
			prompt();
		return;
	}
	bool onObject = spell->select == Magic::SEL_OBJ || spell->select == Magic::SEL_OBJ_PROJ;
	bool onPlace = spell->select == Magic::SEL_LOCATION || spell->select == Magic::SEL_LOCATION_PROJ;
	message(std::string("\n") + (onObject ? "On what: " : onPlace ? "Location: " : "On whom: "));
	_pending = 'c';
	_cursor = true;
	_cx = _cy = 5;
}

void Game::castAt(int tx, int ty) {
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int target = -1;
	for (int i : here)
		if (_world.objects[i].actor >= 0)
			target = _world.objects[i].actor;
	int caster = _world.actors.partyRoster[_member];
	message("\n");
	// sub_223BC ends with the result of the effect: "Success" (0), "Failed" (1) or "No effect" (2); the spells that fly as a ball of fire or lightning (34, 68, 96) say nothing
	_spellQuiet = false;
	bool done = spellSpecial(*_spell, caster, tx, ty, target);
	if (!done)
		done = _magic.cast(caster, *_spell, target);
	int idx = _spell->index();
	if (done && !_spellQuiet && idx != 34 && idx != 68 && idx != 96 && idx != 18 && idx != 17 && idx != 20 && idx != 5 && idx != 50 && idx != 49 && idx != 119 && idx != 0 && idx != 53 && idx != 121 && idx != 100 && idx != 39 && idx != 105 && idx != 83 && idx != 87 && idx != 98 && idx != 113 && idx != 37 && idx != 38 && idx != 54 && idx != 65 && idx != 85 && idx != 102 && idx != 103 && idx != 115 && idx != 116 && idx != 51 && idx != 55 && idx != 56 && idx != 64 && idx != 84 && idx != 66 && idx != 89)
		message("\nSuccess\n");
	sfx(done ? 0xE : 0xD); // sub_223BC: the chime for a spell that worked, the buzz for one that did not
	_world.spendMoves(caster, _spell->circle * 3 + 10);
	_spell = nullptr;
	if (!_pending && _stealing < 0)
		prompt();
}

// Get: take the top object of a square that can be carried.
// APPROX(26): not the original's exact behaviour, see docs/approximations.md
void Game::getAt(int tx, int ty) {
	if (_world.game == GameId::SavageEmpire) { // sub_2FBBA
		seGetAt(tx, ty);
		return;
	}
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	// cmd_get: the top object of the square (anything but an actor); "nothing" if there is none
	int pick = -1;
	for (size_t i = here.size(); i-- > 0;) {
		const World::Obj &o = _world.objects[here[i]];
		if (o.actor >= 0 || o.invisible())
			continue;
		pick = here[i];
		break;
	}
	if (pick < 0) {
		message("nothing\n");
		prompt();
		return;
	}
	World::Obj &o = _world.objects[pick];
	int actor = _world.actors.partyRoster[_member];
	message(Describe::object(_world, o));
	if (_world.game == GameId::Ultima6)
		message("\n"); // (cmd_get ends the name's line; what follows starts with its own line end: "Get-a carpet", a blank line, "Not possible")
	int tile = _world.baseTile.firstTile[o.type] + o.frame;
	int w = _world.weightOf(pick) + _world.contentsWeight(pick);
	bool reduced = o.type == 0x58 || (o.type >= 0x41 && o.type <= 0x48);
	if (_world.flags.flags1[tile & (TileFlags::TILES - 1)] & 0x08) {
		message("\nNot possible");
	} else if ((w == 0 && !reduced) || w >= 10000 || o.type == 0x19B) {
		message("\nNot possible\n");
	} else if (_world.actors.strength[actor] * 20 < w + _world.carriedWeight(actor)) {
		message("\nThe total is too heavy.\n");
	} else {
		if (_world.game == GameId::MartianDreams && (o.type == 0x13A || o.type == 0xCE) && !(o.quality & 1)) {
			// sub_163AE 166C0-16A00: a panel (0x13A) or a 0xCE can only be taken when it is loose (quality bit 1)
			message("Won't budge !\n");
			prompt();
			return;
		}
		if (_world.game == GameId::MartianDreams && (o.type == 0x1C0 || o.type == 0x1C1) && actor != 6) {
			// MD's get (sub_163AE 16720-167F5): radium is hot; taken without tongs (0x88) in either hand it burns the one who takes it
			bool tongs = false;
			std::vector<int> held;
			_world.inventory(actor, held, false);
			for (int i : held)
				tongs |= _world.objects[i].type == 0x88 && _world.objects[i].location() == ObjRecord::READIED;
			if (!tongs) {
				_world.actors.status[actor] |= 0x08;
				message("\nOUCH. It is very hot.\n");
			}
		}
		int qty = _world.quantityOf(o);
		int type = o.type, quality = o.quality, frame = o.frame;
		bool litTorch = type == 0x5A && frame == 1;
		// sub_2F7E3: a thing is free to take when it and what it holds carry the "free" bit of the status (0x01)
		bool free = (o.status & 0x01) != 0;
		for (const World::Obj &c : _world.objects)
			if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == pick && !(c.status & 0x01))
				free = false;
		World::Obj taken = o;
		_world.spendMoves(actor, 3); // cmd_get: sub_26CC4(actor, 3)
		_world.deleteObject(pick);
		if (litTorch) {
			// a lit torch goes straight into a hand
			taken.deleted = false;
			taken.status = (uint8_t)((taken.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
			taken.parent = actor;
			_world.objects.push_back(taken);
		} else {
			_world.addToInventory(actor, type, quality, qty);
			// what a thing turns into once it is picked up (cmd_get 3128E-3135C)
			if (type == 0x7A || type == 0x91 || type == 0x1A7) {
				std::vector<int> inv;
				_world.inventory(actor, inv, false);
				for (int i : inv)
					if (_world.objects[i].type == type) {
						_world.objects[i].frame = 0;
						if (type == 0x1A7)
							_world.objects[i].type = 0x1A4;
					}
			}
		}
		// cmd_get 3138F-3140F: taking what belongs to someone on the surface costs a point of karma; the first person who is on no side, awake, and can see it (within four squares) cries
		// "Stop Thief!!!" and the town is alerted (sub_2CAFE), else it is "Stealing!!!"
		if (!free && z == 0) {
			ObjList &al = _world.actors;
			if (al.globals.size() > 8)
				al.globals[8] = (uint8_t)(al.globals[8] > 1 ? al.globals[8] - 1 : 0);
			sfx(0xD); // cmd_get 313A8
			bool seen = false;
			for (int i = 1; i < 0xE0 && !seen; ++i) {
				int k = _world.actorObject(i);
				if (k < 0 || _world.objects[k].deleted || (al.status[i] & 0x60) || (al.status[i] & 0x04))
					continue;
				if (std::abs((int)_world.objects[k].x - x) <= 4 && std::abs((int)_world.objects[k].y - y) <= 4 && _world.objects[k].z == z) {
					message("\n\"Stop Thief!!!\"\n");
					_combat.alertTownspeople();
					seen = true;
				}
			}
			if (!seen)
				message("\nStealing!!!\n");
		}
	}
	prompt();
}

// Takes the whole party to a position on another level (ladders and stairs).
void Game::changeLevel(int nx, int ny, int nz) {
	const ObjList &a = _world.actors;
	for (int i = 0; i < a.partySize; ++i) {
		int k = _world.actorObject(a.partyRoster[i]);
		if (k >= 0)
			_world.moveObject(k, nx, ny, nz);
	}
	x = nx;
	y = ny;
	z = nz;
	{ // arrive_party (185BE; place_party_at of Savage Empire, sub_25B56 of Martian Dreams): the followers take their places (followers_take_places five times, mode 1) and every member has its moves again
		for (int pass = 0; pass < 5; ++pass)
			followLeader(1);
		ObjList &al = _world.actors;
		for (int i = 0; i < al.partySize; ++i)
			al.moves[al.partyRoster[i]] = al.dexterity[al.partyRoster[i]];
	}
	placeGates();
	chooseMusic();
	_creatures.arrived(x, y, z, gameClock.hour);
}

// Use: what the objects of a square do when used (the doors and ladders of the Use table; the rest answers "Not usable").
// APPROX(30): not the original's exact behaviour, see docs/approximations.md
// use_horse / rear_horse (GAME.EXE 34B..): using a horse mounts it (the leader becomes a horse with rider, type 0x1AF, and the horse is gone);
// using yourself while mounted dismounts onto a free square next to you (a new horse appears) or says "No room!".
bool Game::useHorse(int tx, int ty) {
	World::Obj &me = _world.objects[_leaderObject];
	if (me.type == 0x1AF && tx == x && ty == y) {
		{ // the rear piece (a 0x1AF behind the rider) goes: "Rear horse???" when it is not there
			static const int RDX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, RDY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
			int d = me.frame & 6, bm = z == 0 ? 0x3FF : 0xFF, rear = -1;
			std::vector<int> behind;
			_world.objectsAt((x - RDX[d]) & bm, (y - RDY[d]) & bm, z, behind);
			for (int b : behind)
				if (_world.objects[b].type == 0x1AF && _world.objects[b].actor < 0) {
					rear = b;
					break;
				}
			if (rear >= 0)
				_world.deleteObject(rear);
			else
				message("\nRear horse???\n");
		}
		// rear_horse (34CAE): the rider is himself again, facing the way he did, and a horse is put on the first square of the nine around that can be entered (x the outer
		// loop, y the inner, the middle one left out); the dismounting is done even if there is no room, and the horse is then lost
		ObjList &a = _world.actors;
		int type = a.baseObjFrame[1] & 0x3FF ? a.baseObjFrame[1] & 0x3FF : 0x19A;
		me.type = (uint16_t)type;
		bool person = (type >= 0x178 && type <= 0x183) || type == 0x199 || type == 0x19A;
		me.frame = (uint8_t)(person ? (a.movementFlags[1] & 7) * 2 + 1 : 0);
		MoveRules rules;
		int mask = z == 0 ? 0x3FF : 0xFF;
		for (int ox = 0; ox < 3; ++ox)
			for (int oy = 0; oy < 3; ++oy) {
				if (ox == 1 && oy == 1)
					continue;
				int nx = (x + ox - 1) & mask, ny = (y + oy - 1) & mask;
				if (!_movement.check(nx, ny, z, _leaderObject, rules).passable)
					continue;
				if (_creatures.spawn(0x1AE, 0x0C, nx, ny, z, true) >= 0)
					return true;
			}
		message("\nNo room!\n");
		return true;
	}
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	for (int i : here) {
		World::Obj &o = _world.objects[i];
		if (o.type != 0x1AE || o.actor < 0)
			continue;
		if (o.actor == 9) {
			message("\nSherry says: \"Eeek!!! I'm afraid of horses!\"\n");
			return true;
		}
		if (o.actor == 0xA4) {
			message("\nBehLem says: \"Horses are for food!\"\n");
			return true;
		}
		if (me.type == 0x1AF) {
			message("\nYou're already on a horse!\n");
			return true;
		}
		if (o.actor < 0xE0) { // use_horse: only the horses of the eggs (the temporary actors) can be boarded
			message("\nNot boardable!\n");
			return true;
		}
		{
			int horse = o.actor, frame = o.frame, member = _world.actors.partyRoster[_solo >= 0 ? _solo : 0];
			if (member != 1 || _leaderObject < 0)
				return false;
			_world.actors.baseObjFrame[member] = (uint16_t)me.type;
			_world.deleteObject(i); // (the horse becomes a 0x58 first, so consume_one leaves its rear piece alone)
			_world.actors.hp[horse] = 0;
			mountAt(member, tx, ty, frame, true);
			return true;
		}
	}
	return false;
}

// sub_34AC1: the person is put on the square (hx, hy) and becomes a horse with rider (0x1AF) facing `frame`; its rear piece is the thing on top of the square behind it (use_horse: the
// horse's own, which becomes a 0x1AF as it is), or a new one (the script command) of frame + 8 where it may stand
void Game::mountAt(int actor, int hx, int hy, int frame, bool existingRear) {
	static const int RDX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, RDY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	_world.moveObject(k, hx, hy, z);
	_world.objects[k].type = 0x1AF;
	_world.objects[k].frame = (uint8_t)frame;
	x = hx;
	y = hy;
	int d = frame & 6, bm = z == 0 ? 0x3FF : 0xFF;
	int bx = (hx - RDX[d]) & bm, by = (hy - RDY[d]) & bm;
	if (existingRear) {
		std::vector<int> behind;
		_world.objectsAt(bx, by, z, behind);
		for (int b : behind)
			if (_world.objects[b].actor < 0 && _world.objects[b].type == 0x1AE) {
				_world.objects[b].type = 0x1AF;
				break;
			}
		return;
	}
	World::Obj r;
	r.status = 0;
	r.x = (uint16_t)bx;
	r.y = (uint16_t)by;
	r.z = (uint8_t)z;
	r.type = 0x1AF;
	r.frame = (uint8_t)(frame + 8);
	r.quantity = 1;
	r.quality = 0;
	r.actor = -1;
	r.parent = -1;
	_world.objects.push_back(r);
	int made = (int)_world.objects.size() - 1;
	MoveRules rules;
	rules.partyMayShuffle = false;
	if (!_movement.check(bx, by, z, made, rules).passable)
		_world.objects.pop_back();
	else
		_world.addToMap(made);
}

// cmd_rest's conditions (89459..): in the order the original tests them; each yields the text printed after "Rest-".
std::string Game::restCheck() {
	const ObjList &a = _world.actors;
	int mask = z == 0 ? 0x3FF : 0xFF;
	if (_world.game == GameId::Ultima6 && _combatMode)
		return "Not while in Combat!"; // (the first test of cmd_rest, byte_40512)
	if (_leaderObject >= 0 && _world.objects[_leaderObject].type == 0x19C)
		return "Can not be repaired!";
	// sub_39D53: a building (a tile with flag 4 and a high nibble) within 5 squares, or standing on water on foot
	bool built = false;
	for (int dx = -5; dx <= 5 && !built; ++dx)
		for (int dy = -5; dy <= 5 && !built; ++dy) {
			int f = _world.flags.flags1[_world.map.tile(z, (x + dx) & mask, (y + dy) & mask) & (TileFlags::TILES - 1)];
			built = (f & 4) && (f & 0xF0);
		}
	int under = _world.flags.flags1[_world.map.tile(z, x, y) & (TileFlags::TILES - 1)];
	if (built || ((under & 1) && !_aboard))
		return "Only in the wilderness!";
	// sub_39DE0: a creature that attacks the party within the 40 x 40 square
	int left = (x - 16) & 0x3F8, top = (y - 16) & 0x3F8;
	for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
		int k = _world.actorObject(actor);
		if (k < 0 || _world.objects[k].deleted)
			continue;
		int st = a.status[actor] & 0x60;
		const World::Obj &o = _world.objects[k];
		if ((st == 0x20 || st == 0x60) && (((int)o.x - left) & mask) < 0x27 && (((int)o.y - top) & mask) < 0x27 && o.z == z)
			return "Not while foes are near!";
	}
	// sub_39EA6: anyone not in the party within 5 squares (except a horse)
	for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
		int k = _world.actorObject(actor);
		if (k < 0 || _world.objects[k].deleted || (a.status[actor] & 0x80))
			continue;
		const World::Obj &o = _world.objects[k];
		if (std::abs((int)o.x - x) <= 5 && std::abs((int)o.y - y) <= 5 && o.z == z && o.type != 0x1AE)
			return "Not while others are near!";
	}
	// sub_39F44: all the squares around must be enterable
	if (_solo >= 0)
		return "Not in solo mode!"; // cmd_rest 3A29C
	MoveRules rules;
	for (int dx = -1; dx <= 1; ++dx)
		for (int dy = -1; dy <= 1; ++dy)
			if (!_movement.check(x + dx, y + dy, z, _leaderObject, rules).passable)
				return "Not enough room!";
	if (_world.objects[_leaderObject].type == 0x1AF)
		return "Dismount first!";
	return "";
}

// Rest: "How many hours? " takes a single digit 1-9 (anything else prints "0" and gives up); with a party "Who will guard? " asks for a member
// (a digit) or none.
// sub_39CB5: one of the foods in the hands of an actor (the 14 types of ds:2CCE) is eaten
static bool eatsOne(World &w, int actor) {
	static const int FOODS[14] = {0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x87, 0x5F, 0xB8, 0x60, 0x109, 0xB4, 0xD1, 0xD2};
	std::vector<int> inv;
	w.inventory(actor, inv, false);
	for (int i : inv) {
		for (int f : FOODS)
			if (w.objects[i].type == f) {
				if (w.quantityOf(w.objects[i]) > 1 && w.isStackable(f))
					w.setQuantity(w.objects[i], w.quantityOf(w.objects[i]) - 1);
				else
					w.deleteObject(i);
				return true;
			}
	}
	return false;
}

// sub_39D14: a member eats from his own food or, failing that, from any other member's
bool Game::eatFood(int member) {
	ObjList &a = _world.actors;
	if (eatsOne(_world, a.partyRoster[member]))
		return true;
	for (int m = 0; m < a.partySize; ++m)
		if (eatsOne(_world, a.partyRoster[m]))
			return true;
	return false;
}

// sub_3A0E7: a night's rest mends half of what a member is short of in hit points and a number from 0 to that besides (at least two when one is lacking), and fills his magic points
void Game::restHeal(int member, bool say) {
	ObjList &a = _world.actors;
	int actor = a.partyRoster[member];
	int most = ActorStats::maxHealth(_world, actor), missing = most - a.hp[actor];
	if (missing != 0) {
		if (missing == 1)
			missing = 2;
		int heal = (int)(_rng.next() % (missing / 2 + 1)) + missing / 2;
		a.hp[actor] = (uint8_t)(most > a.hp[actor] + heal ? a.hp[actor] + heal : most);
		if (say)
			message(std::string((const char *)a.partyNames[member]) + " has healed.\n");
	}
	if (_world.game == GameId::Ultima6) // (the spin-offs keep the combat mode there)
		a.unknown13f1[actor] = (uint8_t)ActorStats::maxMagic(_world, actor);
}

// cmd_rest 3A42C-3A8AF, after the hours and the guard have been chosen (`guard` is an actor, or 0x100 for none): a campfire (0xFD) is lit where the party stands and the members gather
// round it (up to 20 rounds of steps to the eight places around the fire); "Mealtime!": the first of the human figures (0x182) takes up a lute and "plays a tune", then each member eats
// ("<name> has food." or "has no food."); all but the guard lie down (the figure of a body, sub_2B5A4); six times an hour the guard walks about for ten minutes and, one time in 64 on the
// rounds whose number has neither bit 0 nor bit 2 set, a band of beasts may attack from the edge of the view: with a guard "You hear something!" wakes the party, without one it is
// attacked asleep. After four hours or more, and not within twelve hours of an earlier rest, the party is healed (members "has healed.").
// APPROX(31): the pictures between the steps (the campfire's flames, the animation ticks) and the sounds are left out
void Game::restCamp(int guard) {
	static const int FX[8] = {0, 0, 1, -1, 1, -1, 1, -1}, FY[8] = {-1, 1, 0, 0, -1, 1, 1, -1}, FACE[8] = {4, 0, 6, 2, 4, 0, 6, 2};
	ObjList &a = _world.actors;
	int fx = x, fy = y;
	// the campfire
	World::Obj fire;
	fire.status = 0x20;
	fire.x = (uint16_t)fx;
	fire.y = (uint16_t)fy;
	fire.z = (uint8_t)z;
	fire.type = 0xFD;
	fire.frame = 0;
	fire.quantity = 1;
	fire.quality = 0;
	fire.actor = -1;
	fire.parent = -1;
	_world.objects.push_back(fire);
	int fireIndex = (int)_world.objects.size() - 1;
	_world.addToMap(fireIndex);
	// the party gathers round it
	for (int round = 20, moving = 1; moving && round > 0; --round) {
		moving = 0;
		for (int m = 0; m < a.partySize; ++m) {
			int actor = a.partyRoster[m];
			if (_creatures.walkTo(actor, fx + FX[m & 7], fy + FY[m & 7]))
				moving = 1;
			else
				_actors.face(actor, FACE[m & 7]);
		}
	}
	message("\nMealtime!\n");
	for (int m = 0; m < a.partySize; ++m) {
		int actor = a.partyRoster[m], k = _world.actorObject(actor);
		if (k >= 0 && _world.objects[k].type == 0x182) {
			_world.objects[k].type = 0x188;
			_actors.face(actor, FACE[m & 7]);
			message(std::string((const char *)a.partyNames[m]) + " plays a tune.\n");
			break;
		}
	}
	int hungry = -1;
	for (int m = 0; m < a.partySize; ++m) {
		message(std::string((const char *)a.partyNames[m]));
		if (eatFood(m)) {
			message(" has food.\n");
		} else {
			message(" has no food.\n");
			if (hungry < 0)
				hungry = m;
		}
	}
	for (int m = 0; m < a.partySize; ++m) { // the lute is put away
		int k = _world.actorObject(a.partyRoster[m]);
		if (k >= 0 && _world.objects[k].type == 0x188) {
			_world.objects[k].type = 0x182;
			_actors.face(a.partyRoster[m], FACE[m & 7]);
			break;
		}
	}
	// all but the guard lie down
	static const uint16_t BODY[][2] = {{0x16F, 0x153}, {0x16B, 0x153}, {0x173, 0x153}, {0x172, 0x553}, {0x1A8, 0xD54}, {0x17C, 0x953}, {0x17B, 0x953}, {0x183, 0xD53}, {0x17A, 0xD53},
									   {0x17E, 0x1153}, {0x180, 0x1553}, {0x179, 0x1553}, {0x178, 0x1953}, {0x19A, 0x1D53}, {0x182, 0x1D53}, {0x188, 0x1D53}, {0x17D, 0x2153},
									   {0x181, 0x2153}, {0x187, 0x2153}, {0x17F, 0x2153}, {0x170, 0x2553}, {0x16A, 0xD55}};
	for (int m = 0; m < a.partySize; ++m) {
		int actor = a.partyRoster[m], k = _world.actorObject(actor);
		if (actor == guard) {
			message("\n" + std::string((const char *)a.partyNames[m]) + " stands guard while the party rests.\n");
			continue;
		}
		if (k < 0)
			continue;
		for (const auto &row : BODY)
			if (row[0] == _world.objects[k].type) {
				a.baseObjFrame[actor] = (uint16_t)(_world.objects[k].type | (_world.objects[k].frame << 10));
				_world.objects[k].type = row[1] & 0x3FF;
				_world.objects[k].frame = (uint8_t)(row[1] >> 10);
				break;
			}
	}
	// the hours
	int guardWork = guard < 0x100 ? a.worktype[guard] : 0;
	if (guard < 0x100)
		a.worktype[guard] = 0x0C;
	int heard = 0; // 1: the guard heard something, 2: set on asleep
	for (int round = 0; round < _restHours * 6; ++round) {
		if (guard < 0x100)
			_creatures.act(guard, x, y, z);
		advanceTime(10);
		if ((round & 5) == 0 && _rng.next() % 64 == 0 && _creatures.ambush(fx, fy, z)) {
			if (guard < 0x100) {
				message("\nYou hear something!\n");
				heard = 1;
			} else {
				heard = 2;
			}
			break;
		}
	}
	_world.deleteObject(fireIndex);
	for (int m = 0; m < a.partySize; ++m) {
		int actor = a.partyRoster[m], k = _world.actorObject(actor);
		if (heard < 2) {
			if (actor != guard && k >= 0) {
				_world.objects[k].type = a.baseObjFrame[actor] & 0x3FF;
				_world.objects[k].frame = (uint8_t)(a.baseObjFrame[actor] >> 10);
			}
		} else {
			a.status[actor] |= 0x04;
		}
		a.moves[actor] = a.dexterity[actor];
	}
	if (guard < 0x100)
		a.worktype[guard] = (uint8_t)guardWork;
	if (_restHours >= 4 && _restCooldown == 0 && heard == 0) {
		for (int m = 0; m < a.partySize; ++m)
			if (a.partyRoster[m] != guard)
				restHeal(m, true);
		_restCooldown = 12;
	}
	int lk = _world.actorObject(a.partyRoster[_member]);
	if (lk >= 0) {
		x = _world.objects[lk].x;
		y = _world.objects[lk].y;
	}
	chooseMusic(); // cmd_rest ends with sub_377C8
}

void Game::restKey(int key) {
	if (_number == "g") {
		ObjList &a = _world.actors;
		int who = key - '1', guard = 0x100;
		if (who >= 0 && who < a.partySize && !(a.status[a.partyRoster[who]] & 0x10)) {
			guard = a.partyRoster[who];
			message(std::string((const char *)a.partyNames[who]) + "\n");
		} else {
			message("none\n");
		}
		_number.clear();
		_pending = 0;
		restCamp(guard);
		prompt();
		return;
	}
	if (key < '1' || key > '9') {
		_pending = 0;
		message("0\n");
		prompt();
		return;
	}
	message(std::string(1, (char)key) + "\n");
	_restHours = key - '0';
	if (_world.actors.partySize > 1) {
		message("Who will guard? ");
		_number = "g";
		return;
	}
	_pending = 0;
	restCamp(0x100);
	prompt();
}

// sub_13AE6: the member at roster place `index` is the one the player controls; the view, `x`, `y` and `z` are where it stands
void Game::setControl(int index) {
	ObjList &a = _world.actors;
	if (index == _member && _leaderObject == _world.actorObject(a.partyRoster[index]))
		return;
	_member = index;
	_selected = 0;
	int k = _world.actorObject(a.partyRoster[index]);
	if (k < 0)
		return;
	_leaderObject = k;
	x = _world.objects[k].x;
	y = _world.objects[k].y;
	z = _world.objects[k].z;
}

// The digit keys of command_loop (13E65-14090): '1' to '8' make that member walk alone (solo mode), '0' brings the party together again (party mode). A member that is dead, asleep,
// paralysed, held, or charmed "fails to respond"; not aboard a ship and not in combat mode. Going solo gives back the worktype the member that was controlled had before (kept in
// byte_40514), keeps the new member's and makes the others, who followed, stand still; party mode (sub_13B62) wants everyone within eight squares ("Not everyone is here."), puts the
// leader's worktype away and makes the others follow again (those that are not charmed).
void Game::soloKey(int key) {
	ObjList &a = _world.actors;
	if (key == '0') {
		if (_aboard) {
			message("Not while aboard ship!\n");
			prompt();
			return;
		}
		if (_combatMode) {
			message("Not in combat mode!\n");
			prompt();
			return;
		}
		int px = x, py = y;
		for (int m = 0; m < a.partySize; ++m) {
			int k = _world.actorObject(a.partyRoster[m]);
			if (k >= 0 && (std::abs((int)_world.objects[k].x - px) > 8 || std::abs((int)_world.objects[k].y - py) > 8)) {
				message("Not everyone is here.\n");
				prompt();
				return;
			}
		}
		message("Party mode\n");
		int holder = _solo >= 0 ? _solo : 0;
		a.worktype[a.partyRoster[holder]] = (uint8_t)_soloSaved;
		_soloSaved = a.worktype[a.partyRoster[0]];
		a.worktype[a.partyRoster[0]] = 2;
		for (int m = 1; m < a.partySize; ++m) {
			int k = _world.actorObject(a.partyRoster[m]);
			if (k >= 0 && !(_world.objects[k].status & 4))
				a.worktype[a.partyRoster[m]] = 1;
		}
		setControl(0);
		_solo = -1;
		prompt();
		return;
	}
	int n = key - '1', actor = a.partyRoster[n], k = _world.actorObject(actor);
	if ((a.status[actor] & 0x16) || (a.movementFlags[actor] & 0x10) || (k >= 0 && (_world.objects[k].status & 4))) {
		message(_combat.nameOf(actor) + " fails to respond.\n");
		prompt();
		return;
	}
	if (_aboard) {
		message("Not while aboard ship!\n");
		prompt();
		return;
	}
	if (_combatMode) {
		message("Not in combat mode!\n");
		prompt();
		return;
	}
	int holder = _solo >= 0 ? _solo : 0;
	a.worktype[a.partyRoster[holder]] = (uint8_t)_soloSaved;
	_soloSaved = a.worktype[actor];
	for (int m = 0; m < a.partySize; ++m)
		if (a.worktype[a.partyRoster[m]] == 1)
			a.worktype[a.partyRoster[m]] = 0;
	setControl(n);
	a.worktype[actor] = 2;
	_solo = n;
	message("Solo mode\n");
	prompt();
}

} // namespace Ultima6
} // namespace Ultima6
