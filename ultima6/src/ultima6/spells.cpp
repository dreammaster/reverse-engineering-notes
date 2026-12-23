#include "ultima6/flight.h"
#include "ultima6/session.h"

#include "ultima6/describe.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

// sub_1890C: the dead of the party are raised, all the party is cured and healed, the party goes to 307,352 on the surface (Lord British's court) and time passes in quarters of an
// hour until it is held (hours 8-11 and 14-17). It is what the Help spell does and what happens when the Avatar dies (sub_2A86A).
void Game::helpParty() {
	ObjList &a = _world.actors;
	for (int actor = 0; actor < 0xE0; ++actor)
		if ((a.status[actor] & 0x80) && (a.status[actor] & 0x10))
			_world.resurrect(actor); // the dead of the party (they left the roster when they fell) come back into it
	for (int m = 0; m < a.partySize; ++m) {
		int member = a.partyRoster[m];
		int k = _world.actorObject(member);
		if (k < 0)
			continue;
		if (a.status[member] & 0x04) { // asleep: its own figure again
			a.status[member] &= ~0x04;
			_world.objects[k].type = a.baseObjFrame[member] & 0x3FF;
			_world.objects[k].frame = (uint8_t)(a.baseObjFrame[member] >> 10);
		}
		a.status[member] = (uint8_t)(((a.status[member] & 0x9F) | 0x40) & 0xE1);
		_world.objects[k].status &= 0xB9;
		a.hp[member] = (uint8_t)ActorStats::maxHealth(_world, member);
		a.moves[member] = a.dexterity[member];
	}
	for (int actor = 0; actor < 0xE0; ++actor)
		if (a.worktype[actor] == 0x9B)
			a.worktype[actor] = 0x81;
	if (_combatMode)
		toggleCombat();
	changeLevel(0x133, 0x160, 0);
	while (!((gameClock.hour >= 8 && gameClock.hour <= 11) || (gameClock.hour >= 14 && gameClock.hour <= 17)))
		advanceTime(15);
	dissolve(); // (help_spell, and the Avatar's death that uses it)
}

// The spells that act on objects, on a square or on many people at once (cast_spell_effect, 25495..; its first-level jump table at 254BA sends each spell index to a
// group of handlers, only some of which have been read). Returns whether the spell was dealt with here; otherwise Magic::cast works it on the actor.
// APPROX(56): the spells that were read in the original (the Create Food, Sleep, Kill, Charm, Dispel, Reveal, Fear, Confuse, mass, wind, field, Web, trap, Wing Strike and Slime groups) follow it;
// the animations and sounds are left out. (docs/approximations.md #56, #69, #70)
bool Game::spellSpecial(const Magic::SpellInfo &spell, int caster, int tx, int ty, int target) {
	ObjList &a = _world.actors;
	int index = spell.index();
	// the people near the target square (not the party), for the mass spells
	auto crowd = [&](std::vector<int> &out) {
		for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
			int k = _world.actorObject(actor);
			if (k < 0 || _world.objects[k].deleted || (a.status[actor] & 0x80) || a.hp[actor] == 0 || _world.objects[k].z != z)
				continue;
			if (std::abs((int)_world.objects[k].x - tx) <= 5 && std::abs((int)_world.objects[k].y - ty) <= 5)
				out.push_back(actor);
		}
	};
	// sub_2227B on one actor: sleep, poison, paralysis and charm are taken off; returns whether there was anything to take off
	auto dispelActor = [&](int t) {
		bool any = false;
		int tk = _world.actorObject(t);
		if (a.status[t] & 0x04) {
			a.status[t] &= ~0x04;
			_world.objects[tk].type = a.baseObjFrame[t] & 0x3FF;
			_world.objects[tk].frame = (uint8_t)(a.baseObjFrame[t] >> 10);
			any = true;
		}
		if (a.status[t] & 0x08) {
			a.status[t] &= ~0x08;
			any = true;
		}
		if (a.status[t] & 0x02) {
			a.status[t] &= ~0x02;
			any = true;
		}
		if (_world.objects[tk].status & 0x04) {
			endCharm(t);
			any = true;
		}
		return any;
	};
	// sub_21D63 on one actor: returns false when the target resisted; a charmed target is set free
	auto charmActor = [&](int t, int c) {
		int tk = _world.actorObject(t);
		if (_combat.resists(t, c))
			return false;
		if (_world.objects[tk].status & 0x04) {
			endCharm(t);
			return true;
		}
		a.movementFlags[t] = (uint8_t)((a.movementFlags[t] & 0x9F) | (a.status[t] & 0x60));
		_world.objects[tk].status |= 0x04;
		a.status[t] = (uint8_t)((a.status[t] & 0x9F) | (a.status[c] & 0x60));
		a.worktype[t] = 8;
		message("\n" + _combat.nameOf(t) + " is charmed.\n");
		return true;
	};
	// sub_1A80C + can_actor_enter: makes an object of the type on the square and keeps it only if it may stand there
	auto placeOn = [&](int type, int px, int py, int frame = 0) {
		World::Obj f;
		f.status = 0;
		f.x = (uint16_t)px;
		f.y = (uint16_t)py;
		f.z = (uint8_t)z;
		f.type = (uint16_t)type;
		f.frame = (uint8_t)frame;
		f.quantity = 1;
		f.quality = 0;
		f.actor = -1;
		f.parent = -1;
		_world.objects.push_back(f);
		int made = (int)_world.objects.size() - 1;
		MoveRules rules;
		rules.partyMayShuffle = false;
		if (!_movement.check(px, py, z, made, rules).passable) {
			_world.objects.pop_back();
			return false;
		}
		_world.addToMap(made);
		return true;
	};
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int object = -1;
	for (size_t i = here.size(); i-- > 0;)
		if (_world.objects[here[i]].actor < 0 && !_world.objects[here[i]].invisible()) {
			object = here[i];
			break;
		}
	// what flies from the caster to the target first (cast_spell_effect's arguments to spell_effect_result, spell_reappear, spell_telekinesis, spell_energy_field and spell_mass_kill)
	int missile = 0;
	switch (index) {
	case 3: case 5: case 6: case 19: case 21: case 25: case 32: case 33: case 40: case 48: case 52: case 64: case 69: case 80: case 81: case 88:
		missile = 0x17F;
		break;
	case 4: case 37: case 38: case 54: case 67: case 70: case 85: case 102:
		missile = 0x18B;
		break;
	case 8:
		missile = 0x18D;
		break;
	case 17:
		missile = 0x236;
		break;
	case 18: case 55:
		missile = 0x17C;
		break;
	case 20: case 56:
		missile = 0x17D;
		break;
	case 34: case 51:
		missile = 0x17E;
		break;
	case 65:
		missile = 0x189;
		break;
	case 68: case 96: case 103: case 115: case 116:
		missile = 0x188;
		break;
	case 101:
		missile = 0x18C;
		break;
	}
	const int casterObject = _world.actorObject(caster);
	// every spell's handler flashes the caster first (all but Help, Wind Change, Armageddon and Monster Invisible)
	if (index != 7 && index != 57 && index != 112 && index != 128)
		sparkle(casterObject, false);
	const bool aimed = spell.select == Magic::SEL_LOCATION || spell.select == Magic::SEL_LOCATION_PROJ || target >= 0 || object >= 0;
	if (missile && casterObject >= 0 && aimed)
		flyMissiles(missile, 0, z, _world.objects[casterObject].x, _world.objects[casterObject].y, {{tx, ty}}, 8);
	// ... and what Dispel Magic, Heal and Great Heal are cast on, what Detect Magic, Detect Trap, Trap and Untrap look at, flashes before the effect
	if (target >= 0 && (index == 3 || index == 6 || index == 52))
		sparkle(_world.actorObject(target), true);
	if (index == 1 || index == 2 || index == 22 || index == 24)
		sparkle(object, true);
	switch (index) {
	case 0: { // Create Food: 1-10 food (0x81) for the caster
		int n = 1 + _rng.next() % 10;
		_world.addToInventory(caster, 0x81, 0, n);
		message("Create " + std::to_string(n) + " food.\n");
		return true;
	}
	case 20: { // Sleep (sub_21B90): creatures with flag 1 say "No effect"; the target may resist ("Failed"); else it sleeps, without a word
		if (target < 0)
			return false;
		const CreatureStats *cs = Combat::stats(_world.objects[_world.actorObject(target)].type);
		if (cs && (cs->flags & 1)) {
			message("\nNo effect\n");
			return true;
		}
		if (_combat.resists(target, caster)) {
			message("\nFailed\n");
			return true;
		}
		_combat.fallAsleep(target);
		return true;
	}
	case 32: // Curse
		if (target < 0)
			return false;
		_world.objects[_world.actorObject(target)].status |= 0x40;
		return true;
	case 40: // Protection
		if (target < 0)
			return false;
		a.status[target] |= 0x01;
		return true;
	case 67: { // Invisibility (sub_223BC case 0x43, sub_21114): not twice, and not the big creatures made of pieces (types from 0x1AA, 0x19B, 0x176, 0x19D, 0x177)
		if (target < 0 || (_world.objects[_world.actorObject(target)].status & 0x02))
			return false;
		int ty = _world.objects[_world.actorObject(target)].type;
		if (ty >= 0x1AA || ty == 0x19B || ty == 0x176 || ty == 0x19D || ty == 0x177)
			return false;
		_world.objects[_world.actorObject(target)].status |= 0x02;
		sparkle(_world.actorObject(target), true);
		return true;
	}
	case 69: // Paralyze: "<name> is paralyzed."
		if (target < 0)
			return false;
		a.status[target] |= 0x02;
		message("\n" + _combat.nameOf(target) + " is paralyzed.\n");
		return true;
	case 101: { // Kill (sub_21E06): the dead and creatures with flag 2 are untouched ("No effect"); the target may resist; else it takes its whole hit points
		if (target < 0)
			return false;
		const CreatureStats *cs = Combat::stats(_world.objects[_world.actorObject(target)].type);
		if ((a.status[target] & 0x10) || (cs && (cs->flags & 2))) {
			message("\nNo effect\n");
			return true;
		}
		if (_combat.resists(target, caster)) {
			message("\nFailed\n");
			return true;
		}
		{
			int dmg = a.hp[target];
			_combat.applyDamage(caster, target, dmg);
			_combat.reactToAttack(caster, target, dmg); // (spell_kill: actor_dies, then react_to_attack)
		}
		return true;
	}
	case 37:   // Mass Awaken
	case 38:   // Mass Sleep
	case 54:   // Mass Dispel
	case 65:   // Explosion
	case 85:   // Mass Protect
	case 102:  // Mass Curse
	case 103:  // Mass Invisibility
	case 115:  // Mass Charm
	case 116: { // Mass Kill (sub_2362A): a bolt flies from the caster to the target square (else "Blocked"), sixteen more scatter from the target square; whoever stands on the squares they cross, and on the target square, is affected
		int ck = _world.actorObject(caster);
		int cx = _world.objects[ck].x, cy = _world.objects[ck].y;
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(z, cx, cy, tx, ty, 8, path)) {
			message("\nBlocked\n");
			return true;
		}
		static const int8_t SX[16] = {2, 1, 0, 1, -1, -1, -2, -1, 0, -1, -2, -2, 2, 2, 1, 1}, SY[16] = {-1, 2, -2, -1, 2, -1, 0, 1, 2, -2, -1, 1, 1, 0, 1, -2};
		{ // blast_actors: the pieces
			std::vector<std::pair<int, int>> goals;
			for (int b = 0; b < 16; ++b)
				goals.push_back({tx + SX[b], ty + SY[b]});
			const int piece = index == 116 ? 0x18C : index == 103 || index == 115 ? 0x18A : index == 65 ? 0x17E : index == 38 ? 0x17D : 0x17F;
			flyMissiles(piece, FLIGHT_BURST | FLIGHT_BANG, z, tx, ty, goals, 3);
		}
		bool hit[ObjList::ACTORS] = {};
		auto mark = [&](int qx, int qy) {
			std::vector<int> there;
			_world.objectsAt(qx, qy, z, there);
			for (int i : there) {
				int t = _world.objects[i].actor;
				if (t >= 0 && t < ObjList::ACTORS && !(a.status[t] & 0x10))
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
		for (int t = 0; t < ObjList::ACTORS; ++t) {
			if (!hit[t])
				continue;
			int tk = _world.actorObject(t);
			if (tk < 0)
				continue;
			World::Obj &o = _world.objects[tk];
			const CreatureStats *cs = Combat::stats(o.type);
			switch (index) {
			case 37:
				a.status[t] &= ~0x04;
				o.type = a.baseObjFrame[t] & 0x3FF;
				o.frame = (uint8_t)(a.baseObjFrame[t] >> 10);
				break;
			case 38: // sub_21B90
				if (!(cs && (cs->flags & 1)) && !_combat.resists(t, caster))
					_combat.fallAsleep(t);
				break;
			case 54: // sub_2227B
				sparkle(tk, true); // (cure_actor)
				dispelActor(t);
				break;
			case 65: // sub_222F2
				if (!(cs && (cs->flags & 8)))
					_combat.applyDamage(caster, t, cs && (cs->flags & 0x10) ? 2 * (1 + (int)(_rng.next() % 20)) : 1 + (int)(_rng.next() % 20));
				break;
			case 85:
				a.status[t] |= 0x01;
				break;
			case 102:
				o.status |= 0x40;
				break;
			case 103: // sub_21114: the vehicles and the big things do not turn invisible
				if (!(o.status & 0x02) && o.type < 0x1AA && o.type != 0x19B && o.type != 0x176 && o.type != 0x19D && o.type != 0x177) {
					o.status |= 0x02;
					sparkle(tk, true);
				}
				break;
			case 115:
				charmActor(t, caster);
				break;
			default: // sub_21E06
				if (!(a.status[t] & 0x10) && !(cs && (cs->flags & 2)) && !_combat.resists(t, caster))
					_combat.applyDamage(caster, t, a.hp[t]);
				break;
			}
		}
		if (index == 65 || index == 116)
			blowUpDoors(tx, ty);
		if (index != 65)
			message("\nSuccess\n");
		return true;
	}
	case 25: // Vanish (223BC case 25): only things whose tile has flag 8 of the third block go; the object is remembered for Reappear
		if (object < 0 || !(_world.flags.flags3[(_world.baseTile.firstTile[_world.objects[object].type] + _world.objects[object].frame) & (TileFlags::TILES - 1)] & 0x08))
			return false;
		_vanished = _world.objects[object];
		_haveVanished = true;
		_world.deleteObject(object);
		dissolve();
		return true;
	case 19: { // Reappear (sub_234B2): a bolt flies to the square (else "Blocked"), what vanished last (word_404BC: type and frame) is made there and stays if it may stand there ("Success"), else "No effect"
		_spellQuiet = true;
		if (!_haveVanished) {
			message("\nNo effect\n");
			return true;
		}
		int ck = _world.actorObject(caster);
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(z, _world.objects[ck].x, _world.objects[ck].y, tx, ty, 8, path)) {
			message("\nBlocked\n");
			return true;
		}
		if (!placeOn(_vanished.type, tx, ty, _vanished.frame)) {
			message("\nNo effect\n");
			return true;
		}
		_haveVanished = false;
		dissolve();
		message("\nSuccess\n");
		return true;
	}
	case 4: // Douse (sub_21E8F)
	case 8: { // Ignite: lights and the powder keg; a brazier past frame 1, a douse of an unlit light or an ignite of a lit one is "No effect"
		if (object < 0)
			return false;
		World::Obj &o = _world.objects[object];
		int type = o.type;
		bool lamp = type == 0x5A || type == 0xA4 || type == 0x7A || type == 0xFD || type == 0xCE || type == 0x91 || type == 0xDF;
		if (!lamp || (type == 0xCE && o.frame > 1) || (index == 4 && !(o.frame & 1)) || (index == 8 && (o.frame & 1))) {
			message("\nNo effect\n");
			return true;
		}
		if (type == 0xDF && o.frame == 0) {
			o.frame = 1; // the fuse
			_kegTimer = 3;
			_kegObject = object;
		} else if (o.frame & 1) {
			if (type == 0x5A)
				_world.deleteObject(object); // a torch is gone (its text is "burned out")
			else
				o.frame = (uint8_t)(o.frame & 2);
		} else {
			o.frame = (uint8_t)(o.frame | 1);
		}
		return true;
	}
	case 51:   // Fire Field
	case 55:   // Poison Field
	case 56:   // Sleep Field
	case 64: { // Energy Field (sub_2386F): a bolt flies to the square (else "Blocked"); the field object (0x13D fire, 0x13E poison, 0x140 sleep, 0x13F energy) is made there and kept only if it may stand there ("Success"), else "Not possible"
		int ck = _world.actorObject(caster);
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(z, _world.objects[ck].x, _world.objects[ck].y, tx, ty, 8, path)) {
			message("\nBlocked\n");
			return true;
		}
		int type = index == 51 ? 0x13D : index == 55 ? 0x13E : index == 56 ? 0x140 : 0x13F;
		const bool made = placeOn(type, tx, ty);
		if (made)
			dissolve();
		message(made ? "\nSuccess\n" : "\nNot possible\n");
		return true;
	}
	case 89: { // Web (sub_246AC, sub_38BAE): nine bolts fly to the target square and the eight around it (all must arrive, else "Blocked"); a web (0x35) is made on each square that may take it
		int ck = _world.actorObject(caster);
		static const int8_t WX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, WY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		bool all = true;
		for (int b = 0; b < 9; ++b) {
			std::vector<std::pair<int, int>> path;
			int gx = b < 8 ? tx + WX[b] : tx, gy = b < 8 ? ty + WY[b] : ty;
			all &= _world.boltPath(z, _world.objects[ck].x, _world.objects[ck].y, gx, gy, 7, path);
		}
		if (!all) {
			message("\nBlocked\n");
			return true;
		}
		{ // sub_38BAE: nine strands
			std::vector<std::pair<int, int>> goals;
			for (int b = 0; b < 9; ++b)
				goals.push_back({b < 8 ? tx + WX[b] : tx, b < 8 ? ty + WY[b] : ty});
			flyMissiles(_world.baseTile.firstTile[0x35], FLIGHT_STAYS | FLIGHT_BANG, z, _world.objects[ck].x, _world.objects[ck].y, goals, 7);
		}
		for (int wx = tx - 1; wx <= tx + 1; ++wx)
			for (int wy = ty - 1; wy <= ty + 1; ++wy)
				placeOn(0x35, wx, wy);
		message("\nSuccess\n");
		return true;
	}
	case 33: { // Dispel Field
		int radius = 0;
		bool any = false;
		for (int dx = -radius; dx <= radius; ++dx)
			for (int dy = -radius; dy <= radius; ++dy) {
				std::vector<int> at;
				_world.objectsAt(tx + dx, ty + dy, z, at);
				for (int i : at) {
					int type = _world.objects[i].type;
					if (type == 0x13D || type == 0x13E || type == 0x13F || type == 0x140) {
						_world.deleteObject(i);
						any = true;
					}
				}
			}
		return any;
	}
	case 117: { // Resurrect (sub_22D11): a body (types 0x153, 0x154, 0x155, 0x162) whose quality names a persistent actor (below 0xE0) gets up again ("Success"); quality 0 is "The corpse is too old!"
		_spellQuiet = true;
		int bt = object >= 0 ? _world.objects[object].type : -1;
		if (object < 0 || !(bt == 0x153 || bt == 0x154 || bt == 0x155 || bt == 0x162) || _world.objects[object].quality >= 0xE0) {
			message("\nNo effect\n");
			return true;
		}
		if (_world.objects[object].quality == 0) {
			message("\nThe corpse is too old!\n");
			return true;
		}
		const int raised = _world.objects[object].quality;
		_world.resurrect(raised);
		sparkle(_world.actorObject(raised), true);
		message("\nSuccess\n");
		return true;
	}
	case 83:   // Flame Wind
	case 87:   // Poison Wind
	case 98:   // Energy Wind
	case 113: { // Death Wind (sub_24E78, sub_38A7B, sub_37CBD): five bolts fly from the caster to the target square and its neighbours at right angles to the line
		int ck = _world.actorObject(caster);
		int cx = _world.objects[ck].x, cy = _world.objects[ck].y;
		auto roll = [&](int lo, int hi) { return lo + (int)(_rng.next() % (hi - lo + 1)); };
		if (tx == cx && ty == cy) {
			message("\nNo effect\n");
			return true;
		}
		static const uint8_t DIRECTION[121] = {98, 99, 99, 99, 99, 100, 65, 66, 82, 82, 82, 98, 99, 99, 99, 100, 116, 65, 65, 66, 82, 82, 98, 99, 99, 100, 116, 116, 65, 65, 65, 66, 82,
											   98, 99, 100, 116, 116, 116, 65, 65, 65, 65, 66, 98, 100, 116, 116, 116, 116, 64, 64, 64, 64, 64, 0, 4, 4, 4, 4, 4, 48, 48, 48, 48, 32,
											   38, 6, 5, 5, 5, 5, 48, 48, 48, 32, 39, 38, 22, 6, 5, 5, 5, 48, 48, 32, 39, 39, 38, 22, 22, 6, 5, 5, 48, 32, 39, 39, 39, 38, 22, 22, 22,
											   6, 5, 32, 39, 39, 39, 39, 38, 22, 22, 22, 22, 6};
		static const int8_t DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		int ox = std::max(-5, std::min(5, tx - cx)), oy = std::max(-5, std::min(5, ty - cy));
		int code = DIRECTION[(oy + 5) * 11 + ox + 5];
		int hi = code >> 4, lo = code & 15;
		int px[5] = {tx, tx + DX[hi & 7], tx + DX[lo & 7], tx + 2 * DX[hi & 7], tx + 2 * DX[lo & 7]};
		int py[5] = {ty, ty + DY[hi & 7], ty + DY[lo & 7], ty + 2 * DY[hi & 7], ty + 2 * DY[lo & 7]};
		bool hit[ObjList::ACTORS] = {};
		{ // sub_38A7B: five bursts
			std::vector<std::pair<int, int>> goals;
			for (int b = 0; b < 5; ++b)
				goals.push_back({px[b], py[b]});
			const int piece = index == 83 ? 0x18D : index == 87 ? 0x17C : index == 98 ? 0x188 : 0x18C;
			flyMissiles(piece, FLIGHT_BURST | FLIGHT_BANG, z, cx, cy, goals, 7);
		}
		for (int b = 0; b < 5; ++b) {
			std::vector<std::pair<int, int>> squares;
			_world.boltPath(z, cx, cy, px[b], py[b], 7, squares);
			for (const std::pair<int, int> &q : squares) {
				std::vector<int> there;
				_world.objectsAt(q.first, q.second, z, there);
				for (int i : there) {
					int t = _world.objects[i].actor;
					if (t >= 0 && t < ObjList::ACTORS && !(a.status[t] & 0x10))
						hit[t] = true;
				}
			}
		}
		for (int t = 0; t < ObjList::ACTORS; ++t) {
			if (!hit[t])
				continue;
			int tk = _world.actorObject(t);
			const CreatureStats *cs = tk >= 0 ? Combat::stats(_world.objects[tk].type) : nullptr;
			switch (index) {
			case 83: // sub_222F2
				if (!(cs && (cs->flags & 8)))
					_combat.applyDamage(caster, t, cs && (cs->flags & 0x10) ? roll(1, 20) * 2 : roll(1, 20));
				break;
			case 87: // sub_21BF2
				if (!(cs && (cs->flags & 4)) && !((_combat.adjustedStrength(t) / 2 + 30 - _combat.adjustedIntelligence(caster)) / 2 > roll(1, 30)))
					a.status[t] |= 0x08;
				break;
			case 98:
				_combat.applyDamage(caster, t, roll(1, 30));
				break;
			default: // sub_21E06: the living that are not flagged (2) and do not resist die
				if (!(a.status[t] & 0x10) && !(cs && (cs->flags & 2)) && !_combat.resists(t, caster))
					_combat.applyDamage(caster, t, a.hp[t]);
				break;
			}
		}
		return true;
	}
	case 84: { // Hail Storm (sub_24DCF, sub_38C40): 10-30 hailstones fall on and around the target square; each lands at (square * 16 + 1-30 + 1-30 - 23) pixels and takes one hit point from whoever stands on the square it lands on
		int stones = 10 + (int)(_rng.next() % 21);
		for (int n = 0; n < stones; ++n) {
			int px = tx * 16 + 1 + (int)(_rng.next() % 30) + 1 + (int)(_rng.next() % 30) - 23;
			int py = ty * 16 + 1 + (int)(_rng.next() % 30) + 1 + (int)(_rng.next() % 30) - 23;
			std::vector<int> there;
			_world.objectsAt(px >> 4, py >> 4, z, there);
			for (int i : there) {
				int t = _world.objects[i].actor;
				if (t >= 0 && t < ObjList::ACTORS && !(a.status[t] & 0x10))
					_combat.applyDamage(caster, t, 1);
			}
		}
		message("\nSuccess\n");
		return true;
	}
	case 3: // Dispel Magic (sub_2227B): "Failed" when there was nothing to take off
		if (target < 0)
			return false;
		if (!dispelActor(target))
			message("\nFailed\n");
		return true;
	case 50: // Disable (sub_21CB4 with 0x32): unless resisted the target is left with one hit point
		if (target < 0)
			return false;
		if (_combat.resists(target, caster)) {
			message("\nFailed\n");
			return true;
		}
		_combat.applyDamage(caster, target, a.hp[target] - 1 > 0 ? a.hp[target] - 1 : 0);
		return true;
	case 80: // Charm (sub_21D63): unless resisted the target takes the caster's side (the old side is kept in its movement flags), is charmed (object status 4) and fights (worktype 8)
		if (target < 0)
			return false;
		if (!charmActor(target, caster))
			message("\nFailed\n");
		return true;
	case 82: // Confuse (sub_23AD5 case 82)
	case 99: // Fear (sub_23A6A)
	case 41: // Repel Undead (sub_23AD5 case 41)
	case 71: { // Reveal (sub_23AD5 case 71): every square within seven of the party, the first object found there
		for (int ax = x - 7; ax <= x + 7; ++ax)
			for (int ay = y - 7; ay <= y + 7; ++ay) {
				std::vector<int> here2;
				_world.objectsAt(ax, ay, z, here2);
				if (here2.empty())
					continue;
				int k = here2.back();
				World::Obj &o = _world.objects[k];
				int t = o.actor;
				if (index == 71) {
					o.status &= ~0x02;
					if (t >= 0) {
						std::vector<int> inv;
						_world.inventory(t, inv, true);
						for (int i : inv)
							if (_world.objects[i].type == 0x102 && _world.objects[i].location() == ObjRecord::READIED)
								_world.objects[i].status = (uint8_t)((_world.objects[i].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
					}
					continue;
				}
				if (t < 0 || t >= 0x100)
					continue;
				const CreatureStats *cs = Combat::stats(o.type);
				if (index == 41) {
					if (cs && (cs->flags & 0x80) && !_combat.resists(t, caster))
						a.worktype[t] = 0x13;
				} else if (index == 99) {
					if ((a.status[t] & 0x60) != 0x40 && !_combat.resists(t, caster) && !(cs && (cs->flags & 2)))
						a.worktype[t] = 0x13;
				} else if ((a.status[t] & 0x60) == 0x20 && !_combat.resists(t, caster)) {
					a.worktype[t] = 8;
					a.status[t] &= 0x9F;
				}
			}
		message("\nSuccess\n");
		return true;
	}

	case 86: // Negate Magic (cast_spell_effect 25900): byte_404B9 = 0x14, twenty minutes in which no one can cast ("No magic at this time!")
		setNoMagicTimer(0x14);
		return true;
	case 70: { // Pickpocket (sub_24235): the one aimed at must be a person in the line of fire (range 8, else "Blocked"); then its things are shown and the Avatar picks one ("Which object: ")
		if (target < 0 || target >= 0x100) {
			message("\nNo effect\n");
			_spellQuiet = true;
			return true;
		}
		const World::Obj &c =_world.objects[_world.actorObject(caster)], &t = _world.objects[_world.actorObject(target)];
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(z, c.x, c.y, t.x, t.y, 8, path)) {
			message("\nBlocked\n");
			_spellQuiet = true;
			return true;
		}
		_stealing = target;
		_inventory = true;
		_selected = 0;
		_holder = -1;
		message("Which object: ");
		_spellQuiet = true;
		return true;
	}
	case 96: { // Chain Bolt (spell_chain_bolt 22110, sub_21FC2): the target takes 1-30 (and reacts); then six times the bolt goes to the nearest living actor (not the one it is at) that the one it is at can target,
		// standing strictly within five squares of the party each way, the nearest by the square of the distance (a tie is a roll of 0-1: 0 takes the later), if the bolt flies there (range 8, a line of
		// fire); each takes 1-30
		if (target < 0)
			return false;
		int current = target;
		{
			int dmg = 1 + (int)(_rng.next() % 30);
			_combat.applyDamage(caster, current, dmg);
			_combat.reactToAttack(caster, current, dmg);
		}
		for (int jump = 0; jump < 6; ++jump) {
			int ck = _world.actorObject(current), best = -1, bestD = 0x7FFF;
			for (int actor = 0; actor < 0x100; ++actor) {
				int k = _world.actorObject(actor);
				if (k < 0 || _world.objects[k].deleted || (a.status[actor] & 0x10) || actor == current || !_combat.validTarget(current, actor))
					continue;
				int ox = _world.objects[k].x, oy = _world.objects[k].y;
				if (!(x - 5 < ox && x + 5 > ox && y - 5 < oy && y + 5 > oy))
					continue;
				int dx = ox - _world.objects[ck].x, dy = oy - _world.objects[ck].y;
				int d = (int16_t)(dx * dx + dy * dy);
				if (d <= 0 || d > bestD)
					continue;
				if (d == bestD)
					best = _rng.next() % 2 ? best : actor;
				else {
					bestD = d;
					best = actor;
				}
			}
			if (best < 0)
				break;
			std::vector<std::pair<int, int>> path;
			int bk = _world.actorObject(best);
			flyMissiles(0x188, 0, z, _world.objects[ck].x, _world.objects[ck].y, {{_world.objects[bk].x, _world.objects[bk].y}}, 8); // the next leap
			if (!_world.boltPath(z, _world.objects[ck].x, _world.objects[ck].y, _world.objects[bk].x, _world.objects[bk].y, 8, path))
				break;
			current = best;
			_combat.applyDamage(caster, current, 1 + (int)(_rng.next() % 30));
		}
		return true;
	}
	case 112: { // Armageddon (sub_25463): every actor but the Avatar (1) and actor 5 is deleted, the party included, and the party is the Avatar alone
		for (int actor = 0; actor < 0xFF; ++actor) {
			if (actor == 1 || actor == 5)
				continue;
			int k = _world.actorObject(actor);
			if (k >= 0 && !_world.objects[k].deleted)
				_world.deleteObject(k);
		}
		a.partySize = 1;
		_spellQuiet = true;
		return true;
	}
	case 48: { // Animate (sub_223BC case 0x30, sub_1D766): the object must be a statue (its tile is one of those the table lists); a creature of the statue's own object type is made where it
		// stands (a statue has no creature numbers, so the plain ones: 10 for each and 30 hit points), on the caster's side, fighting (worktype 8), and the statue goes
		static const uint16_t STATUES[33] = {0x220, 0x221, 0x223, 0x224, 0x225, 0x226, 0x227, 0x22a, 0x22f, 0x230, 0x238, 0x254, 0x256, 0x255, 0x259, 0x262, 0x263,
											 0x264, 0x270, 0x271, 0x272, 0x273, 0x274, 0x275, 0x279, 0x27d, 0x27e, 0x27f, 0x280, 0x281, 0x2a2, 0x2a3, 0x2b9};
		bool statue = false;
		if (object >= 0) {
			int tile = _world.baseTile.firstTile[_world.objects[object].type] + _world.objects[object].frame;
			statue = tile == 0x21A || tile == 0x21B || tile == 0x258 || (tile >= 0x37D && tile <= 0x37F) || tile == 0x219 || (tile >= 0x250 && tile <= 0x252) || tile == 0x217 ||
					 tile == 0x101 || (tile >= 0x200 && tile <= 0x207) || (tile >= 0x210 && tile <= 0x216) || tile == 0x218 || tile == 0x28C || tile == 0x28E || tile == 0x29D ||
					 tile == 0x257 || tile == 0x228 || tile == 0x229 || tile == 0x231 || tile == 0x235 || (tile >= 0x22B && tile <= 0x22E) || (tile >= 0x208 && tile <= 0x20F) || tile == 0x222;
			for (uint16_t t : STATUES)
				statue |= t == tile;
		}
		if (!statue) {
			message("\nNo effect\n");
			_spellQuiet = true;
			return true;
		}
		int n = _creatures.spawn(_world.objects[object].type, 8, _world.objects[object].x, _world.objects[object].y, z);
		if (n >= 0) {
			a.status[n] = (uint8_t)((a.status[n] & 0x9F) | (a.status[caster] & 0x60));
			a.worktype[n] = 8;
			_world.deleteObject(object);
		}
		return true;
	}
	case 7: // Help (sub_1890C): the party is revived and taken to Lord British's court (helpParty)
		helpParty();
		_spellQuiet = true;
		return true;
	case 97: { // Enchant (sub_24810): only a staff (0x4E) can be enchanted, and one that holds ten things is full; the spell to put in is asked for ("With: ", with the spellbook's
		// page to choose from) and a charge (0x150, the quality being the spell) is put in the staff
		if (object < 0) {
			message("nothing\n");
		} else {
			message(Describe::object(_world, _world.objects[object]) + "\n");
		}
		if (object < 0 || _world.objects[object].type != 0x4E) {
			message("\nNo effect\n");
		} else {
			int inside = 0;
			for (const World::Obj &c : _world.objects)
				inside += !c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == object;
			if (inside == 10) {
				message("\nIt's full\n");
			} else {
				// spell_enchant 24968-249A5: the page of the spellbook is shown and "With: " asked; the spell chosen (arrow keys, or its letters typed) goes into the staff
				int caster = _world.actors.partyRoster[_member];
				_book = Magic::BookView();
				_magic.findBooks(caster, _book.book);
				_magic.buildView(_book);
				_magic.layoutView(_book, caster);
				message("With: ");
				_enchantStaff = object;
				_pending = 'C';
				_castTyped = 0;
				_castLetters = 0;
			}
		}
		_spellQuiet = true;
		return true;
	}
	case 72: { // Seance (sub_24CF0): the object chosen must be a body (0x153, 0x154, 0x155 or 0x162); its name is printed and the party talks with the dead one (the actor named by the body's quality)
		if (object >= 0) {
			int type = _world.objects[object].type;
			if (type == 0x153 || type == 0x154 || type == 0x155 || type == 0x162) {
				message(Describe::object(_world, _world.objects[object]) + "\n");
				_spellQuiet = true;
				startTalk(_world.objects[object].quality);
				return true;
			}
		}
		message("\nNo effect\n");
		_spellQuiet = true;
		return true;
	}
	case 120: // Time Stop: ten minutes (byte_404BA = 0xA, 45501)
		_timeStop = 10;
		return true;
	case 100: // Gate Travel: "To phase " and the number of the moon gate (1-8)
		message("To phase ");
		_textActive = true;
		_textBuf.clear();
		_textMax = 4;
		_textPurpose = 6;
		return true;
	case 114: // Eclipse (45524): byte_404BB = 20; nothing counts it down, so the sky stays dark until the game is left (it is not saved)
		_eclipse = true;
		return true;
	case 57: // Wind Change (sub_2541B): "Direction-" asks for one of the eight directions; the wind blows that way ("North."), or "nowhere." (calm) for anything else
		message("Direction-");
		_pending = 'W';
		_spellQuiet = true;
		return true;
	case 88: { // Replicate (sub_223BC case 88): an object whose tile has flag 8 of the third block is copied once (quantity 1, free to take) on the first of eight random squares within five of the party that may take it, else "Failed"
		if (object < 0 || !(_world.flags.flags3[(_world.baseTile.firstTile[_world.objects[object].type] + _world.objects[object].frame) & (TileFlags::TILES - 1)] & 0x08)) {
			message("\nFailed\n");
			_spellQuiet = true;
			return true;
		}
		int type = _world.objects[object].type, frame = _world.objects[object].frame;
		for (int tries = 0; tries < 8; ++tries) {
			int sx = x + (int)(_rng.next() % 11) - 5, sy = y + (int)(_rng.next() % 11) - 5;
			if (placeOn(type, sx, sy, frame)) {
				_world.objects.back().status |= 0x01;
				return true;
			}
		}
		message("\nFailed\n");
		_spellQuiet = true;
		return true;
	}
	case 81: { // Clone (sub_223BC case 81): a creature like the target (same side, same worktype) appears on the first of eight random squares within five of the party that it could enter, else "No effect"
		if (target < 0)
			return false;
		int tk = _world.actorObject(target);
		for (int tries = 0; tries < 8; ++tries) {
			int sx = x + (int)(_rng.next() % 11) - 5, sy = y + (int)(_rng.next() % 11) - 5;
			MoveRules rules;
			rules.partyMayShuffle = false;
			if (!_movement.check(sx, sy, z, tk, rules).passable)
				continue;
			int c = _creatures.spawn(_world.objects[tk].type, a.worktype[target], sx, sy, z);
			if (c >= 0)
				a.status[c] = (uint8_t)((a.status[c] & 0x9F) | (a.status[target] & 0x60));
			return true;
		}
		message("\nNo effect\n");
		_spellQuiet = true;
		return true;
	}
	case 49: // Conjure (spell_summon_daemon 23C?? with 0x31): a creature (by a roll of 0-15: 0x173, 0x156, 0x169, 0x158 or 0x166) for the party
	case 119: { // Summon: a daemon (0x16F) that may resist ("Hostile daemon summoned.", it then fights everybody), else "Success"
		int type = 0x16F;
		if (index == 49) {
			int r = _rng.next() % 16;
			type = r <= 3 ? 0x173 : r <= 6 ? 0x156 : r <= 9 ? 0x169 : r <= 12 ? 0x158 : 0x166;
		}
		// spell_summon_daemon (23CBE): the creature is made first, on the party's own square (so its numbers and what it carries are rolled before anything else); then up to eight tries at a
		// square 5 either way (two rolls of 0 to 10) where it can stand; none will do and it is let go
		int made = _creatures.makeCreatureAt(type, x, y, z);
		if (made < 0)
			return true;
		int madeObject = _world.actorObject(made);
		bool placed = false;
		for (int tries = 0; tries < 8 && !placed; ++tries) {
			int sx = x + (int)(_rng.next() % 11) - 5;
			int sy = y + (int)(_rng.next() % 11) - 5;
			MoveRules rules;
			rules.partyMayShuffle = false;
			if (!_movement.check(sx, sy, z, madeObject, rules).passable)
				continue;
			_world.moveObject(madeObject, sx, sy, z);
			placed = true;
		}
		if (!placed) {
			_world.deleteObject(madeObject);
			a.hp[made] = 0;
			return true;
		}
		bool hostile = false;
		if (index == 119)
			hostile = _combat.adjustedIntelligence(made) / 2 + 15 - _combat.adjustedIntelligence(caster) > 1 + (int)(_rng.next() % 30);
		a.worktype[made] = 8;
		a.status[made] = (uint8_t)((a.status[made] & 0x9F) | (hostile ? 0x60 : (a.status[caster] & 0x60)));
		dissolve();
		message(hostile ? "\nHostile daemon summoned.\n" : "\nSuccess\n");
		return true;
	}
	case 21: { // Telekinesis (sub_23E67): a bolt flies to the object (else "Blocked"); a drawbridge crank or a lever is worked, a weightless object is "Not Possible", anything else is pushed one square in a direction
		_spellQuiet = true;
		if (object < 0) {
			message("\nNo effect\n");
			return true;
		}
		int ck = _world.actorObject(caster);
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(z, _world.objects[ck].x, _world.objects[ck].y, tx, ty, 8, path)) {
			message("\nBlocked\n");
			return true;
		}
		sparkle(object, true);
		int type = _world.objects[object].type;
		if (type == 0x120) {
			operateDrawbridge(object);
		} else if (type == 0x10C) {
			useLever(object);
		} else if (_world.weightOf(object) == 0) {
			message("\nNot Possible\n");
		} else {
			_useItem = object;
			_pending = 'm';
			message("Direction-");
		}
		return true;
	}
	case 39: // Peer (cast_spell_effect 257B1): use_gems(0), the overhead map, then "Done"
		_gem = true;
		_gemSpell = true;
		_spellQuiet = true;
		return true;
	case 105: { // Wizard Eye (sub_24A61): an eye (0x34) is sent out from the party and steered with the direction keys, 40 squares at most, until Escape or a tile of 0xFC and over; then "Done"
		_eye = true;
		_eyeX = x;
		_eyeY = y;
		_eyeLeft = 0x28;
		World::Obj eye;
		eye.status = 0;
		eye.x = (uint16_t)x;
		eye.y = (uint16_t)y;
		eye.z = (uint8_t)z;
		eye.type = 0x34;
		eye.frame = 0;
		eye.quantity = 1;
		eye.quality = 0;
		eye.actor = -1;
		eye.parent = -1;
		_world.objects.push_back(eye);
		_eyeObject = (int)_world.objects.size() - 1;
		_world.addToMap(_eyeObject);
		_spellQuiet = true;
		return true;
	}
	case 121: { // Tremor (sub_24BED): in the 11 x 11 squares around the party every actor of the monsters' side (status bits 0x60 = 0x20) that does not fly (creature flag 0x100) takes
		// 1-30 points of damage; then "Success"
		for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
			int k = _world.actorObject(actor);
			if (k < 0 || _world.objects[k].deleted || a.hp[actor] == 0 || (a.status[actor] & 0x60) != 0x20 || _world.objects[k].z != z)
				continue;
			const CreatureStats *cs = Combat::stats(_world.objects[k].type);
			if (cs && (cs->flags & 0x100))
				continue;
			if (std::abs((int)_world.objects[k].x - x) <= 5 && std::abs((int)_world.objects[k].y - y) <= 5)
				_combat.applyDamage(caster, actor, 1 + _rng.next() % 30);
		}
		message("\nSuccess\n");
		return true;
	}
	case 104: { // Wing Strike (sub_2502C): every living, visible creature of the evil side within five squares of the party takes 1-20 as the wings fly past; "No foes." if there is none
		bool any = false;
		for (int t = 0; t < ObjList::ACTORS; ++t) {
			int tk = _world.actorObject(t);
			if (tk < 0 || _world.objects[tk].deleted || (a.status[t] & 0x10) || (_world.objects[tk].status & 0x02) || _world.objects[tk].z != z)
				continue;
			int side = a.status[t] & 0x60;
			if (side != 0x20 && side != 0x60)
				continue;
			if (std::abs((int)_world.objects[tk].x - x) > 5 || std::abs((int)_world.objects[tk].y - y) > 5)
				continue;
			_combat.applyDamage(caster, t, 1 + (int)(_rng.next() % 20));
			any = true;
		}
		_spellQuiet = true;
		if (!any)
			message("\nNo foes.\n");
		return true;
	}
	case 118: { // Slime (sub_233B4): within five squares of the party every creature of the evil side (status 0x60 = 0x20) that does not resist (and is not flagged 0x200, the Avatar excepted) turns into slime (0x177); its pack is lost from actor 0xE0 on
		for (int t = 0; t < ObjList::ACTORS; ++t) {
			int tk = _world.actorObject(t);
			if (tk < 0 || _world.objects[tk].deleted || _world.objects[tk].z != z || (a.status[t] & 0x60) != 0x20)
				continue;
			if (std::abs((int)_world.objects[tk].x - x) > 5 || std::abs((int)_world.objects[tk].y - y) > 5)
				continue;
			if (_combat.resists(t, caster))
				continue;
			int cls = MovementClasses::classOf(_world.objects[tk].type);
			if (cls >= 0 && (MovementClasses::flags(cls) & 0x200) && cls != 1)
				continue;
			_world.objects[tk].type = 0x177;
			_world.objects[tk].frame = 0;
			if (t >= 0xE0) {
				std::vector<int> pack;
				_world.inventory(t, pack, true);
				for (int i : pack)
					_world.deleteObject(i);
			}
		}
		_spellQuiet = true;
		dissolve();
		return true;
	}
	case 73: // X-ray (spell_xray): the map shows through the walls for 100 redraws (word_3DE38), then "Done"
		_xray = 100;
		message("\nDone\n");
		_spellQuiet = true;
		return true;
	case 66: { // Insect Swarm (sub_2458F): eight swarms (0x157) of the caster's side, each put on the first of eight random squares within five of the party that it may enter (else it is let go), worktype 8
		for (int swarm = 0; swarm < 8; ++swarm)
			for (int tries = 0; tries < 8; ++tries) {
				int sx = x + (int)(_rng.next() % 11) - 5, sy = y + (int)(_rng.next() % 11) - 5;
				MoveRules rules;
				rules.partyMayShuffle = false;
				if (!_movement.check(sx, sy, z, _leaderObject, rules).passable)
					continue;
				int made = _creatures.spawn(0x157, 8, sx, sy, z);
				if (made >= 0)
					a.status[made] = (uint8_t)((a.status[made] & 0x9F) | (a.status[caster] & 0x60));
				break;
			}
		message("\nSuccess\n");
		return true;
	}
	case 53: { // Locate: where the party is, as the sextant says it
		int sx = z ? x * 4 : x, sy = z ? y * 4 : y;
		int lat = (sy - 360) >> 3, lon = (sx - 304) >> 3;
		message(std::to_string(std::abs(lat)) + "{" + (lat > 0 ? "S" : "N") + ", " + std::to_string(std::abs(lon)) + "{" + (lon > 0 ? "E\n" : "W\n"));
		return true;
	}
	case 1:   // Detect Magic
	case 2:   // Detect Trap
	case 22:  // Trap
	case 23:  // Unlock Magic
	case 24:  // Untrap
	case 36: { // Lock (sub_22EB4): the object chosen is named ("nothing" when there is none, then "No effect"); the result codes of the original are 0 "Success", 1 "Failed", 2 "No effect", 0xFF said already
		_spellQuiet = true;
		if (object < 0) {
			message("nothing\n\nNo effect\n");
			return true;
		}
		World::Obj &o = _world.objects[object];
		message(Describe::object(_world, o) + "\n");
		int type = o.type;
		bool door = type >= 0x129 && type <= 0x12C; // sub_21B69
		// the trap objects (0x151) and charges (0x150) inside a container (sub_19D00 / sub_19D59 walk its contents)
		auto child = [&](int ctype, int quality) {
			for (size_t i = 0; i < _world.objects.size(); ++i) {
				const World::Obj &c = _world.objects[i];
				if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == object && c.type == ctype && (quality == 0 || c.quality == quality))
					return (int)i;
			}
			return -1;
		};
		int result = 0;
		switch (index) {
		case 1: { // sub_210C6: the tile is on the list of magical ones
			static const uint16_t MAGICAL[78] = {0x207, 0x20f, 0x216, 0x22f, 0x232, 0x235, 0x238, 0x239, 0x23d, 0x248, 0x249, 0x24a, 0x24b, 0x24c, 0x24d, 0x24e, 0x24f, 0x251, 0x252,
												 0x253, 0x255, 0x256, 0x257, 0x25a, 0x25b, 0x25c, 0x25d, 0x25f, 0x26e, 0x2b6, 0x31e, 0x31f, 0x326, 0x368, 0x369, 0x36a, 0x36b, 0x36c,
												 0x36d, 0x36e, 0x36f, 0x37d, 0x37e, 0x37f, 0x3a8, 0x3a9, 0x3aa, 0x3ab, 0x3ac, 0x3ad, 0x3ae, 0x3af, 0x3fd, 0x3fe, 0x40c, 0x40d, 0x40e,
												 0x40f, 0x41c, 0x41d, 0x41e, 0x41f, 0x42c, 0x42d, 0x42e, 0x42f, 0x43c, 0x43d, 0x43e, 0x43f, 0x484, 0x485, 0x48e, 0x48f, 0x6d0, 0x6d1,
												 0x6d2, 0x6d3};
			int tile = _world.baseTile.firstTile[type] + o.frame;
			int kind = 0;
			for (uint16_t m : MAGICAL)
				if (m == tile)
					kind = 1;
			if (!kind) {
				int c = child(0x150, 0);
				if (c >= 0) {
					const Magic::SpellInfo *charge = Magic::byIndex(_world.objects[c].quality);
					message(std::string("\nIt shows a charge of ") + (charge ? charge->name : "?") + ".\n");
					kind = 2;
				}
			}
			static const char *const POTION[8] = {"an awaken", "a cure", "a heal", "a poison", "a sleep", "a protection", "an invisibility", "an xray vision"};
			if (!kind)
				message("\nIt's not magical.\n");
			else if (kind == 1)
				message(type == 0x113 ? std::string("\nIt's ") + POTION[o.frame & 7] + " potion.\n" : std::string("\nIt's magical.\n"));
			result = 0xFF;
			break;
		}
		case 2: { // a roll of 1-30 below the caster's intelligence finds a trap if there is one
			bool found = 1 + (int)(_rng.next() % 30) < _combat.adjustedIntelligence(caster) && child(0x151, 0) >= 0;
			message(found ? "\nIt's trapped.\n" : "\nNo trap\n");
			result = 0xFF;
			break;
		}
		case 22: // a chest or a door that has no such trap yet gets one (quality 0x16 = the spell)
			if (!door && type != 0x62) {
				result = 2;
			} else if (child(0x151, 0x16) >= 0) {
				result = 2;
			} else {
				World::Obj t;
				t.status = (uint8_t)((ObjRecord::IN_CONTAINER) | 0);
				t.x = t.y = 0;
				t.z = 0;
				t.type = 0x151;
				t.frame = 0;
				t.quantity = 1;
				t.quality = 0x16;
				t.actor = -1;
				t.parent = object;
				_world.objects.push_back(t);
			}
			break;
		case 24: { // takes such a trap away again
			int c = (door || type == 0x62) ? child(0x151, 0x16) : -1;
			if (c < 0)
				result = 2;
			else
				_world.deleteObject(c);
			break;
		}
		case 23: // a magically locked door (frame bits 0xC) or chest (frame 3) opens
			if (door && (o.frame & 0x0C) == 0x0C) {
				useKeyOnDoor(object, false, false, true);
				result = 0xFF;
			} else if (type == 0x62 && o.frame == 3) {
				useChest(object, false, false, true);
				result = 0xFF;
			} else {
				result = 2;
			}
			break;
		default: // Lock: any door, or a chest
			if (door) {
				useKeyOnDoor(object, false, true, false);
				result = 0xFF;
			} else if (type == 0x62) {
				useChest(object, false, true, false);
				result = 0xFF;
			} else {
				result = 2;
			}
			break;
		}
		if (result == 0)
			message("\nSuccess\n");
		else if (result == 2)
			message("\nNo effect\n");
		return true;
	}
	default:
		return false;
	}
}

} // namespace Ultima6
} // namespace Ultima6
