#include "ultima6/combat.h"
#include "ultima6/flight.h"

#include "files/converse.h"
#include "ultima6/describe.h"
#include "ultima6/game_tables.h"
#include "ultima6/movement.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cstdio>

namespace Ultima6 {
namespace Ultima6 {

#include "ultima6/combat_tables.inc"

enum { OBJ_BLOOD = 338, OBJ_DEAD_BODY = 339, OBJ_LORD_BRITISH = 409 };

const CreatureStats *u6CreatureTable(int &count) {
	count = (int)(sizeof(CREATURES) / sizeof(CREATURES[0]));
	return CREATURES;
}

const CreatureStats *Combat::stats(int type) {
	const GameTables &t = activeTables();
	for (int i = 0; i < t.creatureCount; ++i)
		if (t.creatures[i].type == type)
			return &t.creatures[i];
	return nullptr;
}

void u6WeaponTables(GameTables &t) {
	for (const auto &w : WEAPON_DAMAGE)
		t.damage.push_back(TypeValue{w.type, w.damage});
	for (const auto &r : WEAPON_RANGE)
		t.range.push_back(TypeValue{r.type, r.range});
	for (const auto &a : ARMOUR)
		t.armour.push_back(TypeValue{a.type, a.armour});
}

int Combat::weaponDamageOf(int type) {
	for (const TypeValue &w : activeTables().damage)
		if (w.type == type)
			return w.value;
	return -1;
}

// sub_26D19: an actor that is held (movement flag 0x10, dragged under) gets one chance in its turn: a party member cries "ARGH!"; a roll of 1 to 30 below its (adjusted) strength and it is
// "regurgitated!" and free (and goes on with its turn), else the hold does 1 to 15 damage (from the Avatar) and the turn and the moves are lost.
bool Combat::dragStruggle(int actor) {
	ObjList &a = _world.actors;
	if (actor >= ObjList::ACTORS || !(a.movementFlags[actor] & 0x10))
		return false;
	if (a.worktype[actor] == 2)
		_scroll.print("\n" + nameOf(actor) + ":\n>ARGH!\n");
	if (roll(1, 30) < adjustedStrength(actor)) {
		if (onSfx)
			onSfx(0xA, 0);
		_scroll.print(nameOf(actor) + " regurgitated!\n");
		a.movementFlags[actor] &= ~0x10;
		return false;
	}
	applyDamage(1, actor, roll(1, 15));
	a.moves[actor] = 0;
	return true;
}

int Combat::distance(int dx, int dy) {
	static const uint8_t DIST[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {1, 1, 2, 3, 4, 5, 6, 7}, {2, 2, 2, 3, 4, 5, 6, 7}, {3, 3, 3, 4, 5, 6, 7, 7},
									   {4, 4, 4, 5, 6, 7, 7, 8}, {5, 5, 5, 6, 7, 7, 8, 8}, {6, 6, 6, 7, 7, 8, 8, 8}, {7, 7, 7, 7, 8, 8, 8, 8}};
	return dx < 8 && dy < 8 ? DIST[dx][dy] : 8;
}

int Combat::rangeOf(int type) {
	for (const TypeValue &r : activeTables().range)
		if (r.type == type)
			return r.value;
	return 1;
}

int Combat::mdAmmo(int weapon) {
	switch (weapon) {
	case 0x30:
		return 0x40;
	case 0x2F:
		return 0x3F;
	case 0x29:
	case 0x2A:
		return 0x39;
	case 0x2E:
		return 0x3C;
	case 0x2C:
		return 0x3B;
	case 0x2B:
		return 0x3A;
	default:
		return 0;
	}
}

int Combat::seAmmo(int weapon) {
	switch (weapon) {
	case 0x1F:
		return 0x2D;
	case 0x28:
		return 0x29;
	case 0x20:
		return 0x24;
	case 0x25:
		return 0x1A;
	default:
		return 0;
	}
}

int Combat::armourOf(int type) {
	for (const TypeValue &a : activeTables().armour)
		if (a.type == type)
			return a.value;
	return 0;
}

int Combat::weaponType(int actor) const {
	std::vector<int> inv;
	_world.inventory(actor, inv, false);
	int best = -1, bestDamage = -1;
	for (int i : inv) {
		const World::Obj &o = _world.objects[i];
		if (o.location() != ObjRecord::READIED)
			continue;
		int d = weaponDamageOf(o.type);
		if (d > bestDamage) {
			bestDamage = d;
			best = o.type;
		}
	}
	if (best >= 0)
		return best;
	int k = _world.actorObject(actor);
	return k >= 0 ? _world.objects[k].type : 0;
}

int Combat::chooseWeapon(int attacker, int target) {
	int range = 9;
	int ka = _world.actorObject(attacker), kd = target >= 0 ? _world.actorObject(target) : -1;
	if (ka >= 0 && kd >= 0) {
		int dx = std::abs((int)_world.objects[ka].x - (int)_world.objects[kd].x), dy = std::abs((int)_world.objects[ka].y - (int)_world.objects[kd].y);
		range = dx < 8 && dy < 8 ? distance(dx, dy) : 9; // sub_2DBDE
	}
	std::vector<int> inv;
	_world.inventory(attacker, inv, false);
	int best = -1, bestDamage = 0;
	for (int i : inv) {
		const World::Obj &o = _world.objects[i];
		if (o.location() != ObjRecord::READIED)
			continue;
		if (_world.game == GameId::Ultima6 && (o.type == 0x39 || o.type == 0x150)) {
			if (roll(0, 3) == 0 && !(noMagic && noMagic()) && roll(0, o.quality) < 16)
				return i;
		}
		int d = weaponDamageOf(o.type);
		if (d > bestDamage && rangeOf(o.type) >= range) {
			bestDamage = d;
			best = i;
		}
	}
	return best;
}

int Combat::typeOfWeapon(int attacker, int weaponObj) const {
	if (weaponObj >= 0)
		return _world.objects[weaponObj].type;
	int k = _world.actorObject(attacker);
	return k >= 0 ? _world.objects[k].type : 0;
}

int Combat::weaponType(int actor, int distance) const {
	std::vector<int> inv;
	_world.inventory(actor, inv, false);
	int best = -1, bestDamage = -1;
	for (int i : inv) {
		const World::Obj &o = _world.objects[i];
		if (o.location() != ObjRecord::READIED || rangeOf(o.type) < distance)
			continue;
		int d = weaponDamageOf(o.type);
		if (d > bestDamage) {
			bestDamage = d;
			best = o.type;
		}
	}
	if (best >= 0)
		return best;
	int k = _world.actorObject(actor);
	return k >= 0 ? _world.objects[k].type : 0;
}

int Combat::armourClass(int actor) const {
	std::vector<int> inv;
	_world.inventory(actor, inv, false);
	int ac = 0;
	for (int i : inv)
		if (_world.objects[i].location() == ObjRecord::READIED)
			ac += armourOf(_world.objects[i].type);
	int k = _world.actorObject(actor);
	if (k >= 0 && (_world.objects[k].status & 0x40)) // cursed (sub_2B9AF)
		ac -= 3;
	if (actor >= 0 && actor < ObjList::ACTORS && (_world.actors.status[actor] & 0x01)) // protected
		ac += 3;
	return ac;
}

std::string Combat::nameOf(int actor) const {
	const ObjList &a = _world.actors;
	for (int i = 0; i < a.partySize; ++i)
		if (a.partyRoster[i] == actor && i < ObjList::PARTY_NAMES)
			return (const char *)a.partyNames[i];
	int k = _world.actorObject(actor);
	int type = k >= 0 ? _world.objects[k].type : 0;
	ConverseScript s;
	if (_world.script(actor, s)) {
		std::string n = s.name();
		std::replace(n.begin(), n.end(), '_', '.');
		return n;
	}
	return Describe::tileName(_world, _world.baseTile.firstTile[type & (BaseTile::TYPES - 1)], false);
}

// sub_2C8BF (hit check), sub_2B3D7 / sub_2B401 (adjusted strength and dexterity)
int Combat::adjustedStrength(int actor) const {
	if (actor < 0 || actor >= ObjList::ACTORS)
		return 1;
	int k = _world.actorObject(actor);
	int v = _world.actors.strength[actor];
	if (_world.game == GameId::MartianDreams) { // sub_18231: 3 less when gasping (0x40), 3 less for a member (0-15) with the first psychic power, 3 more with the bit 0x80; 1 to 30
		if (k >= 0 && (_world.objects[k].status & 0x40))
			v -= 3;
		size_t at = 0x3E + 2 * (size_t)actor; // ds:16B0 = globals[0x3E] (the globals start at ds:1672)
		if (actor <= 0x0F && at < _world.actors.globals.size() && (_world.actors.globals[at] & 0x0F))
			v -= 3;
		if (k >= 0 && (_world.objects[k].status & 0x80))
			v += 3;
		return v < 1 ? 1 : v > 0x1E ? 0x1E : v;
	}
	if (_world.game == GameId::SavageEmpire) { // adjusted_strength (sub_285A0): 3 less (not below 1) with the object status bit 0x40, and then, only then, 3 more (not above 30) with 0x80
		if (k >= 0 && (_world.objects[k].status & 0x40)) {
			v = v - 3 < 1 ? 1 : v - 3;
			if (_world.objects[k].status & 0x80)
				v = v + 3 > 0x1E ? 0x1E : v + 3;
		}
		return v;
	}
	if (k >= 0 && (_world.objects[k].status & 0x40)) // cursed
		v = v - 3 < 1 ? 1 : v - 3;
	return v;
}

int Combat::adjustedDexterity(int actor) const {
	if (actor < 0 || actor >= ObjList::ACTORS)
		return 1;
	int k = _world.actorObject(actor);
	int v = _world.actors.dexterity[actor];
	if (k >= 0 && (_world.objects[k].status & 0x40))
		v = v - 3 < 1 ? 1 : v - 3;
	if (_world.game != GameId::Ultima6 && k >= 0 && (_world.objects[k].status & 0x80)) // sub_18286 and defence_value (sub_285E0): 3 more with the bit 0x80 of the object status, not above 30
		v = v + 3 > 0x1E ? 0x1E : v + 3;
	if (_world.actors.status[actor] & 0x04) // asleep
		v = 1;
	return v;
}

int Combat::adjustedIntelligence(int actor) const {
	if (actor < 0 || actor >= ObjList::ACTORS)
		return 1;
	int k = _world.actorObject(actor);
	int v = _world.actors.intelligence[actor];
	if (k >= 0 && (_world.objects[k].status & 0x40))
		v = v - 3 < 1 ? 1 : v - 3;
	return v;
}

bool Combat::resists(int target, int caster) {
	int x = adjustedIntelligence(target) / 2 + 15 - adjustedIntelligence(caster);
	return x > roll(1, 30);
}

bool Combat::hitCheck(int attacker, int defender, int weapon) {
	int ka = _world.actorObject(attacker), kd = _world.actorObject(defender);
	if (ka < 0 || kd < 0)
		return false;
	const bool u6 = _world.game == GameId::Ultima6, se = _world.game == GameId::SavageEmpire;
	if (u6 && weapon == 48) // the glass sword never misses
		return true;
	const CreatureStats *own = stats(_world.objects[ka].type);
	const int foeType = _world.objects[kd].type;
	if (se && weapon == 0x15 && (foeType == 0x143 || foeType == 0x148)) // sub_2AF13: the weapon 0x15 against these kinds misses one time in eight
		return roll(0, 7) != 0;
	bool useStrength = false;
	if (u6) {
		useStrength = weapon == 4 || weapon == 34 || weapon == 39 || weapon == 44; // spiked helm, club, mace, two-handed hammer
	} else if (se) { // the weapons that are swung (sub_2AF13): 0x18, 0x1D, 0x22, 0x76, 0x21, 0x77, 0x5E
		useStrength = weapon == 0x18 || weapon == 0x1D || weapon == 0x22 || weapon == 0x76 || weapon == 0x21 || weapon == 0x77 || weapon == 0x5E;
	}
	if (own && weapon == _world.objects[ka].type && (!u6 ? (MovementClasses::flags(MovementClasses::classOf(weapon)) & 0x20) != 0 : (own->flags & CreatureStats::STRENGTH_BASED))) // the class flag 0x20 (sub_1A0E5, sub_2AF13): a creature's own blow
		useStrength = true;
	int atk = useStrength ? adjustedStrength(attacker) : adjustedDexterity(attacker);
	int foeDex = se && (foeType == 0x143 || foeType == 0x148) ? 20 : adjustedDexterity(defender);
	return roll(1, 30) >= (foeDex + 30 - atk) / 2; // a roll below half the difference misses
}

void Combat::die(int actor) {
	// actor_dies 19A29: what is of the class flag 0x800 (Martian Dreams) goes off where it stood once it has fallen
	int bx = 0, by = 0;
	bool bursts = false;
	if (_world.game == GameId::MartianDreams) {
		const int k = _world.actorObject(actor);
		if (k >= 0) {
			const int cls = MovementClasses::classOf(_world.objects[k].type);
			bursts = cls >= 0 && (MovementClasses::flags(cls) & 0x800);
			bx = _world.objects[k].x;
			by = _world.objects[k].y;
		}
	}
	// body_for_dead (2B6F1): what is of the class flag 0x1000 leaves nothing, and the view dissolves to the square without it
	bool vanishes = false;
	{
		const int k = _world.actorObject(actor);
		if (k >= 0) {
			const int type = _world.objects[k].type;
			const CreatureStats *cs = stats(type);
			const int flags = _world.game == GameId::SavageEmpire ? MovementClasses::flags(MovementClasses::classOf(type)) : cs ? cs->flags : 0;
			vanishes = (flags & 0x1000) != 0;
			bx = _world.objects[k].x;
			by = _world.objects[k].y;
		}
	}
	if (onDying)
		onDying(actor);
	dieInner(actor);
	if (vanishes && onVanish)
		onVanish(bx, by);
	if (onDeath)
		onDeath(actor);
	if (bursts && onBurst)
		onBurst(bx, by);
}

// body_for_dead (2B5A4): the picture a person or creature takes when it dies or lies down asleep (table ds:1A29, the type and the frame by race)
static const uint16_t BODY[][2] = {{0x16F, 0x153}, {0x16B, 0x153}, {0x173, 0x153}, {0x172, 0x553}, {0x1A8, 0xD54}, {0x17C, 0x953}, {0x17B, 0x953}, {0x183, 0xD53}, {0x17A, 0xD53},
	{0x17E, 0x1153}, {0x180, 0x1553}, {0x179, 0x1553}, {0x178, 0x1953}, {0x19A, 0x1D53}, {0x182, 0x1D53}, {0x188, 0x1D53}, {0x17D, 0x2153},
	{0x181, 0x2153}, {0x187, 0x2153}, {0x17F, 0x2153}, {0x170, 0x2553}, {0x16A, 0xD55}};

// body_for_dead for someone alive (a sleeper): what lies down takes the picture the table gives, unless its kind is of the flag 0x1000 (those leave no body); the pieces of ships and
// the like (0x19B-0x19D, 0x1AA up) keep their picture as the base one. A rearing horse (0x1AF) is put back on its feet by the horse code, not here. Savage Empire's table (sub_28764) is its own.
void Combat::lieDown(int actor) {
	int k = _world.actorObject(actor);
	if (k < 0 || _world.game == GameId::SavageEmpire)
		return;
	World::Obj &o = _world.objects[k];
	int type = o.type;
	if (type == 0x1AF)
		return;
	if (type == 0x19B || type >= 0x1AA || type == 0x19D || type == 0x19C)
		_world.actors.baseObjFrame[actor] = (uint16_t)(o.type | (o.frame << 10));
	const CreatureStats *own = stats(type);
	if (own && (own->flags & 0x1000))
		return;
	for (const auto &row : BODY)
		if (row[0] == type && type != 0x1AE) {
			o.type = row[1] & 0x3FF;
			o.frame = (uint8_t)(row[1] >> 10);
			return;
		}
}

// wake_sleeper (2C20F): the one noticed (movement flag 8); a sleeper takes its own picture again and is awake.
void Combat::wakeSleeper(int actor) {
	ObjList &a = _world.actors;
	if (actor < 0x100)
		a.movementFlags[actor] |= 8;
	if (a.status[actor] & 4) {
		a.status[actor] &= 0xFB;
		int k = _world.actorObject(actor);
		if (k >= 0) {
			_world.objects[k].type = a.baseObjFrame[actor] & 0x3FF;
			_world.objects[k].frame = (uint8_t)(a.baseObjFrame[actor] >> 10);
		}
	}
}

// the table at ds:0EA3 of Savage Empire (become_corpse): the object word (type and frame) a creature lies as, dead or asleep; -1 for none
int Combat::seBodyWord(int type) {
	static const uint16_t SE_BODY[][2] = {{0x136, 0xF9}, {0x137, 0x4F9}, {0x138, 0x8F9}, {0x139, 0xCF9}, {0x13A, 0x10F9}, {0x13B, 0x14F9}, {0x13C, 0x18F9}, {0x13E, 0x1CF9}, {0x140, 0x20F9},
										  {0x141, 0x24F9}, {0x142, 0x28F9}, {0x143, 0x2CF9}, {0x144, 0x30F9}, {0x145, 0x34F9}, {0x146, 0x38F9}, {0x13D, 0x3CF9}, {0x11B, 0x518}, {0x11C, 0xD18},
										  {0x120, 0x1918}, {0x121, 0x2118}, {0x126, 0x3518}, {0x128, 0x5518}, {0x129, 0x5D18}, {0x12D, 0x6518}, {0x12F, 0x6D18}, {0x131, 0x7918}, {0x147, 0x8518},
										  {0x14A, 0x8D18}, {0x14B, 0x9518}, {0x14C, 0x9D18}, {0x14D, 0xA518}, {0x14E, 0xAD18}, {0x14F, 0xB518}, {0x150, 0xB918}, {0x151, 0xBD18}, {0x12B, 0x6B}};
	for (const auto &row : SE_BODY)
		if (row[0] == type)
			return row[1];
	return -1;
}

void Combat::dieInner(int actor) {
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	World::Obj body = _world.objects[k];
	std::vector<int> inv;
	_world.inventory(actor, inv, false);
	_world.actors.hp[actor] = 0;
	_world.actors.worktype[actor] = 0;
	_world.actors.status[actor] |= 0x10; // dead
	if (actor == 1 || (actor == 0 && _world.game == GameId::MartianDreams))
		return; // the Avatar's death (and the dream body's) is handled by the game
	// what the dead become (sub_2B5A4): people turn into a body (type 0x153, its frame by race, table ds:1A29); creatures flagged 0x800 or 0x1000 vanish; the rest stay as they are
	// APPROX(16): the original changes the actor's own object (its carried things stay with the actor); here a body object stands in its place and takes the things (or they are laid on the square for those that vanish)
	// Savage Empire (sub_28764, the table at ds:0EA3): the people 0x136-0x146 become a body 0xF9 whose frame is the kind, the animals a carcass 0x118, a 0x12B a 0x6B
	const bool se = _world.game == GameId::SavageEmpire;
	const CreatureStats *own = stats(body.type);
	int cflags = se ? MovementClasses::flags(MovementClasses::classOf(body.type)) : own ? own->flags : 0;
	int word = -1;
	if (se) {
		word = seBodyWord(body.type);
	} else {
		for (const auto &row : BODY)
			if (row[0] == body.type)
				word = row[1];
	}
	World::Obj corpse;
	corpse.status = 0;
	corpse.x = body.x;
	corpse.y = body.y;
	corpse.z = body.z;
	corpse.actor = -1;
	corpse.parent = -1;
	corpse.quantity = 1;
	corpse.quality = (uint8_t)actor; // whose body it is (APPROX(56): the original's link is not traced)
	bool leaveBody = true;
	if (word >= 0 && !(cflags & 0x1000)) {
		corpse.type = (uint16_t)(word & 0x3FF);
		corpse.frame = (uint8_t)(word >> 10);
	} else if (cflags & (0x800 | 0x1000)) {
		leaveBody = false;
	} else {
		corpse.type = body.type;
		corpse.frame = body.frame;
	}
	if (!se && (cflags & 0x2000)) {
		World::Obj blood = corpse;
		blood.type = 0x152;
		blood.frame = (uint8_t)(_rng.next() % 3);
		blood.quality = 0;
		blood.status = 0x20;
		_world.objects.push_back(blood);
		_world.addToMap((int)_world.objects.size() - 1);
	}
	int c = -1;
	if (leaveBody) {
		_world.objects.push_back(corpse);
		c = (int)_world.objects.size() - 1;
		_world.addToMap(c);
	}
	for (int i : inv) {
		World::Obj &o = _world.objects[i];
		if (c >= 0) {
			o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER);
			o.parent = c;
		} else {
			o.status = (uint8_t)(o.status & ~ObjRecord::LOCATION_MASK);
			o.x = body.x;
			o.y = body.y;
			o.z = body.z;
			o.parent = -1;
			_world.addToMap(i);
		}
	}
	// leave the party
	ObjList &a = _world.actors;
	for (int i = 1; i < a.partySize; ++i) { // the leader stays in the roster (sub_2C2E5 2C4AC)
		if (a.partyRoster[i] == actor) {
			for (int j = i; j + 1 < a.partySize; ++j) {
				a.partyRoster[j] = a.partyRoster[j + 1];
				std::copy(a.partyNames[j + 1], a.partyNames[j + 1] + ObjList::NAME_SIZE, a.partyNames[j]);
			}
			--a.partySize;
			break;
		}
	}
	if (!leaveBody && !se && _world.game == GameId::Ultima6 && body.type == 0x19D)
		_world.moveSerpentPieces(k, body.x, body.y, true);
	if (!leaveBody && !se && _world.game == GameId::Ultima6 && (body.type == 0x176 || body.type == 0x19B || body.type >= 0x1AA))
		_world.moveParts(k, body.x, body.y, true); // consume_one: the pieces of what vanishes go with it
	_world.deleteObject(k);
	if (!se && _world.game == GameId::Ultima6 && body.type == 0x177)
		_world.updateSlimeFrames(); // consume_one / body_for_dead: the slimes next to it lose their joint
}

bool Combat::attack(int attacker, int defender) {
	return attackWith(attacker, defender, weaponType(attacker));
}

// perform_attack 2D2F8-2D376: a weapon is a missile when the target is not next to the attacker, or when it is one of the throwing and shooting weapons (the morning star 0x28 and the
// halberd 0x2F reach two squares but are not missiles)
bool Combat::isMissile(int attacker, int defender, int weapon) const {
	int ka = _world.actorObject(attacker), kd = _world.actorObject(defender);
	if (ka < 0 || kd < 0)
		return false;
	return flies(weapon, (int)_world.objects[kd].x - (int)_world.objects[ka].x, (int)_world.objects[kd].y - (int)_world.objects[ka].y);
}

bool Combat::flies(int weapon, int dx, int dy) {
	if (weapon == 0x28 || weapon == 0x2F)
		return false;
	static const int MISSILES[] = {0x21, 0x25, 0x29, 0x2A, 0x31, 0x32, 0x53, 0x5B, 0x4F, 0x50};
	bool missile = std::abs(dx) > 1 || std::abs(dy) > 1;
	for (int m : MISSILES)
		missile |= weapon == m;
	return missile;
}

// sub_2BA3E: who stops an actor from shooting. An actor going about its own affairs (worktype 2 to 15) that remembers who last struck it (objlist +0x18F1) and has that one next to it,
// alive, awake, free to move and not stopped by time (during Time Stop only if of the party) cannot fire a missile: "<name> interferes!". -1 if nobody does.
int Combat::interferer(int attacker, bool timeStopped) const {
	const ObjList &a = _world.actors;
	if (attacker >= 0x100 || a.worktype[attacker] <= 1 || a.worktype[attacker] >= 0x10)
		return -1;
	int opp = a.unknown18f1[attacker];
	if (opp == attacker)
		return -1;
	int ko = _world.actorObject(opp), ka = _world.actorObject(attacker);
	if (ko < 0 || ka < 0 || _world.objects[ko].deleted)
		return -1;
	if ((a.status[opp] & 0x16) || (a.movementFlags[opp] & 0x10))
		return -1;
	if (std::abs((int)_world.objects[ko].x - (int)_world.objects[ka].x) >= 2 || std::abs((int)_world.objects[ko].y - (int)_world.objects[ka].y) >= 2)
		return -1;
	if (timeStopped && !(a.status[opp] & 0x80))
		return -1;
	return opp;
}

// sub_2B827: whether `target` can be the target of `actor`: not invisible (but party members see each other), not held, not the hidden kind (type 0x165, tile flags3 bit 0x10)
// and on the same level
bool Combat::validTarget(int actor, int target) const {
	const ObjList &a = _world.actors;
	int ka = _world.actorObject(actor), kt = _world.actorObject(target);
	if (ka < 0 || kt < 0)
		return false;
	const World::Obj &t = _world.objects[kt];
	bool ok = !(t.status & 2);
	if ((a.status[actor] & 0x80) && !ok && target < 0x100 && (a.status[target] & 0x80))
		ok = true;
	if (target < 0x100 && (a.movementFlags[target] & 0x10))
		ok = false;
	if (t.type == 0x165 && t.frame == 0)
		ok = false;
	if (_world.flags.flags3[(_world.baseTile.firstTile[t.type] + t.frame) & (TileFlags::TILES - 1)] & 0x10)
		ok = false;
	if (_world.objects[ka].z != t.z)
		ok = false;
	return ok;
}

// sub_2B8E1: the actor on a square that `attacker` may attack (the topmost), or -1
int Combat::targetAt(int attacker, int x, int y) const {
	int ka = _world.actorObject(attacker);
	if (ka < 0)
		return -1;
	std::vector<int> here;
	_world.objectsAt(x, y, _world.objects[ka].z, here);
	for (size_t i = here.size(); i-- > 0;) {
		const World::Obj &o = _world.objects[here[i]];
		if (o.actor >= 0 && !o.deleted && validTarget(attacker, o.actor))
			return o.actor;
	}
	return -1;
}

// perform_attack (2D18B-2D7AD) for the blows with a weapon (the casting of the spell charges 0x150 and 0x39 is not done), with sub_2BB89 for the missiles. The weapon hits or misses
// the one aimed at (hitCheck). A missile that misses lands up to one square off (a number from -1 to 1 added to each coordinate), on whoever stands there; a missile that is
// stopped on its way (World::boltPath, reaching as far as the weapon does) lands on the last square it crossed. A missile that went astray hits (with another check) whoever is where
// it landed. Missiles use up their things: a bow an arrow, a crossbow a bolt (the triple crossbow three), a thrown flask of oil is gone and sets a fire (0x13D) where it lands unless
// the ground is impassable, a spear, axe or dagger thrown from afar is lost in whoever it hits and else lies where it landed (lost in water or lava), a wand burns out one time in a
// hundred. A hit goes through `strike` unless the weapon is the 0x5B; the half damage and the glass sword are as in perform_attack 2D6EC-2D75D.
// APPROX(18): the Zu Ylem's effect (sub_21B90) and the boomerang's flight are not done; the spell charges are cast by Creatures::performAttack
// sub_2810D (Savage Empire): the kinds 0x126, 0x11F and 0x11E (by the shape the actor was given) and the story's people 0x1F, 0x2F, 0x37, 0x21, 0x0B, 0x19 and 0x23 cannot be hurt
static bool seInvulnerable(const World &w, int actor) {
	int base = w.actors.baseObjFrame[actor] & 0x3FF;
	if (base == 0x126 || base == 0x11F || base == 0x11E)
		return true;
	return actor == 0x1F || actor == 0x2F || actor == 0x37 || actor == 0x21 || actor == 0x0B || actor == 0x19 || actor == 0x23;
}

// sub_2BB89: the three bolts of the triple crossbow, the target's square and the two beside it
static void tripleFan(int ax, int ay, int tx, int ty, int fx[3], int fy[3]) {
	static const uint8_t FAN[121] = {0x42, 0x52, 0x52, 0x52, 0x52, 0x62, 0x63, 0x63, 0x63, 0x63, 0x64, 0x41, 0x42, 0x52, 0x52, 0x52, 0x62, 0x63, 0x63, 0x63, 0x64, 0x74, 0x41, 0x41, 0x42, 0x52, 0x52, 0x62, 0x63,
									 0x63, 0x64, 0x74, 0x74, 0x41, 0x41, 0x41, 0x42, 0x52, 0x62, 0x63, 0x64, 0x74, 0x74, 0x74, 0x41, 0x41, 0x41, 0x41, 0x42, 0x62, 0x64, 0x74, 0x74, 0x74, 0x74, 0x40, 0x40, 0x40,
									 0x40, 0x40, 0x00, 0x04, 0x04, 0x04, 0x04, 0x04, 0x30, 0x30, 0x30, 0x30, 0x20, 0x26, 0x06, 0x05, 0x05, 0x05, 0x05, 0x30, 0x30, 0x30, 0x20, 0x27, 0x26, 0x16, 0x06, 0x05, 0x05,
									 0x05, 0x30, 0x30, 0x20, 0x27, 0x27, 0x26, 0x16, 0x16, 0x06, 0x05, 0x05, 0x30, 0x20, 0x27, 0x27, 0x27, 0x26, 0x16, 0x16, 0x16, 0x06, 0x05, 0x20, 0x27, 0x27, 0x27, 0x27, 0x26,
									 0x16, 0x16, 0x16, 0x16, 0x06};
	static const int DX[16] = {0, 1, 1, 1, 0, -1, -1, -1, -1, -1, 0, 1, 1, 1, 0, -1};
	static const int DY[16] = {-1, -1, 0, 1, 1, 1, 0, -1, 0x38, 2, 0x44, 2, 0x54, 2, 0x59, 2};
	int ddx = tx - ax, ddy = ty - ay;
	int dir = (ddx >= -5 && ddx <= 5 && ddy >= -5 && ddy <= 5) ? FAN[(ddy + 5) * 11 + (ddx + 5)] : 0;
	fx[0] = tx;
	fy[0] = ty;
	fx[1] = tx + DX[dir >> 4];
	fy[1] = ty + DY[dir >> 4];
	fx[2] = tx + DX[dir & 15];
	fy[2] = ty + DY[dir & 15];
}

// fire_missile 2BB89: what is drawn flying. Arrows and bolts, the two wands' own, a cannon ball, the lightning of a 0x21 and of the creatures that attack from afar; any other weapon
// flies as itself
int Combat::missileShape(int attacker, int weapon, int weaponObj) const {
	const uint16_t *first = _world.baseTile.firstTile;
	if (weapon == 0x29 || weapon == 0x36)
		return first[0x37];
	if (weapon == 0x2A || weapon == 0x32)
		return first[0x38];
	if (weapon == 0x4F)
		return 0x188;
	if (weapon == 0x50)
		return 0x189;
	if (weapon == 0x19C)
		return 0x18F;
	int held = weaponObj;
	if (held < 0) {
		std::vector<int> inv;
		_world.inventory(attacker, inv);
		for (int i : inv)
			if (_world.objects[i].type == weapon && (held < 0 || _world.objects[i].location() == ObjRecord::READIED))
				held = i;
	}
	if (weapon == 0x21 || (held < 0 && rangeOf(weapon) > 1))
		return 0x18E;
	return held < 0 ? 0 : first[_world.objects[held].type] + _world.objects[held].frame;
}

bool Combat::attackWith(int attacker, int defender, int weapon, bool commanded, int weaponObj, int atX, int atY) {
	int ka = _world.actorObject(attacker), kd = defender < 0 ? -1 : _world.actorObject(defender);
	if (ka < 0 || (defender >= 0 && kd < 0))
		return false;
	bool missile = defender >= 0 ? isMissile(attacker, defender, weapon) : flies(weapon, atX - (int)_world.objects[ka].x, atY - (int)_world.objects[ka].y);
	if (defender < 0 && !missile)
		return false; // (a swing at the air)
	// the triple crossbow (perform_attack 2D38D): it fires as many bolts as the shooter carries, three at the most, and nothing at all without any
	int bolts = 0;
	if (_world.game == GameId::Ultima6 && weapon == 0x32) {
		std::vector<int> carried;
		_world.inventory(attacker, carried);
		for (int i : carried)
			if (_world.objects[i].type == 0x38)
				bolts += _world.quantityOf(_world.objects[i]);
		if (bolts == 0)
			return false;
		bolts = std::min(bolts, 3);
	}
	if (onSwing && !missile)
		onSwing(defender);
	int ax = _world.objects[ka].x, ay = _world.objects[ka].y, az = _world.objects[ka].z;
	int tx = defender < 0 ? atX : _world.objects[kd].x, ty = defender < 0 ? atY : _world.objects[kd].y;
	int victim = defender;
	bool hit = defender >= 0 && hitCheck(attacker, defender, weapon);
	bool recheck = defender < 0; // var_10 == -1: the shot was off its aim, or had nobody to aim at
	if (!hit && missile && defender >= 0) {
		recheck = true;
		tx += roll(0, 2) - 1;
		ty += roll(0, 2) - 1;
		victim = targetAt(attacker, tx, ty);
	}
	if (missile) {
		int landX = tx, landY = ty;
		std::vector<std::pair<int, int>> path;
		int reach = std::max(rangeOf(weapon), distance(std::abs(tx - ax), std::abs(ty - ay)));
		bool arrived = _world.boltPath(az, ax, ay, tx, ty, reach, path);
		if (_world.game == GameId::Ultima6 && onFly) {
			std::vector<std::pair<int, int>> goals(1, std::make_pair(tx, ty));
			if (weapon == 0x32) {
				int fx[3], fy[3];
				tripleFan(ax, ay, tx, ty, fx, fy);
				goals.clear();
				for (int i = 0; i < bolts; ++i)
					goals.push_back(std::make_pair(fx[i], fy[i]));
			}
			const int shape = missileShape(attacker, weapon, weaponObj);
			if (shape)
				onFly(shape, 0, az, ax, ay, goals, reach);
		}
		if (!arrived) {
			recheck = true;
			landX = path.empty() ? ax : path.back().first;
			landY = path.empty() ? ay : path.back().second;
			victim = targetAt(attacker, landX, landY);
		}
		std::vector<int> inv;
		_world.inventory(attacker, inv);
		auto find = [&](int type, bool packFirst) {
			int found = -1;
			for (int i : inv)
				if (_world.objects[i].type == type && (found < 0 || (packFirst && _world.objects[i].location() == ObjRecord::IN_INVENTORY)))
					found = i;
			return found;
		};
		int ammo = _world.game == GameId::MartianDreams ? mdAmmo(weapon) : _world.game == GameId::SavageEmpire ? seAmmo(weapon) : (weapon == 0x29 || weapon == 0x36) ? 0x37 : (weapon == 0x2A || weapon == 0x32) ? 0x38 : 0;
		if (ammo)
			_world.removeFromInventory(attacker, ammo, 0, _world.game == GameId::Ultima6 && weapon == 0x32 ? 3 : 1);
		const bool u6 = _world.game == GameId::Ultima6;
		if (u6 && (weapon == 0x24 || weapon == 0x25 || weapon == 0x26)) {
			if (std::abs(tx - ax) > 1 || std::abs(ty - ay) > 1) {
				int thrown = find(weapon, true);
				if (thrown >= 0) {
					if (victim >= 0 && victim < 0x100) {
						_world.deleteObject(thrown);
					} else {
						int tile = _world.map.tile(az, landX, landY);
						std::vector<int> there;
						_world.objectsAt(landX, landY, az, there);
						uint8_t f1 = _world.flags.flags1[tile & (TileFlags::TILES - 1)];
						bool lost = (((f1 & 1) && (f1 & 2)) || (tile >= 0xFC && tile <= 0xFF)) && there.empty();
						if (lost) {
							_world.deleteObject(thrown);
						} else {
							World::Obj &d = _world.objects[thrown];
							d.status = (uint8_t)((d.status & ~ObjRecord::LOCATION_MASK) | 0x01);
							d.parent = -1;
							d.x = (uint16_t)landX;
							d.y = (uint16_t)landY;
							d.z = (uint8_t)az;
							_world.addToMap(thrown);
						}
					}
				}
			}
		} else if (u6 && weapon == 0x53) {
			_world.removeFromInventory(attacker, 0x53, 0, 1);
			uint8_t f1 = _world.flags.flags1[_world.map.tile(az, landX, landY) & (TileFlags::TILES - 1)];
			if (!(f1 & 1)) {
				World::Obj fire;
				fire.status = 0;
				fire.x = (uint16_t)landX;
				fire.y = (uint16_t)landY;
				fire.z = (uint8_t)az;
				fire.type = 0x13D;
				fire.frame = 0;
				fire.quantity = 1;
				fire.quality = 0;
				fire.actor = -1;
				fire.parent = -1;
				_world.objects.push_back(fire);
				_world.addToMap((int)_world.objects.size() - 1);
			}
		} else if (u6 && weapon == 0x5B) {
			_world.removeFromInventory(attacker, 0x5B, 0, 1);
		} else if (u6 && (weapon == 0x4F || weapon == 0x50)) {
			if (roll(1, 100) == 0x25) {
				int wand = find(weapon, false);
				if (wand >= 0)
					_world.deleteObject(wand);
				_scroll.print("A wand has vanished!\n");
			}
		}
	}
	if (recheck) {
		hit = true;
		if (victim >= 0 && victim < 0x100)
			hit = hitCheck(attacker, victim, weapon);
	}
	if (_world.game == GameId::Ultima6 && weapon == 0x32) {
		// sub_2BB89 (the fan: the table at ds:19AC, rows by the target's distance north or south of the shooter and columns by its distance east or west, gives two directions, one in each
		// nibble; the two other bolts land one square off the target in those directions, the offsets being ds:01A2 and ds:01AA) and the loop of perform_attack 2D66B-2D6D9: the first bolt
		// is the shot as it was decided, each of the others looks at its own square, rolls its own hit check (even with nobody there) and does the full damage of the weapon
		int fx[3], fy[3];
		tripleFan(ax, ay, tx, ty, fx, fy);
		int damage = weaponDamageOf(weapon);
		if (damage < 0)
			damage = 1;
		bool killedAny = false;
		int who = victim;
		bool landed = hit;
		for (int i = 0; i < bolts; ++i) {
			if (i > 0) {
				who = targetAt(attacker, fx[i], fy[i]);
				landed = who >= 0 ? hitCheck(attacker, who, weapon) : (roll(1, 30), false); // (the original rolls with nobody there too)
			}
			if (landed && who >= 0 && who != attacker && _world.actorObject(who) >= 0)
				killedAny |= strike(attacker, who, damage, commanded);
		}
		return killedAny;
	}
	// perform_attack 2D75D: the boomerang flies back from where it was aimed, whatever it did there
	struct Return {
		std::function<void()> fly;
		~Return() {
			if (fly)
				fly();
		}
	} comesBack;
	if (_world.game == GameId::Ultima6 && weapon == 0x31 && onFly) {
		const int shape = _world.baseTile.firstTile[0x31];
		comesBack.fly = [=]() { onFly(shape, FLIGHT_RETURN, az, tx, ty, std::vector<std::pair<int, int>>(1, std::make_pair(ax, ay)), 100); };
	}
	if (!hit || victim < 0)
		return false;
	int kv = _world.actorObject(victim);
	if (kv < 0)
		return false;
	int maxDamage = weaponDamageOf(weapon);
	if (maxDamage < 0) {
		const CreatureStats *own = stats(weapon);
		maxDamage = own ? own->dmg : 1;
	}
	// perform_attack 2D6EC-2D75D: what is hit by a kind of creature with movement flag 0x80 takes half (rounded up) from every weapon but the glass sword, the triple crossbow and the
	// magic bow; the 0x5B does no harm at all; a glass sword that hits shatters
	bool killed = false;
	if (victim != attacker) {
		int cls = MovementClasses::classOf(_world.objects[kv].type);
		const bool u6 = _world.game == GameId::Ultima6;
		if (u6 && cls >= 0 && (MovementClasses::flags(cls) & 0x80) && weapon != 0x30 && weapon != 0x32 && weapon != 0x36)
			maxDamage = (maxDamage + 1) >> 1;
		if (_world.game == GameId::SavageEmpire && weapon == 1) { // the spear of Shamap (attack_with_weapon): it kills what it hits (a 0x126 only falls asleep) and is a plain spear (0x1A) afterwards
			std::vector<int> held;
			_world.inventory(attacker, held, false);
			for (int i : held)
				if (_world.objects[i].type == 1 && _world.objects[i].location() == ObjRecord::READIED) {
					_world.objects[i].type = 0x1A;
					_world.objects[i].frame = 0;
					_world.objects[i].quantity = 1;
					break;
				}
			if (_world.objects[kv].type == 0x126) {
				_world.actors.status[victim] |= 0x04;
				return false;
			}
			return applyDamage(attacker, victim, _world.actors.hp[victim]);
		}
		if (_world.game == GameId::SavageEmpire && weapon == 0x20 && roll(0, 1) != 0 && !(_world.actors.status[victim] & 1) && !seInvulnerable(_world, victim)) { // the blowgun's poisoned dart: it poisons one time in two (not the protected)
			_scroll.print(nameOf(victim) + " poisoned!\n");
			_world.actors.status[victim] |= 0x08;
			return false;
		}
		if (!u6 || weapon != 0x5B)
			killed = strike(attacker, victim, maxDamage, commanded);
		if (u6 && weapon == 0x30) {
			_scroll.print("Thy sword hath shattered!\n");
			std::vector<int> held;
			_world.inventory(attacker, held, false);
			for (int i : held)
				if (_world.objects[i].type == 0x30 && _world.objects[i].location() == ObjRecord::READIED) {
					_world.deleteObject(i);
					break;
				}
		}
	}
	return killed;
}

// sub_2B9AF the armour class (what is worn, less 3 for a cursed wearer and plus 3 for a protected one) is armourClass; sub_2CD10 is this: the damage rolled from 1 to the most the blow can do
// (a blow of 255 or 1 is as it is), less a number from 1 to the armour class; nothing left and the target wakes up and is "grazed". Else a target that is busy with its own affairs (worktype
// 2 to 15) next to its attacker remembers who it was (objlist +0x18F1), the damage is dealt (applyDamage), and `commanded` (a command of the player, the target the one he chose)
// makes a person who is on no side react (sub_2CC0E): yelling for help, fighting back (worktype 0x9B) or taking a side. The kind of creature that struck adds its own effects:
// movement class 8 drags the victim under (movement flag 0x10), class 0 (the acid slug) dissolves a piece of armour, class 0x17 robs one of its food, and the poisonous (flag 0x40) poison it one
// time in four ("poisoned!").
// react_to_attack (sub_2CC0E): somebody who is on no side and not of the party answers a hurt: a person of the town cries for help when the one who steers did it (and the guards come), an
// idle one turns to fight (worktype 0x9B), another takes a side against the attacker (0x40, or 0x60 against the good), a creature of the temporary ones goes to fight (worktype 8)
void Combat::reactToAttack(int attacker, int target, int damage) {
	ObjList &a = _world.actors;
	int kt = _world.actorObject(target);
	if (_world.game != GameId::Ultima6 || target >= 0x100 || kt < 0 || (a.status[target] & 0xE0))
		return;
	int cls = MovementClasses::classOf(_world.objects[kt].type);
	if (a.worktype[attacker] == 2 && cls >= 0 && (MovementClasses::flags(cls) & 0x4000) && damage > 0) {
		_scroll.print(nameOf(target) + " yells for help!\n");
		alertTownspeople();
	}
	if (a.worktype[target] >= 0x80) {
		if (a.worktype[attacker] == 2) {
			if (_world.objects[kt].type == 0x188) {
				_world.objects[kt].type = a.baseObjFrame[target] & 0x3FF;
				_world.objects[kt].frame = (uint8_t)(a.baseObjFrame[target] >> 10);
			}
			a.worktype[target] = 0x9B;
		}
	} else {
		a.status[target] = (uint8_t)((a.status[target] & 0x9F) | ((a.status[attacker] & 0x60) == 0x40 ? 0x60 : 0x40));
		if (target >= 0xE0)
			a.worktype[target] = 8;
	}
}

bool Combat::strike(int attacker, int target, int damage, bool commanded) {
	ObjList &a = _world.actors;
	int kt = _world.actorObject(target), ka = _world.actorObject(attacker);
	if (kt < 0 || ka < 0)
		return false;
	std::string name = nameOf(target);
	const bool u6 = _world.game == GameId::Ultima6; // the effects below are Ultima VI's (the spin-offs' own strike is sub_2B234 / sub_1A45C: armour, grazed, poison)
	if (u6 && _world.objects[ka].type == 0x165 && _world.objects[ka].frame == 0)
		_world.objects[ka].frame = 1;
	if (damage == -1)
		damage = 1;
	else if (damage > 1 && damage < 255)
		damage = roll(1, damage);
	int ac = target < 0x100 ? armourClass(target) : 0;
	if (ac > 0 && damage < 255)
		damage -= roll(1, ac);
	bool killed = false;
	if (damage <= 0) {
		if (a.status[target] & 0x04) { // sub_2C20F: a sleeper wakes
			if (onSfx)
				onSfx(4, 0);
			a.status[target] &= ~0x04;
			_world.objects[kt].type = a.baseObjFrame[target] & 0x3FF;
			_world.objects[kt].frame = (uint8_t)(a.baseObjFrame[target] >> 10);
		}
		_scroll.print(name + " grazed.\n");
	} else {
		if (target < 0x100 && a.worktype[target] > 1 && a.worktype[target] < 0x10 && std::abs((int)_world.objects[kt].x - (int)_world.objects[ka].x) < 2 &&
			std::abs((int)_world.objects[kt].y - (int)_world.objects[ka].y) < 2)
			a.unknown18f1[target] = (uint8_t)attacker;
		killed = applyDamage(attacker, target, damage);
	}
	if (target >= 0x100)
		return killed;
	// sub_2CC0E: a person on no side, not of the party, answers a blow of the one who is steering
	if (u6 && commanded)
		reactToAttack(attacker, target, damage);
	if (killed || a.hp[target] == 0)
		return killed;
	// the effects of the kind of creature that struck
	int cls = MovementClasses::classOf(_world.objects[ka].type);
	auto pick = [&](int mode) { // sub_2CA89: one of the pieces of armour (mode 0) or foods (mode 1) the target carries, by chance
		static const int ARMOUR_PIECES[] = {2, 3, 4, 5, 7, 0xA, 0xB, 0xC, 0xD, 0xF, 0x13, 0x14, 0x15, 0x16, 0x23, 0x26, 0};
		static const int FOODS[] = {0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x87, 0xD1, 0xD2, 0xD3, 0};
		const int *list = mode ? FOODS : ARMOUR_PIECES;
		std::vector<int> inv;
		_world.inventory(target, inv, false);
		int found = -1;
		for (int i : inv) {
			bool match = false;
			for (int n = 0; list[n]; ++n)
				match |= _world.objects[i].type == list[n];
			if (match && (found < 0 || roll(0, 1) != 0))
				found = i;
		}
		return found;
	};
	if (u6 && cls == 8) {
		if (onSfx)
			onSfx(9, 0);
		_scroll.print(name + " dragged under!\n");
		a.movementFlags[target] |= 0x10;
	}
	if (u6 && cls == 0) {
		int item = pick(0);
		if (item >= 0) {
			if (onSfx)
				onSfx(0xB, 0);
			_scroll.print("A slug dissolves " + name + "'s " + Describe::tileName(_world, _world.baseTile.firstTile[_world.objects[item].type], false) + "!\n");
			_world.deleteObject(item);
		}
	}
	if (u6 && cls == 0x17) {
		int item = pick(1);
		if (item >= 0) {
			if (onSfx)
				onSfx(0xC, 0);
			_scroll.print(name + " has been robbed!\n");
			_world.deleteObject(item);
		}
	}
	if (cls >= 0 && (MovementClasses::flags(cls) & 0x40) && roll(0, 3) == 0 && (u6 || !(a.status[target] & 1))) {
		_scroll.print(name + " poisoned!\n");
		a.status[target] |= 0x08;
	}
	return killed;
}

// sub_2CAFE: karma falls by 5; every actor of the party's level that is on no side, not of the party, not dead, asleep or held: a guard (0x17E) within 32 squares comes to arrest (worktype
// 0x12); the others within 6 squares fight (0x9B) if they were at a pastime (worktype above 0x86; at a walk 0x80-0x86 they go on) or run away (0x13) if they were not on a schedule
void Combat::alertTownspeople() {
	ObjList &a = _world.actors;
	if (a.globals.size() > 8)
		a.globals[8] = (uint8_t)(a.globals[8] > 5 ? a.globals[8] - 5 : 0);
	int lk = _world.actorObject(a.partyRoster[0]);
	if (lk < 0)
		return;
	int px = _world.objects[lk].x, py = _world.objects[lk].y, pz = _world.objects[lk].z;
	for (int i = 0; i < 0x100; ++i) {
		int k = _world.actorObject(i);
		if (k < 0 || _world.objects[k].deleted || _world.objects[k].z != pz || (a.status[i] & 0x10) || (a.status[i] & 0x80) || (a.status[i] & 0x60))
			continue;
		int dist = std::max(std::abs((int)_world.objects[k].x - px), std::abs((int)_world.objects[k].y - py));
		if (_world.objects[k].type == 0x17E) {
			if (dist < 0x20)
				a.worktype[i] = 0x12;
			continue;
		}
		if (a.worktype[i] == 0x0E || a.worktype[i] == 0 || (a.status[i] & 0x16) || (a.movementFlags[i] & 0x10) || dist >= 6)
			continue;
		if (a.worktype[i] >= 0x80) {
			if (a.worktype[i] <= 0x86)
				continue;
			if (_world.objects[k].type == 0x188) {
				_world.objects[k].type = a.baseObjFrame[i] & 0x3FF;
				_world.objects[k].frame = (uint8_t)(a.baseObjFrame[i] >> 10);
			}
			a.worktype[i] = 0x9B;
		} else {
			a.worktype[i] = 0x13;
		}
	}
}

// APPROX(16): not the original's exact behaviour, see docs/approximations.md (sub_2C2E5: ships and doors take no damage)
bool Combat::applyDamage(int attacker, int defender, int damage) {
	if (beforeHurt && beforeHurt(attacker, defender))
		return false;
	int kd = _world.actorObject(defender);
	if (kd < 0)
		return false;
	ObjList &a = _world.actors;
	std::string name = nameOf(defender);
	if (_world.game == GameId::SavageEmpire && defender < 0x100 && seInvulnerable(_world, defender)) {
		a.hp[defender] = 255; // hurt_target: sub_2810D keeps these whole
		return false;
	}
	if (_world.game != GameId::MartianDreams && defender < 0x100) { // hit_flash (sub_2A181) of Savage Empire, wake_sleeper (sub_2C20F) of Ultima VI: whoever is hit is noticed (movement flag 8) and a sleeper (Savage Empire: not a 0x126) wakes and takes its own picture
		a.movementFlags[defender] |= 8;
		if ((a.status[defender] & 4) && (_world.game != GameId::SavageEmpire || (a.baseObjFrame[defender] & 0x3FF) != 0x126)) {
			a.status[defender] &= 0xFB;
			_world.objects[kd].type = a.baseObjFrame[defender] & 0x3FF;
			_world.objects[kd].frame = (uint8_t)(a.baseObjFrame[defender] >> 10);
		}
	}
	if (_world.objects[kd].type == OBJ_LORD_BRITISH) {
		a.hp[defender] = 255; // he cannot be hurt
		return false;
	}
	int type = _world.objects[kd].type;
	if (type == 0x1A7 || damage < 0)
		return false; // a balloon takes nothing
	if (type == 0x19C && onShipHit && onShipHit(defender, damage)) // the party's own ship: actor 0 takes the blow
		return false;
	if ((type == 0x19E || type == 0x19F) && a.partySize > 0) {
		// a boat that is hit passes the blow on to a random member of the party (sub_2C2E5 2C350)
		int member = a.partyRoster[a.partySize > 1 ? roll(0, a.partySize - 1) : 0];
		if (member != defender)
			return applyDamage(attacker, member, damage);
	}
	if (_world.game == GameId::Ultima6 && type == 0x19C && defender > 1 && damage >= a.hp[defender]) {
		// a ship that is sunk (sub_2C2E5 2C3A9): its pieces vanish (move_creature_pieces with 1), it becomes a raft (0x19F, frame 0) with 10 hit points and stays alive: no experience, no word
		_world.moveParts(kd, _world.objects[kd].x, _world.objects[kd].y, true);
		_world.objects[kd].type = 0x19F;
		_world.objects[kd].frame = 0;
		a.baseObjFrame[defender] = 0x19F;
		a.hp[defender] = 10;
		return false;
	}
	if (damage >= a.hp[defender]) {
		const CreatureStats *foe = stats(type);
		// sub_2C2E5 2C3FC-2C490: killing somebody who is on no side costs 5 karma; killing one of the evil side (status 0x20) earns a quarter of the sum of the creature's numbers
		const bool se = _world.game == GameId::SavageEmpire;
		if (!se && !(a.status[defender] & 0x60) && a.globals.size() > 8)
			a.globals[8] = (uint8_t)(a.globals[8] > 5 ? a.globals[8] - 5 : 0);
		if ((a.status[defender] & 0x20) && foe) {
			int gain = (foe->str + foe->dex + foe->intel + foe->hp + foe->dmg + foe->exp) / 4;
			if (se) { // kill_actor (sub_2A6AD): (the strength for a class of flag 0x20, else the dexterity) x the damage, plus (the hit points + the experience) x the dexterity, a sixteenth; the sum stops at 9999
				int base = (MovementClasses::flags(MovementClasses::classOf(type)) & 0x20) ? foe->str : foe->dex;
				gain = (base * foe->dmg + (foe->hp + foe->exp) * foe->dex) >> 4;
			}
			int sum = a.exp[attacker] + gain;
			a.exp[attacker] = (uint16_t)(se && sum > 9999 ? 9999 : sum);
		}
		die(defender);
		const char *word = " killed!\n";
		if (_world.game == GameId::MartianDreams) // sub_19300: the people "fall", the living are "killed", the machines are "destroyed"
			word = defender < 0x10 ? " falls!\n" : (MovementClasses::flags(MovementClasses::classOf(type)) & (0x4000 | 0x80)) ? " killed!\n" : " destroyed!\n";
		if (_world.game == GameId::SavageEmpire && defender < 0x10) // kill_actor: the people of the story "fall", the rest are "killed"
			word = " falls!\n";
		_scroll.print(name + word);
		return true;
	}
	a.hp[defender] = (uint8_t)(a.hp[defender] - damage);
	if (a.worktype[defender] == 9)
		a.worktype[defender] = 8;
	if (onHurt)
		onHurt(defender);
	// how badly hurt: the quarters of the maximum hit points
	int most = _world.game == GameId::Ultima6 ? std::max(1, std::min(255, a.level[defender] * 30)) : ActorStats::maxHealth(_world, defender); // (the spin-offs' maximum, sub_2872A for Savage Empire)
	int quarter = (a.hp[defender] * 4) / most;
	if (quarter < 4) {
		std::string s = name + " "; // sub_2C97F: "`%s " then "critical!" or "heavily|lightly|barely wounded."
		if (quarter == 0) {
			s += "critical!\n";
			int wt = a.worktype[defender];
			// target_answers (sub_2B042): a person of some wits (an adjusted intelligence of 5 or more) near death flees (worktype 7) unless it is a fighter's own kind of worktype (6, 0xE, 2, 1, 0)
			if (_world.game == GameId::SavageEmpire && adjustedIntelligence(defender) >= 5 && wt != 6 && wt != 0xE && wt != 2 && wt != 1 && wt != 0)
				a.worktype[defender] = 7;
		} else
			s += std::string(quarter == 1 ? "heavily" : quarter == 2 ? "lightly" : "barely") + " wounded.\n";
		_scroll.print(s);
	}
	return false;
}

// sub_28E5B: what a blow at a square meets: the first living actor there (the topmost), else the topmost thing; its object index, -1 when the square is empty. `victim` is the actor, -1 for a thing.
int Combat::seTargetObject(int attacker, int x, int y, int &victim) const {
	victim = -1;
	int ka = _world.actorObject(attacker);
	if (ka < 0)
		return -1;
	std::vector<int> here;
	_world.objectsAt(x, y, _world.objects[ka].z, here);
	int thing = -1;
	for (size_t i = here.size(); i-- > 0;) {
		const World::Obj &o = _world.objects[here[i]];
		if (o.deleted)
			continue;
		if (o.actor >= 0 && o.actor < 0x100) {
			if (!(_world.actors.status[o.actor] & 0x10)) {
				victim = o.actor;
				return here[i];
			}
		} else if (thing < 0) {
			thing = here[i];
		}
	}
	return thing;
}

// sub_2F4CD: whether something that lands on the square is lost: the terrain is water (tiles 0xF-0x1B, 0xAA, 0xAB, sub_2E61C) or one of the 68 of the table at ds:0F80 (sub_29071), or
// impassable (flags 1 and 2), and nothing at all lies there
bool Combat::seLostAt(int z, int x, int y) const {
	static const uint16_t HOLES[68] = {0x5,  0x6,  0x8,  0x9,  0xa,  0xb,  0xd,  0xe,  0x1e, 0x31, 0x32, 0x35, 0x36, 0x37, 0x3d, 0x3e, 0x3f, 0x62, 0x63, 0x64, 0x65, 0x67, 0x68, 0x69, 0x70, 0x71, 0x73, 0x74, 0x75, 0x76,
									   0x77, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 0x80, 0x83, 0x84, 0x85, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 0x93, 0x94, 0x96, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6,
									   0xd7, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf};
	int tile = _world.map.tile(z, x, y) & 0xFF;
	int f1 = _world.flags.flags1[tile & (TileFlags::TILES - 1)];
	bool pit = (f1 & 1) && (f1 & 2);
	if (!pit) {
		pit = (tile >= 0xF && tile <= 0x1B) || tile == 0xAA || tile == 0xAB;
		for (uint16_t h : HOLES)
			pit |= h == tile;
	}
	if (!pit)
		return false;
	std::vector<int> there;
	_world.objectsAt(x, y, z, there);
	for (int i : there)
		if (!_world.objects[i].deleted)
			return false;
	return true;
}

// Savage Empire's attack_with_weapon (sub_2B47D) with the flight and the leavings of sub_29B5A. A blow at a square: what stands there is found (a person, else a thing); the black staff (0x15) is
// charged (quality 1) against the kinds 0x143 and 0x148; beyond the weapon's reach 2 is the answer ("Out of range!"); a web is struck only by the lit torch (0xD1) or a grenade (0x89, 0x8A), a tree
// (0x107) only by the fire axe (0x76) or a grenade, else 3 ("Not possible."); the weapons that want ammunition do nothing without it (a flintlock that is not loaded either). The weapons that shoot or
// throw, and every blow from more than a square off, fly: the path stops at the first thing that stops a missile (World::boltPath) and what is there takes the blow. What a missile leaves: the bow's
// arrow (0x2D), the sling's stone (0x29), the blowgun's dart (0x24) are used up (a stack loses one); the thrown spear (0x25) lands as the last of its stack (lost in water or a pit); the spear (1, 0x1A),
// the axe (0x1B) and 0x2C thrown from the hand land where they went (the next of the same kind in the pack takes their place in the hand); a grenade (0x89, 0x8A) or a device (0xF0, 0xF1) goes
// off where it lands (the next plain one takes its place); the flintlock is empty after its shot. A blow that finds a person hits as the test says (hitCheck), then the spear of Shamap kills
// (a 0x126 only sleeps), the blowgun's dart poisons one time in two, the lit torch sets a web afire, anything else is a `strike`; a thing that is struck loses what the blow rolls (onHurtThing).
// APPROX(115): what stops a missile is boltPath (what is seen flying, the boomerang's return too, is fly_missile 37A40's: flight.cpp); the reload of sub_31E67
// and the story flags (word_3FE2D 0x90-0x92) are not done
int Combat::seAttack(int attacker, int weapon, int tx, int ty, bool commanded, int aimed) {
	ObjList &al = _world.actors;
	int ka = _world.actorObject(attacker);
	if (ka < 0)
		return 0;
	const int ax = _world.objects[ka].x, ay = _world.objects[ka].y, az = _world.objects[ka].z;
	int widx = -1;
	{
		std::vector<int> inv;
		_world.inventory(attacker, inv, false);
		for (int i : inv)
			if (_world.objects[i].type == weapon && _world.objects[i].location() == ObjRecord::READIED) {
				widx = i;
				break;
			}
	}
	int victim = -1;
	int tobj = seTargetObject(attacker, tx, ty, victim);
	if (aimed >= 0 && aimed != victim && _world.actorObject(aimed) >= 0) { // the target a fighter has chosen, when it is on that square
		int ko = _world.actorObject(aimed);
		if (_world.objects[ko].x == tx && _world.objects[ko].y == ty) {
			victim = aimed;
			tobj = ko;
		}
	}
	int ttype = tobj >= 0 ? _world.objects[tobj].type : -1;
	if (weapon == 0x15 && widx >= 0)
		_world.objects[widx].quality = (ttype == 0x143 || ttype == 0x148) ? 1 : 0;
	int d = distance(std::abs(tx - ax), std::abs(ty - ay));
	const bool charged = weapon == 0x15 && widx >= 0 && _world.objects[widx].quality == 1;
	const int range = charged ? 7 : rangeOf(weapon);
	if (range < d)
		return 2;
	if (ttype == 0x11 && weapon != 0xD1 && weapon != 0x89 && weapon != 0x8A)
		return 3;
	if (ttype == 0x107 && weapon != 0x89 && weapon != 0x8A && weapon != 0x76)
		return 3;
	// sub_1ADDA: the first thing of the type in the pack (not in the hands)
	auto packItem = [&](int type) {
		std::vector<int> inv;
		_world.inventory(attacker, inv, false);
		for (int i : inv)
			if (_world.objects[i].type == type && _world.objects[i].location() != ObjRecord::READIED && !_world.objects[i].deleted)
				return i;
		return -1;
	};
	const int ammo = seAmmo(weapon);
	if (ammo && packItem(ammo) < 0)
		return 0;
	if (weapon == 0x32 && widx >= 0 && _world.objects[widx].frame == 0)
		return 0;
	bool missile = d > 1 || charged;
	for (int m : {0x1F, 0x32, 0x28, 0x25, 0x20, 0x89, 0xF0, 0x27, 0x8A, 0xF1})
		missile |= weapon == m;
	int maxDamage = weaponDamageOf(weapon);
	if (maxDamage < 0) {
		const CreatureStats *own = stats(weapon);
		maxDamage = own ? own->dmg : 1;
	}
	if (charged)
		maxDamage = 0x28; // weapon_attack_value: the black staff charged (quality 1) does 40
	if (maxDamage < 0)
		maxDamage = 1;
	// hit_roll (sub_2AF13) is asked but its answer is never tested for a miss: the code of attack_with_weapon compares it only with -1 (checked by running the original, tests/test_se_original.cpp:
	// a roll of 0 still strikes), so every blow that reaches a person or thing lands
	if (tobj >= 0 && victim >= 0)
		hitCheck(attacker, victim, weapon); // (the roll is made, as the original makes it, though its answer is not used)
	auto place = [&](int obj, int x, int y) { // sub_1C246: a thing is put down on a square
		World::Obj &o = _world.objects[obj];
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | 0x01);
		o.parent = -1;
		o.x = (uint16_t)x;
		o.y = (uint16_t)y;
		o.z = (uint8_t)az;
		_world.addToMap(obj);
	};
	auto lessOne = [&](int obj) { // a stack loses one, a single thing is gone
		if (_world.isStackable(_world.objects[obj].type) && _world.objects[obj].quantity > 1)
			--_world.objects[obj].quantity;
		else
			_world.deleteObject(obj);
	};
	auto rearm = [&](int type) { // the next one of the kind in the pack is put in the hand (give_to_pack with status 0x18)
		int spare = packItem(type);
		if (spare < 0)
			return;
		lessOne(spare);
		int fresh = _world.addToInventory(attacker, type, 0, 1);
		if (fresh >= 0)
			_world.objects[fresh].status = (uint8_t)((_world.objects[fresh].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
	};
	int lx = tx, ly = ty, thrown = -1;
	// attack_with_weapon 2B936: the boomerang flies back from where it went, whatever it did there
	struct Return {
		std::function<void()> fly;
		~Return() {
			if (fly)
				fly();
		}
	} comesBack;
	if (missile) {
		// the sound of the shot (fire_missile's switch at cs:1F01): the black staff makes two; other weapons and bare hands none
		static const uint8_t SOUND[][2] = {{0x01, 2}, {0x15, 0x12}, {0x15, 0x1E}, {0x1A, 2}, {0x1B, 2}, {0x1F, 2}, {0x20, 5}, {0x25, 2}, {0x27, 3}, {0x28, 4}, {0x2C, 2}, {0x32, 4},
										   {0x89, 0x1E}, {0x8A, 0x1E}, {0xF0, 2}, {0xF1, 2}};
		for (const auto &s : SOUND)
			if (weapon == s[0] && onSfx)
				onSfx(s[1], 0);
		if (onFly) { // fire_missile 29B5A: what is seen flying, by the weapon (a thing that has no shot of its own flies as itself, a bare hand not at all)
			static const uint16_t OWN[][2] = {{0x1F, 0x2D}, {0x25, 0x1A}, {0x20, 0x24}, {0x89, 0x8A}, {0x8A, 0x8A}, {0xF0, 0xF1}, {0xF1, 0xF1}}; // (the second: the type whose tile it is)
			int shape = widx >= 0 ? _world.baseTile.firstTile[_world.objects[widx].type] + _world.objects[widx].frame : 0;
			for (const auto &o : OWN)
				if (weapon == o[0])
					shape = _world.baseTile.firstTile[o[1]];
			if (weapon == 0x32 || weapon == 0x28)
				shape = 0x107;
			if (weapon == 0x15)
				shape = 0x10A;
			if (shape)
				onFly(shape, 0, az, ax, ay, std::vector<std::pair<int, int>>(1, std::make_pair(tx, ty)), weapon == 0x15 ? 7 : range);
		}
		std::vector<std::pair<int, int>> path;
		if (!_world.boltPath(az, ax, ay, tx, ty, range, path)) {
			lx = path.empty() ? ax : path.back().first;
			ly = path.empty() ? ay : path.back().second;
			tobj = seTargetObject(attacker, lx, ly, victim);
			ttype = tobj >= 0 ? _world.objects[tobj].type : -1;
		}
		switch (weapon) {
		case 0x1F:
		case 0x28:
		case 0x20:
		case 0x25: {
			int spare = packItem(ammo);
			if (spare >= 0) {
				if (_world.objects[spare].quantity > 1 && _world.isStackable(_world.objects[spare].type))
					--_world.objects[spare].quantity;
				else if (weapon == 0x25 && !seLostAt(az, lx, ly))
					place(spare, lx, ly);
				else
					_world.deleteObject(spare);
			}
			break;
		}
		case 0x32:
			if (widx >= 0)
				_world.objects[widx].frame = 0; // the flintlock is empty
			break;
		case 1:
		case 0x1A:
		case 0x1B:
		case 0x2C:
			if (widx >= 0) {
				rearm(weapon);
				if (tobj >= 0 || !seLostAt(az, lx, ly)) {
					place(widx, lx, ly);
					thrown = widx;
				} else {
					_world.deleteObject(widx);
				}
				widx = -1;
			}
			break;
		case 0x89:
		case 0x8A:
		case 0xF0:
		case 0xF1:
			if (widx >= 0) {
				_world.deleteObject(widx);
				widx = -1;
			}
			if (onExplode)
				onExplode(lx, ly, weapon == 0xF0 || weapon == 0xF1);
			rearm(weapon == 0x8A ? 0x89 : weapon == 0xF1 ? 0xF0 : weapon);
			break;
		default:
			break;
		}
		if (weapon == 0x27 && onFly) {
			const int shape = _world.baseTile.firstTile[0x27];
			comesBack.fly = [=]() { onFly(shape, FLIGHT_RETURN, az, lx, ly, std::vector<std::pair<int, int>>(1, std::make_pair(ax, ay)), 100); };
		}
	}
	if (tobj < 0 || victim == attacker)
		return 0;
	if (victim < 0) { // a thing
		if (ttype == 0x11 && weapon == 0xD1) {
			if (onBurn)
				onBurn(_world.objects[tobj].x, _world.objects[tobj].y);
		} else if (onHurtThing) {
			onHurtThing(tobj, roll(1, std::max(1, maxDamage)));
		}
		return 0;
	}
	if (weapon == 1) { // the spear of Shamap kills what it hits (a 0x126 only falls asleep) and is a plain spear afterwards
		int sp = thrown;
		if (sp < 0) {
			std::vector<int> held;
			_world.inventory(attacker, held, false);
			for (int i : held)
				if (_world.objects[i].type == 1 && _world.objects[i].location() == ObjRecord::READIED) {
					sp = i;
					break;
				}
		}
		if (sp >= 0) {
			_world.objects[sp].type = 0x1A;
			_world.objects[sp].frame = 0;
			_world.objects[sp].quantity = 1;
		}
		if (_world.objects[tobj].type == 0x126) {
			al.status[victim] |= 0x04;
			return 0;
		}
		applyDamage(attacker, victim, al.hp[victim]);
		return 0;
	}
	if (weapon == 0x20 && roll(0, 1) != 0 && !(al.status[victim] & 1) && !seInvulnerable(_world, victim)) {
		_scroll.print(nameOf(victim) + " poisoned!\n");
		al.status[victim] |= 0x08;
		return 0;
	}
	strike(attacker, victim, maxDamage, commanded);
	return 0;
}

} // namespace Ultima6
} // namespace Ultima6
