#include "ultima6/creatures.h"
#include "ultima6/game_tables.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

#include "ultima6/creature_loot.inc"

static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
// the distance table at ds:196C: how far a missile or blow must reach to cover (dx, dy)
static const uint8_t DIST[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {1, 1, 2, 3, 4, 5, 6, 7}, {2, 2, 2, 3, 4, 5, 6, 7}, {3, 3, 3, 4, 5, 6, 7, 7},
								   {4, 4, 4, 5, 6, 7, 7, 8}, {5, 5, 5, 6, 7, 7, 8, 8}, {6, 6, 6, 7, 7, 8, 8, 8}, {7, 7, 7, 7, 8, 8, 8, 8}};

// Arithmetic as the 16-bit code does it: every product and sum is a word
static int w16(int v) {
	return (int16_t)v;
}

static int posX(const World &w, int actor) {
	int k = w.actorObject(actor);
	return k >= 0 ? w.objects[k].x : 0;
}

static int posY(const World &w, int actor) {
	int k = w.actorObject(actor);
	return k >= 0 ? w.objects[k].y : 0;
}

void Creatures::scan() {
	_eggs.clear();
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &o = _world.objects[i];
		if (o.type == activeTables().eggType && o.onMap() && !o.deleted)
			_eggs.push_back((int)i);
	}
	_active.assign(_eggs.size(), false);
	_scanned = true;
}

int Creatures::count() const {
	int n = 0;
	for (int a = FIRST_TEMP_ACTOR; a < ObjList::ACTORS; ++a)
		n += !_world.actorFree(a);
	return n;
}

// sub_35FD8: a number of the table is made to vary: the half of it stays, and two numbers from 0 to the half are added (nothing is rolled when the half is 0)
int Creatures::randomiseStat(int v) {
	int half = v >> 1;
	if (half == 0)
		return v;
	int a = rollR(0, half);
	int b = rollR(0, half);
	return v - half + a + b;
}

int Creatures::giveThing(int owner, bool ownerIsActor, int quantityWord, int status, int typeWord) {
	World::Obj o;
	o.status = (uint8_t)(status | (typeWord == 0x18C ? 0 : 0x20));
	if (ownerIsActor && (o.status & ObjRecord::LOCATION_MASK) == ObjRecord::IN_CONTAINER) // (a chest the creature carries: it is in its pack)
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
	o.x = o.y = 0;
	o.z = 0;
	o.type = (uint16_t)(typeWord & 0x3FF);
	o.frame = (uint8_t)(typeWord >> 10);
	o.quantity = (uint8_t)(quantityWord & 0xFF);
	o.quality = (uint8_t)(quantityWord >> 8);
	o.actor = -1;
	o.parent = owner;
	_world.objects.push_back(o);
	return (int)_world.objects.size() - 1;
}

int Creatures::makeThingOn(int x, int y, int z, int quantityWord, int status, int typeWord) {
	int mask = z == 0 ? 0x3FF : 0xFF;
	World::Obj o;
	o.status = (uint8_t)(status | 0x20);
	o.x = (uint16_t)(x & mask);
	o.y = (uint16_t)(y & mask);
	o.z = (uint8_t)z;
	o.type = (uint16_t)(typeWord & 0x3FF);
	o.frame = (uint8_t)(typeWord >> 10);
	o.quantity = (uint8_t)(quantityWord & 0xFF);
	o.quality = (uint8_t)(quantityWord >> 8);
	o.actor = -1;
	o.parent = -1;
	_world.objects.push_back(o);
	int k = (int)_world.objects.size() - 1;
	_world.addToMap(k);
	return k;
}

// sub_3600E: what a creature is given. Its four lists (CREATURE_LOOT): the spells it can cast (as things 0x150 held in the hand), its weapons (each with a chance of one in 2, 4, 8 ... by
// its place in the list; thrown ones come in sixes to twelves, a bow or crossbow with its arrows), what it wears (the same chances), and what it has about it (a chest, gold, food, treasure).
void Creatures::creatureLoot(int actor, int cls, const std::vector<uint8_t> &lists) {
	size_t p = 0;
	auto next = [&]() { return p < lists.size() ? (int)lists[p++] : 0; };
	int b;
	while ((b = next()) != 0) {
		int it = giveThing(actor, true, (b << 8) | 1, 0x38, 0x150);
		_world.objects[it].status |= 2;
	}
	int di = 2;
	while ((b = next()) != 0) {
		if (rollR(1, di) == 1) {
			int count = (b == 0x24 || b == 0x25 || b == 0x26) ? rollR(6, 12) : 1;
			for (int n = 0; n < count; ++n) {
				giveThing(actor, true, 0, 0x39, b);
				if (b == 0x29 || b == 0x36)
					giveThing(actor, true, rollR(12, 24), 0x31, 0x37);
				if (b == 0x2A || b == 0x32)
					giveThing(actor, true, rollR(12, 24), 0x31, 0x38);
			}
		}
		di = (di << 1) & 0x7FFF;
		if (di == 0)
			di = 1;
	}
	di = 2;
	while ((b = next()) != 0) {
		if (rollR(1, di) == 1)
			giveThing(actor, true, 1, 0x39, b);
		di = (di << 1) & 0x7FFF;
		if (di == 0)
			di = 1;
	}
	di = 2;
	while ((b = next()) != 0) {
		if (rollR(1, di) == 1) {
			if (b == 0x62) { // a chest, with a key, gold, food, a gem
				int chest = giveThing(actor, true, rollR(1, 100), 0x29, 0x62);
				_world.objects[chest].frame = 1;
				if (rollR(0, 1) != 0 && cls != 0)
					giveThing(chest, false, 0x1600, 0x29, 0x151);
				if (rollR(0, 3) != 0)
					giveThing(chest, false, rollR(1, 100), 0x29, 0x58);
				if (rollR(0, 3) != 0) {
					int which = rollR(0, 2);
					giveThing(chest, false, rollR(1, 10), 0x29, LOOT_WORDS[which]);
				}
				if (rollR(0, 3) == 0)
					giveThing(chest, false, rollR(1, 6), 0x29, 0x5A);
				if (rollR(0, 10) == 0)
					giveThing(chest, false, rollR(1, 4), 0x29, 0x4D);
			} else if (b == 0x3A) {
				if (rollR(0, 3) != 0 && cls != 0x13)
					giveThing(actor, true, rollR(1, 100), 0x31, 0x58);
				if (rollR(0, 3) == 0) {
					int which = rollR(0, 2);
					giveThing(actor, true, rollR(1, 10), 0x31, LOOT_WORDS[which]);
				}
				if (rollR(0, 3) == 0)
					giveThing(actor, true, 1, 0x31, 0x113 + (rollR(0, 7) << 10));
			} else if (b == 0x58) {
				int a = rollR(1, 30);
				int c = rollR(1, 30);
				giveThing(actor, true, a + c, 0x31, 0x58);
			} else {
				giveThing(actor, true, 1, 0x31, b);
			}
		}
		di = (di << 1) & 0x7FFF;
		if (di == 0)
			di = 1;
	}
}

void Creatures::makeU6Creature(int actor, int typeWordIn) {
	const bool flagged = (typeWordIn & 0x8000) != 0;
	const int type = typeWordIn & 0x7FFF;
	const int k = _world.actorObject(actor);
	if (k < 0)
		return;
	ObjList &a = _world.actors;
	struct SlimeFrames { // make_actor ends by fitting the slimes' pictures together (sub_1A081)
		World &w;
		bool on;
		~SlimeFrames() {
			if (on)
				w.updateSlimeFrames();
		}
	} slimeFrames{_world, type == 0x177};
	int cls = -1;
	const CreatureLoot *loot = nullptr;
	for (size_t i = 0; i < sizeof(CREATURE_LOOT) / sizeof(CREATURE_LOOT[0]); ++i)
		if (CREATURE_LOOT[i].type == type) {
			cls = (int)i;
			loot = &CREATURE_LOOT[i];
			break;
		}
	const CreatureStats *s = Combat::stats(type);
	if (loot && s) {
		a.strength[actor] = (uint8_t)randomiseStat(s->str);
		a.dexterity[actor] = (uint8_t)randomiseStat(s->dex);
		a.intelligence[actor] = (uint8_t)randomiseStat(s->intel);
		a.hp[actor] = (uint8_t)randomiseStat(s->hp);
		a.level[actor] = (uint8_t)((a.hp[actor] + 29) / 30);
		a.status[actor] = (uint8_t)loot->side;
	} else {
		a.strength[actor] = a.dexterity[actor] = a.intelligence[actor] = 10;
		a.hp[actor] = 0x1E;
		a.level[actor] = 1;
		a.status[actor] = 0x20;
	}
	a.unknown13f1[actor] = (uint8_t)ActorStats::maxMagic(_world, actor);
	a.moves[actor] = a.dexterity[actor];
	a.exp[actor] = 100;
	_world.keptWorktype(actor) = 8;
	a.worktype[actor] = 8;
	const int x = _world.objects[k].x, y = _world.objects[k].y, z = _world.objects[k].z;
	// the big ones are made of pieces: things of their own about the square
	if (type == 0x16A || type == 0x1A8) {
		_world.objects[k].frame = 0x13;
	} else if (type >= 0x1AA) {
		_world.objects[k].frame = 6;
		int part = makeThingOn(x + 1, y, z, 0, 1, flagged ? type + 0x800 : type + 0x3800);
		_world.objects[part].status &= 0xDF;
	} else if (type == 0x19B) {
		_world.objects[k].frame = 0;
		static const int WORDS[4] = {0x219B, 0x419B, 0x619B, 0x819B};
		static const int PX[4] = {0, 0, -1, 1}, PY[4] = {-1, 1, 0, 0};
		for (int i = 0; i < 4; ++i) {
			int part = makeThingOn(x + PX[i], y + PY[i], z, 0, 1, WORDS[i]);
			_world.objects[part].status &= 0xDF;
		}
	} else if (type == 0x176) {
		for (int i = 0; i < 8; ++i) {
			int part = makeThingOn(x + DX[i], y + DY[i], z, 0, 1, (i << 12) + 0x1A9);
			_world.objects[part].status &= 0xDF;
		}
	}
	if (loot)
		creatureLoot(actor, cls, loot->lists);
}

int Creatures::spawn(int type, int worktype, int x, int y, int z, bool exact) {
	int actor = -1;
	for (int a = FIRST_TEMP_ACTOR; a < ObjList::ACTORS; ++a)
		if (_world.actorFree(a)) {
			actor = a;
			break;
		}
	if (actor < 0)
		return -1;
	// the square, or the nearest free one within a few squares
	MoveRules rules;
	rules.partyMayShuffle = false;
	int k = _world.addActor(actor, type, x, y, z);
	int mask = z == 0 ? 0x3FF : 0xFF;
	bool placed = false;
	if (exact && !_movement.check(x & mask, y & mask, z, k, rules).passable) { // only this square will do
		_world.deleteObject(k);
		_world.actors.hp[actor] = 0;
		return -1;
	}
	for (int r = 0; r <= 3 && !placed; ++r)
		for (int dy = -r; dy <= r && !placed; ++dy)
			for (int dx = -r; dx <= r && !placed; ++dx) {
				if (std::max(std::abs(dx), std::abs(dy)) != r)
					continue;
				int nx = (x + dx) & mask, ny = (y + dy) & mask;
				if (r == 0 || _movement.check(nx, ny, z, k, rules).passable) {
					if (r != 0)
						_world.moveObject(k, nx, ny, z);
					placed = true;
				}
			}
	ObjList &a = _world.actors;
	if (activeTables().u6Creatures) { // Ultima VI: the numbers, the side, the pieces and what it carries are the original's (sub_363E9)
		makeU6Creature(actor, type);
		a.worktype[actor] = (uint8_t)worktype;
		a.unknown12f1[actor] = (uint8_t)worktype;
		a.talkFlags[actor] = 0;
		return actor;
	}
	const CreatureStats *s = Combat::stats(type);
	a.strength[actor] = (uint8_t)(s ? s->str : 10);
	a.dexterity[actor] = (uint8_t)(s ? s->dex : 10);
	a.intelligence[actor] = (uint8_t)(s ? s->intel : 10);
	a.hp[actor] = (uint8_t)(s ? s->hp : 30);
	a.level[actor] = (uint8_t)((a.hp[actor] + 29) / 30);
	a.exp[actor] = 100;
	a.worktype[actor] = (uint8_t)worktype;
	a.moves[actor] = a.dexterity[actor];
	a.status[actor] = (s && (s->align == CreatureStats::EVIL || s->align == CreatureStats::CHAOTIC)) ? 0x20 : 0; // attacks evil... i.e. hostile to the party
	a.talkFlags[actor] = 0;
	return actor;
}

// sub_39F89: a band of 1 to 8 beasts (one kind: wolves 0x15F, snakes 0x166, giant rats 0x156 or 0x161, by chance) comes at a camp from the edge of the view: each tries up to eight places on
// the four edges of the 13 x 13 squares round it (a random side, a random place along it) and is let go if none will do; they are hostile and fight. True if any came.
bool Creatures::ambush(int px, int py, int pz) {
	static const int KINDS[4] = {0x15F, 0x166, 0x156, 0x161};
	int type = KINDS[_rng.next() % 4], count = 1 + (int)(_rng.next() % 8), placed = 0;
	for (int n = 0; n < count; ++n) {
		for (int tries = 0; tries < 8; ++tries) {
			int side = _rng.next() % 4, off = _rng.next() % 11;
			int sx = side == 0 ? px - 6 : side == 1 ? px + off - 6 : side == 2 ? px + 7 : px + off - 6;
			int sy = side == 0 ? py + off - 6 : side == 1 ? py - 7 : side == 2 ? py + off - 6 : py + 6;
			int actor = spawn(type, 8, sx, sy, pz, true);
			if (actor >= 0) {
				_world.actors.status[actor] = (uint8_t)((_world.actors.status[actor] & 0x9F) | 0x20);
				++placed;
				break;
			}
		}
	}
	return placed > 0;
}

// APPROX(19): not the original's exact behaviour, see docs/approximations.md
// sub_363E9 as the egg calls it: the first temporary actor that is free is made on the square (whatever is there) and given its numbers and things
int Creatures::makeCreatureAt(int typeWord, int x, int y, int z) {
	int actor = -1;
	for (int a = FIRST_TEMP_ACTOR; a < ObjList::ACTORS; ++a)
		if (_world.actorFree(a)) {
			actor = a;
			break;
		}
	if (actor < 0)
		return -1;
	_world.addActor(actor, typeWord & 0x7FFF, x, y, z);
	ObjList &a = _world.actors;
	a.movementFlags[actor] = 0;
	a.talkFlags[actor] = 0;
	makeU6Creature(actor, typeWord);
	return actor;
}

// sub_2B2CC: a made thing is put on one of up to eight squares about where it is (the two rolls of 1 to 4 each way, less 5), not within five squares of the party when it is asked to keep away,
// and only where it can stand; false when none will do (the thing is then used up).
bool Creatures::placeNear(int object, bool avoidParty, bool isActor) {
	(void)isActor;
	const int x0 = _world.objects[object].x, y0 = _world.objects[object].y, z = _world.objects[object].z;
	const int mask = z == 0 ? 0x3FF : 0xFF;
	MoveRules rules;
	rules.partyMayShuffle = false;
	for (int tries = 0; tries < 8; ++tries) {
		int nx = rollR(1, 4);
		nx += rollR(1, 4);
		nx += x0 - 5;
		int ny = rollR(1, 4);
		ny += rollR(1, 4);
		ny += y0 - 5;
		if (avoidParty && !(_eggPx - 5 > nx || _eggPx + 5 < nx || _eggPy - 5 > ny || _eggPy + 5 < ny))
			continue;
		bool passable = _movement.check(nx & mask, ny & mask, z, object, rules).passable;
		if (placeLog)
			placeLog->push_back(passable);
		if (passable) {
			_world.moveObject(object, nx & mask, ny & mask, z);
			return true;
		}
	}
	return false;
}

// egg_used_up (sub_366B0): an egg of Ultima VI, looked at when the party comes near. Its quality: the tens say when it hatches (1 from 6 to 18 o'clock, 2 at night, the rest always), the units give
// the side of what hatches (units - 1 into the side bits). Its quantity is the chance in a hundred; what it holds (things by type: from 0x156 and the 0x62 are creatures, the rest are plain things) is
// made as many times as the held thing's quantity (1 to that by chance unless the egg's quantity is 100); the quality of the first creature's held thing is the worktype of all that follow. The first of
// the things is made on the egg's square, the others about it (sub_2B2CC); the silver serpent (0x19D) is a head with a body of pieces behind it, and 0x16D has four tails (0x16E).
// APPROX(19): the eggs are looked at when the party comes within 20 squares (not by the window of the map cache) and are used again after the party has been away; "You hear something" is never
// said in Ultima VI (its test reads a byte the game never sets); the order of what the egg holds is the order of the object list.
void Creatures::hatchU6(int egg, int hour) {
	_world.objects.reserve(_world.objects.size() + 4096); // the things made below must not move the objects this holds
	const World::Obj e = _world.objects[egg];
	const int quality = e.quality, tens = quality / 10;
	if (tens == 1 && (hour < 6 || hour > 18))
		return;
	if (tens == 2 && hour > 5 && hour < 19)
		return;
	const bool avoidParty = !(e.status & 0x20) && !_arrival; // (the party has not just arrived)
	bool special = false;                       // a creature of the party is a 0x16A or 0x16B, or the Avatar has the thing 0x4C
	for (int i = 0; i < _world.actors.partySize && !special; ++i) {
		int mk = _world.actorObject(_world.actors.partyRoster[i]);
		int mt = mk >= 0 ? _world.objects[mk].type : 0;
		if (mt == 0x16B || mt == 0x16A) {
			special = true;
			break;
		}
		std::vector<int> carried;
		_world.inventory(1, carried, true);
		for (int c : carried)
			special |= _world.objects[c].type == 0x4C;
	}
	if (e.status & 0x40)
		return;
	_world.objects[egg].status |= 0x42; // (used up whatever comes of the chance: 36D3C)
	const int sideBits = (((quality % 10) - 1) << 5) & 0xFF;
	if (rollR(1, 100) > e.quantity)
		return;
	std::vector<int> contents;
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &o = _world.objects[i];
		if (!o.deleted && o.location() == ObjRecord::IN_CONTAINER && o.parent == egg)
			contents.push_back((int)i);
	}
	bool first = true, heard = false;
	int workKept = 0; // var_6
	ObjList &al = _world.actors;
	for (int c : contents) {
		const World::Obj co = _world.objects[c];
		const int type = co.type, typeWord = type | ((co.status & 0x40) ? 0x8000 : 0);
		int count = co.quantity < 1 ? 1 : co.quantity;
		if (e.quantity != 100)
			count = rollR(1, count);
		if (type == 0x19D)
			count = 1;
		if ((type == 0x16B || type == 0x16A) && special)
			workKept = 0xC;
		for (int n = 0; n < count; ++n) {
			const bool creature = type >= 0x156 || type == 0x62;
			int actor = -1, thing = -1;
			if (!creature) {
				thing = makeThingOn(e.x, e.y, e.z, _world.isStackable(type) ? 1 : 0, 1, type);
			} else {
				actor = makeCreatureAt(typeWord, e.x, e.y, e.z);
				if (actor >= 0) {
					if (quality % 10 != 0)
						al.status[actor] = (uint8_t)((al.status[actor] & 0x9F) | sideBits);
					if ((al.status[actor] & 0x20) && !(e.status & 0x20))
						heard = true;
				}
			}
			if (actor < 0 && thing < 0)
				continue;
			const int body = actor >= 0 ? _world.actorObject(actor) : thing;
			if (first) {
				first = false;
			} else if (!placeNear(body, avoidParty, actor >= 0)) {
				_world.deleteObject(body); // consume_one
				if (actor >= 0)
					al.hp[actor] = 0;
				continue;
			}
			if (type == 0x19D) { // the body of the silver serpent: one piece after another from its head, the last with its own end
				const int hx = _world.objects[body].x, hy = _world.objects[body].y, hz = _world.objects[body].z;
				_world.objects[body].frame = 0;
				_world.objects[body].quality = 0;
				int counter = 1, last = -1;
				for (int v = 0; v <= co.quantity; ++v) {
					int piece = makeThingOn(hx + SNAKE_DX[v & 3], hy + SNAKE_DY[v & 3], hz, (counter++ << 8) | (actor & 0xFF), 1, (SNAKE_FRAMES[v & 3] << 10) + 0x19D);
					_world.objects[piece].status &= 0xDF;
					last = piece;
					if (co.quantity == v)
						_world.objects[piece].frame = (uint8_t)SNAKE_ADDS[v & 3];
				}
				(void)last;
			} else if (type == 0x16D) { // the four tails
				const int hx = _world.objects[body].x, hy = _world.objects[body].y, hz = _world.objects[body].z;
				_world.objects[body].frame = 0;
				for (int v = 0; v < 8; v += 2) {
					int tail = makeCreatureAt(0x16E, hx + DX[v], hy + DY[v], hz);
					if (tail < 0)
						continue;
					int tk = _world.actorObject(tail);
					al.movementFlags[tail] = (uint8_t)((al.movementFlags[tail] & 0xF8) | v);
					_world.objects[tk].frame = (uint8_t)((v & 2) ? 0 : 1);
					al.status[tail] = (uint8_t)((al.status[tail] & 0x9F) | (al.status[actor] & 0x60));
					al.worktype[tail] = 0xD;
					_world.keptWorktype(tail) = 0xD;
				}
			}
			if (actor < 0)
				continue;
			if (workKept == 0)
				workKept = co.quality;
			al.worktype[actor] = (uint8_t)workKept;
			_world.keptWorktype(actor) = (uint8_t)workKept;
			if (workKept == 0xF)
				al.movementFlags[actor] = (uint8_t)((al.movementFlags[actor] & 0xF8) | 2);
			else if (workKept == 0x10)
				al.movementFlags[actor] = (uint8_t)(al.movementFlags[actor] & 0xF8);
			if ((type == 0x16B || type == 0x16A) && al.worktype[actor] == 6) {
				al.strength[actor] = (uint8_t)(al.strength[actor] << 1);
				al.dexterity[actor] = (uint8_t)(al.dexterity[actor] << 1);
				al.intelligence[actor] = (uint8_t)(al.intelligence[actor] << 1);
			}
		}
	}
	if (!_heardThisRound && heard) { // the original works out where it came from and rolls whether to say it; the byte it tests is never set, so it never does
		(void)rollR(0, 3);
		_heardThisRound = true;
	}
}

void Creatures::hatch(int egg, int hour) {
	if (_world.game == GameId::Ultima6) {
		hatchU6(egg, hour);
		return;
	}
	_world.objects.reserve(_world.objects.size() + 64); // the things made below must not move the objects this holds
	const World::Obj &e = _world.objects[egg];
	int quality = e.quality;
	bool daytime = hour >= 6 && hour < 19;
	if (_world.game == GameId::SavageEmpire) { // the egg of sub_36B67: looked at once (then used up and unseen: the bits 0x40 and 2); a roll of 1-100 must not be above its quantity; what it holds
		// hatches by the kind: the bamboo 0x7F and 0xCB 10-20 each (their strength 5); a 0x143 one when the story is at flag 8 of actor 1 (else 5-15 on level 1, or as many as it holds); the people
		// 0x136-0x146, 0x12D and 0x11A a roll of 1 to the count when the egg's quantity is 100 or less; the rest one; the creatures (type from 0x11A) are made next to the egg, with the worktype 8 when
		// they have a side, else 0x8F; the things on a square within three of it that is not impassable terrain (the first of them stays whatever the place, the later ones only if they are on a
		// good square); a hostile creature that hatched says "You hear something to the <direction>!"
		if (e.status & 0x40)
			return;
		_world.objects[egg].status |= 0x42;
		if ((int)(_rng.next() % 100) + 1 > e.quantity)
			return;
		const bool story = (_world.actors.talkFlags[1] & 8) != 0;
		bool heard = false, first = true;
		int mask = e.z == 0 ? 0x3FF : 0xFF;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj o = _world.objects[i];
			if (o.deleted || o.location() != ObjRecord::IN_CONTAINER || o.parent != egg)
				continue;
			int type = o.type, count = o.quantity;
			if (type == 0x7F || type == 0xCB)
				count = 10 + (int)(_rng.next() % 11);
			else if (type == 0x143)
				count = story ? 1 : e.z == 1 ? 5 + (int)(_rng.next() % 11) : count;
			else if ((type == 0x12D || type == 0x11A || (type >= 0x136 && type <= 0x146)) && e.quantity <= 100)
				count = 1 + (int)(_rng.next() % (count > 0 ? count : 1));
			else
				count = 1;
			for (int n = 0; n < count; ++n) {
				int made = -1;
				if (type >= 0x11A) {
					int actor = spawn(type, 0x8F, e.x, e.y, e.z);
					if (actor < 0)
						continue;
					if (_world.actors.status[actor] & 0x20)
						heard = true;
					_world.actors.worktype[actor] = (_world.actors.status[actor] & 0x60) ? 8 : 0x8F;
					made = _world.actorObject(actor);
				} else {
					bool stack = _world.isStackable(type);
					int nx = e.x, ny = e.y;
					if (type != 0xA7) {
						nx = (e.x + (int)(_rng.next() % 6) - 3) & mask;
						ny = (e.y + (int)(_rng.next() % 6) - 3) & mask;
						if (_world.seLostAt(e.z, nx, ny) || (_world.flags.flags1[_world.map.tile(e.z, nx, ny) & (TileFlags::TILES - 1)] & 6))
							continue;
					}
					World::Obj t;
					t.status = 0x20;
					t.x = (uint16_t)nx;
					t.y = (uint16_t)ny;
					t.z = e.z;
					t.type = (uint16_t)type;
					t.frame = type == 0xA7 ? 3 : 0;
					t.quantity = (uint8_t)((type == 0x7F || type == 0xCB) ? 5 : stack ? 1 : 0);
					t.quality = 0;
					t.actor = -1;
					t.parent = -1;
					_world.objects.push_back(t);
					made = (int)_world.objects.size() - 1;
					_world.addToMap(made);
				}
				(void)made;
				first = false;
			}
		}
		if (heard && !(dreaming && dreaming())) {
			const World::Obj &eg = _world.objects[egg];
			int dx = (int)eg.x - _eggPx, dy = (int)eg.y - _eggPy, ax = std::abs(dx), ay = std::abs(dy);
			int dir;
			if (ax >= 2 * ay)
				dir = dx < 0 ? 6 : 2;
			else if (ay >= 2 * ax)
				dir = dy < 0 ? 0 : 4;
			else
				dir = dy < 0 ? (dx < 0 ? 7 : 1) : (dx < 0 ? 5 : 3);
			static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
			_scroll.print(std::string("You hear something to the ") + NAMES[dir] + "!\n");
		}
		(void)first;
		return;
	}
	if (_world.game == GameId::MartianDreams) { // sub_2662B: an egg is looked at once (afterwards it is used up and unseen, the bits 0x40 and 2); the tens of its quality say when it hatches (0 always, 1 from
		// 6 to 17 o'clock, 2 at night, more never, and so no quality of 100 or more), the roll of 1-100 must not be above its quantity
		if (e.status & 0x40)
			return;
		_world.objects[egg].status |= 0x42;
		int tens = quality / 10;
		bool day = hour >= 6 && hour <= 17;
		if (quality >= 100 || !(tens == 0 || (tens == 1 && day) || (tens == 2 && !day)))
			return;
		if ((int)(_rng.next() % 100) + 1 > e.quantity)
			return;
	} else {
		bool ok = quality < 10 || quality >= 30 || (quality < 20 && daytime) || (quality >= 20 && quality < 30 && !daytime);
		if (!ok)
			return;
		if (e.status & 0x40) // an egg that has been used up (sub_366B0 36D3C)
			return;
		int chance = (_rng.next() % 100) + 1;
		if (!(e.quantity == 100 || chance <= e.quantity))
			return;
	}
	bool heard = false;
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &o = _world.objects[i];
		if (o.deleted || o.location() != ObjRecord::IN_CONTAINER || o.parent != egg)
			continue;
		int qty = o.quantity ? o.quantity : 1;
		if (o.type == 413) // silver serpents hatch once per egg
			qty = 1;
		else if (e.quantity != 100)
			qty = (_rng.next() % qty) + 1;
		for (int n = 0; n < qty; ++n) {
			if (activeTables().u6Creatures ? (o.type >= FIRST_CREATURE || o.type == 98 || o.quality != 0) : Combat::stats(o.type) != nullptr)
{
				int actor = spawn(o.type, o.quality, e.x, e.y, e.z);
				// the egg's quality names the side of what hatches: quality % 10 - 1 is shifted into the status bits 0x60 (sub_366B0 36793-36941)
				if (actor >= 0 && quality % 10 != 0)
					_world.actors.status[actor] = (uint8_t)((_world.actors.status[actor] & 0x9F) | (((quality % 10) - 1) << 5));
				if (actor >= 0 && (_world.actors.status[actor] & 0x20))
					heard = true;
			}
			else {
				// a plain object (reagents and the like grow where the egg is)
				World::Obj t;
				t.status = 0x01;
				t.x = e.x;
				t.y = e.y;
				t.z = e.z;
				if (_world.game == GameId::MartianDreams) { // sub_2662B: a thing is put on a square within three of the egg (three tries): not impassable terrain (flags 2 and 4), none of its kind there
					bool put = false;
					int mask = e.z == 0 ? 0x3FF : 0xFF;
					for (int tr = 0; tr < 3 && !put; ++tr) {
						int nx = (e.x + (int)(_rng.next() % 7) - 3) & mask, ny = (e.y + (int)(_rng.next() % 7) - 3) & mask;
						int terrain = _world.flags.flags1[_world.map.tile(e.z, nx, ny) & (TileFlags::TILES - 1)];
						if (terrain & 6)
							continue;
						std::vector<int> there;
						_world.objectsAt(nx, ny, e.z, there);
						bool same = false;
						for (int h : there)
							same |= !_world.objects[h].deleted && (_world.objects[h].type == o.type || _world.objects[h].type == 0x14B);
						if (same)
							continue;
						t.x = (uint16_t)nx;
						t.y = (uint16_t)ny;
						put = true;
					}
					if (!put)
						continue;
				}
				t.type = o.type;
				t.frame = o.frame;
				t.quantity = 1;
				t.quality = 0;
				t.actor = -1;
				t.parent = -1;
				_world.objects.push_back(t);
				_world.addToMap((int)_world.objects.size() - 1);
			}
		}
	}
	if (heard && _world.game == GameId::MartianDreams && !(dreaming && dreaming())) { // sub_2662B: a hostile one hatched: "You hear something to the <direction>!" (the egg's side of the party)
		const World::Obj &eg = _world.objects[egg];
		int dx = (int)eg.x - _eggPx, dy = (int)eg.y - _eggPy, ax = std::abs(dx), ay = std::abs(dy);
		int dir;
		if (ax >= 2 * ay)
			dir = dx < 0 ? 6 : 2;
		else if (ay >= 2 * ax)
			dir = dy < 0 ? 0 : 4;
		else
			dir = dy < 0 ? (dx < 0 ? 7 : 1) : (dx < 0 ? 5 : 3);
		static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
		_scroll.print(std::string("You hear something to the ") + NAMES[dir] + "!\n");
	}
}

// build_terrain_cache (16360) and egg_near_party (sub_36D4E): the eggs are looked at only when the map cache is made again, that is when (x - 16) & 0x3F8, (y - 16) & 0x3F8 or the level
// has changed from what it was; first unload_distant_objects (1AE72): things that are only for a while (object status 0x20) farther than twenty squares either way are used up (a creature of
// the temporary ones too), and an egg farther than that has its used-up bit (0x40) cleared; then every egg of the level inside the 40 x 40 squares of the cache that is not used up and is more than
// eight squares from the party in either direction (or is marked 0x20) is looked at (egg_used_up).
void Creatures::checkEggsU6(int px, int py, int pz, int hour) {
	const int mask = pz == 0 ? 0x3FF : 0xFF;
	const int ox = (px - 16) & 0x3F8, oy = (py - 16) & 0x3F8;
	if (_cacheX == ox && _cacheY == oy && _cacheZ == pz)
		return;
	_cacheX = ox;
	_cacheY = oy;
	_cacheZ = pz;
	unloadDistant(px, py, pz);
	if (!_scanned)
		scan();
	_eggPx = px;
	_eggPy = py;
	for (size_t n = 0; n < _eggs.size(); ++n) {
		const World::Obj e = _world.objects[_eggs[n]];
		if (e.deleted || e.z != pz || ((e.x - ox) & mask) >= 0x28 || ((e.y - oy) & mask) >= 0x28)
			continue;
		if (std::abs((int)e.x - px) > 8 || std::abs((int)e.y - py) > 8 || (e.status & 0x20))
			hatch(_eggs[n], hour);
	}
}

void Creatures::arrived(int px, int py, int pz, int hour) {
	if (_world.game != GameId::Ultima6)
		return;
	_cacheX = -1;
	checkEggsU6(px, py, pz, hour);
	const int mask = pz == 0 ? 0x3FF : 0xFF;
	const int ox = (px - 16) & 0x3F8, oy = (py - 16) & 0x3F8;
	_arrival = true;
	for (size_t n = 0; n < _eggs.size(); ++n) {
		const World::Obj e = _world.objects[_eggs[n]];
		if (e.deleted || e.z != pz || ((e.x - ox) & mask) >= 0x28 || ((e.y - oy) & mask) >= 0x28)
			continue;
		hatch(_eggs[n], hour);
	}
	_arrival = false;
}

void Creatures::unloadDistant(int px, int py, int pz) {
	const int mask = pz == 0 ? 0x3FF : 0xFF;
	ObjList &a = _world.actors;
	auto inside = [&](const World::Obj &o) { return o.z == pz && px - 20 <= (o.x & mask) && px + 20 > (o.x & mask) && py - 20 <= (o.y & mask) && py + 20 > (o.y & mask); };
	for (int actor = FIRST_TEMP_ACTOR; actor < ObjList::ACTORS; ++actor) {
		if (_world.actorFree(actor))
			continue;
		int k = _world.actorObject(actor);
		if (!inside(_world.objects[k])) {
			_world.deleteObject(k);
			a.hp[actor] = 0;
		}
	}
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		World::Obj &o = _world.objects[i];
		if (o.deleted || !o.onMap() || o.actor >= 0 || inside(o))
			continue;
		if (o.status & 0x20)
			_world.deleteObject((int)i); // (a thing made for a while: a fire, a body, what an egg grew)
		else if (o.type == EGG && (o.status & 0x40))
			o.status &= ~0x40;
	}
}

// check_eggs (SE sub_36F4E, MD sub_26CAE; called by refresh_party_view sub_18FAA / sub_2561C): as Ultima VI's, the eggs are looked at only when the map cache is made again, that is when
// (x - 16) & 0x3F8, (y - 16) & 0x3F8 or the level has changed from what it was; first the unload (sub_1BCF7: an egg farther than twenty squares either way has its used-up bit 0x40 cleared),
// then every egg of the level inside the 40 x 40 squares of the cache that is more than eight squares from the party in either direction is looked at (egg_hatch)
void Creatures::checkEggs(int px, int py, int pz, int hour) {
	if (_world.game == GameId::Ultima6) {
		checkEggsU6(px, py, pz, hour);
		return;
	}
	const int mask = pz == 0 ? 0x3FF : 0xFF;
	const int ox = (px - 16) & 0x3F8, oy = (py - 16) & 0x3F8;
	if (_cacheX == ox && _cacheY == oy && _cacheZ == pz)
		return;
	_cacheX = ox;
	_cacheY = oy;
	_cacheZ = pz;
	if (!_scanned)
		scan();
	for (size_t n = 0; n < _eggs.size(); ++n) {
		World::Obj &e = _world.objects[_eggs[n]];
		const int emask = e.z == 0 ? 0x3FF : 0xFF;
		if (e.deleted || e.z != pz || px - 20 > (e.x & emask) || px + 20 <= (e.x & emask) || py - 20 > (e.y & emask) || py + 20 <= (e.y & emask))
			e.status &= ~0x40;
	}
	_eggPx = px;
	_eggPy = py;
	for (size_t n = 0; n < _eggs.size(); ++n) {
		const World::Obj e = _world.objects[_eggs[n]];
		if (e.deleted || e.z != pz || ((e.x - ox) & mask) >= 0x28 || ((e.y - oy) & mask) >= 0x28)
			continue;
		if (std::abs((int)e.x - px) > 8 || std::abs((int)e.y - py) > 8)
			hatch(_eggs[n], hour);
	}
}

// Temporary actors that are far from the party disappear.
void Creatures::despawn(int px, int py, int pz) {
	if (_world.game == GameId::Ultima6)
		return; // (done with the eggs, when the map cache is made again: unloadDistant)
	ObjList &a = _world.actors;
	for (int actor = FIRST_TEMP_ACTOR; actor < ObjList::ACTORS; ++actor) {
		if (_world.actorFree(actor))
			continue;
		int k = _world.actorObject(actor);
		const World::Obj &o = _world.objects[k];
		if (o.z != pz || std::abs((int)o.x - px) > DESPAWN_RANGE || std::abs((int)o.y - py) > DESPAWN_RANGE) {
			_world.deleteObject(k);
			a.hp[actor] = 0;
		}
	}
}

// sub_29046: one step of an actor in a direction (0 north, clockwise, two for a quarter turn). The cost of leaving the square is paid whether the step works or not.
bool Creatures::stepDir(int actor, int dir) {
	int k = _world.actorObject(actor);
	const World::Obj o = _world.objects[k];
	dir &= 7;
	_world.spendMoves(actor, _world.moveCost(o.x, o.y, o.z));
	int mask = o.z == 0 ? 0x3FF : 0xFF;
	int nx = (o.x + DX[dir]) & mask, ny = (o.y + DY[dir]) & mask;
	if ((_world.actors.status[actor] & 0x80) && combatMode && combatMode() && (std::abs(_turnPx - nx) > 8 || std::abs(_turnPy - ny) > 8)) // actor_step 2908D: in combat a party member does not step more than eight squares from the leader (the cost is paid)
		return false;
	MoveRules rules;
	rules.partyMayShuffle = _shuffle;
	rules.avoidDamage = true; // every caller of sub_29046 passes 1: word_3F004 is set while the square is tried, so that no one walks onto a square that hurts
	if (!_movement.check(nx, ny, o.z, k, rules).passable)
		return false;
	_world.moveObject(k, nx, ny, o.z);
	_world.actors.movementFlags[actor] = (uint8_t)((_world.actors.movementFlags[actor] & ~7) | dir); // the way it faces
	_actors.face(actor, dir, true);
	return true;
}

// sub_291E0: a diagonal step between a vertical and a horizontal direction; one of the two squares it cuts across must be open as well as the square it ends on.
bool Creatures::stepDiag(int actor, int vertical, int horizontal) {
	int k = _world.actorObject(actor);
	const World::Obj o = _world.objects[k];
	if (o.type == 0x19D)
		return false;
	int dir = vertical == 0 && horizontal == 6 ? 7 : (vertical + horizontal) >> 1;
	_world.spendMoves(actor, _world.moveCost(o.x, o.y, o.z));
	int mask = o.z == 0 ? 0x3FF : 0xFF;
	int nx = (o.x + DX[dir]) & mask, ny = (o.y + DY[dir]) & mask;
	MoveRules rules;
	rules.avoidDamage = true; // word_3F004 = 1 for the three tries (291E0)
	rules.partyMayShuffle = true; // word_3F002 = 1 for the two squares it cuts across, 0 for the square it ends on
	bool open = _movement.check(nx, o.y, o.z, k, rules).passable || _movement.check(o.x, ny, o.z, k, rules).passable;
	rules.partyMayShuffle = false;
	if (!open || !_movement.check(nx, ny, o.z, k, rules).passable)
		return false;
	_world.moveObject(k, nx, ny, o.z);
	_actors.face(actor, dir, true);
	return true;
}

// sub_2F3C2: a tangle vine (0x16E) grows a step in a direction (0, 2, 4 or 6): not straight back the way it came (the facing in the low three bits of its flags), and only if the step works
// (sub_29046); it leaves a piece of itself (a thing 0x16E whose quantity high byte is the vine) on the square it left, whose frame comes from the table at ds:1BB8 by the way it came and the
// way it goes, and the head takes a frame for the new direction, one of four chosen at random
bool Creatures::vineGrow(int actor, int dir) {
	static const uint8_t FRAMES[18] = {1, 3, 1, 4, 5, 0, 4, 0, 1, 2, 1, 5, 2, 0, 3, 0, 119, 97};
	dir &= 6;
	int k = _world.actorObject(actor);
	const World::Obj o = _world.objects[k];
	int came = _world.actors.movementFlags[actor] & 7;
	if ((dir ^ came) == 4 || !stepDir(actor, dir))
		return false;
	int piece = makeThingOn(o.x, o.y, o.z, actor << 8, 0x20, 0x16E);
	_world.objects[piece].frame = FRAMES[came * 2 + (dir >> 1)];
	_world.objects[k].frame = FRAMES[(int)(_rng.next() % 4) + dir * 2];
	return true;
}

// sub_29317: a step towards a square. The side to step to along each axis comes from the signs of the differences (a random one when it is zero); whether to try the
// vertical or the horizontal step first is chosen at random in proportion to the distances (near the target, by which is longer); then the straight steps, the
// diagonal one and finally, now and then, a step the other way are tried until one works. Every try costs the moves of leaving the square.
bool Creatures::stepToward(int actor, int tx, int ty) {
	int k = _world.actorObject(actor);
	const World::Obj o = _world.objects[k];
	int dx = tx - o.x, dy = ty - o.y;
	if ((dx == 0 && dy == 0) || _world.actors.worktype[actor] == 0x0E) {
		_world.spendMoves(actor, 5);
		return false;
	}
	int horizontal = dx == 0 ? (_rng.next() % 2 ? 2 : 6) : (dx < 0 ? 6 : 2);
	int vertical = dy == 0 ? (_rng.next() % 2 ? 0 : 4) : (dy < 0 ? 0 : 4);
	int adx = std::abs(dx), ady = std::abs(dy);
	bool verticalFirst;
	if (adx < 4 && ady < 4)
		verticalFirst = adx < ady ? true : (adx == ady ? (_rng.next() % 2) != 0 : false);
	else
		verticalFirst = (1 + (int)(_rng.next() % (adx + ady))) > adx;
	bool moved;
	if (verticalFirst) {
		moved = stepDir(actor, vertical) || stepDiag(actor, vertical, horizontal) || stepDir(actor, horizontal);
		if (!moved && _rng.next() % 2 == 0)
			moved = stepDir(actor, horizontal ^ 4);
	} else {
		moved = stepDir(actor, horizontal) || stepDiag(actor, vertical, horizontal) || stepDir(actor, vertical);
		if (!moved && _rng.next() % 2 == 0)
			moved = stepDir(actor, vertical ^ 4);
	}
	if (!moved)
		_world.spendMoves(actor, _world.moveCost(o.x, o.y, o.z));
	return moved;
}

// wt_0x99 (2DD5E): the nearest actor of the other side within 8 squares (squared distance, ties by chance), or -1. The sides are the status bits 0x60: 0x40 the party's
// kind and 0x20 the monsters'; an actor with neither only fights the party when its worktype is 0x9B; retreating worktypes (7, 9, 0x13, 0x99, 0x9A) take anyone.
// With `strongest` (wt_combat_berserk, 2EC2A) the choice among the actors within eight squares is the one whose strength + dexterity + intelligence is the greatest, and an actor
// without a side fights anybody.
int Creatures::pickTarget(int actor, bool strongest) {
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	const World::Obj me = _world.objects[k];
	int side = a.status[actor] & 0x60, wt = a.worktype[actor];
	int best = -1, bestDist = 0x7FFF;
	for (int t = 0; t < ObjList::ACTORS; ++t) {
		int tk = _world.actorObject(t);
		if (t == actor || tk < 0 || _world.objects[tk].deleted || (a.status[t] & 0x10) || _world.objects[tk].z != me.z)
			continue;
		int ts = a.status[t] & 0x60;
		const bool se = _world.game == GameId::SavageEmpire; // sub_2C491: no worktype takes everyone; a fighter of no side goes for anyone that has one
		bool take = !se && (wt == 9 || wt == 0x9A || wt == 0x13 || wt == 7 || wt == 0x99);
		if (se) {
			if (side == 0)
				take = ts != 0;
			else if (side == 0x60)
				take = ts != 0 && ts != 0x60;
			else if (side == 0x40)
				take = (ts & 0x20) != 0;
			else
				take = (ts & 0x40) != 0;
		} else if (!take) {
			if (side == 0)
				take = wt == 0x9B && ts == 0x40;
			else if (side == 0x60 && ts == 0x60)
				take = false;
			else if (!ts)
				take = false;
			else if (side == 0x40 && !(ts & 0x20))
				take = false;
			else if (side == 0x20 && !(ts & 0x40))
				take = false;
			else
				take = true;
		}
		if (!take)
			continue;
		const World::Obj &o = _world.objects[tk];
		int ddx = std::abs((int)o.x - (int)me.x), ddy = std::abs((int)o.y - (int)me.y);
		if (std::max(ddx, ddy) > (se ? 11 : 8))
			continue;
		if (se && a.worktype[t] == 7 && !(std::abs((int)o.x - _turnPx) <= 5 && std::abs((int)o.y - _turnPy) <= 5)) // a sleeper only within five squares of the party
			continue;
		int d = ddx * ddx + ddy * ddy;
		if (strongest) {
			int sum = a.strength[t] + a.dexterity[t] + a.intelligence[t];
			if (sum > bestDist || best < 0) {
				bestDist = sum;
				best = t;
			}
			continue;
		}
		if (d < bestDist || (d == bestDist && _rng.next() % 2)) {
			bestDist = d;
			best = t;
		}
	}
	return best;
}

// One action of a creature the turn scheduler has picked (actor_worktype_act, 29BDA): wt_immobile (0xE), wt_wander (0xC, 0x8F) and wt_combat_assault (the rest here, 2DF2E):
// a target of the other side is fought when it is in reach (the distance table at ds:196C against the weapon's range, 10 moves for a blow) and approached otherwise;
// with no target the creature wanders, or (worktype 3) passes.
void Creatures::act(int actor, int px, int py, int pz) {
	(void)pz;
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0 || _world.objects[k].deleted || a.hp[actor] == 0) {
		a.moves[actor] = 0;
		return;
	}
	// actor_worktype_act (29BDA) at its end: an action that used up no moves costs 10
	_shuffle = false;
	int before = (int8_t)a.moves[actor];
	turn(actor, px, py);
	if ((int8_t)a.moves[actor] == before)
		_world.spendMoves(actor, 10);
}

// The turn of an actor. In the spin-offs the dispatcher (sub_29CE2, sub_27211) ends by spending ten moves when the routine it called has spent none
void Creatures::turn(int actor, int px, int py) {
	_turnPx = px;
	_turnPy = py;
	int before = (int8_t)_world.actors.moves[actor];
	if (!(ownTurn && ownTurn(actor)))
		turnInner(actor, px, py);
	if (_world.game != GameId::Ultima6 && (int8_t)_world.actors.moves[actor] == before)
		_world.spendMoves(actor, 10);
}

void Creatures::turnInner(int actor, int px, int py) {
	// Savage Empire (cs:4433 of sub_27211): the worktypes 15, 16 and 139-142 do nothing
	if (_world.game == GameId::SavageEmpire) {
		int w0 = _world.actors.worktype[actor];
		if (w0 == 0x0F || w0 == 0x10 || (w0 >= 0x8B && w0 <= 0x8E))
			return;
	}
	ObjList &a = _world.actors;
	const World::Obj o = _world.objects[_world.actorObject(actor)];
	int wt = a.worktype[actor];
	// the guards (0xF, 0x10, 0x8B-0x8E, actor_worktype_act 29ED9): half the turns are passed; otherwise a step in the direction the guard faces (at its post a guard of 0x8B-0x8E
	// goes the way its worktype says: north, east, south, west) and, if that is blocked, the opposite way
	if (wt == 0x0F || wt == 0x10 || (wt >= 0x8B && wt <= 0x8E)) {
		if (_rng.next() % 2 == 0) {
			_world.spendMoves(actor, 5);
			return;
		}
		int dir = a.movementFlags[actor] & 7;
		if (wt >= 0x8B) {
			const Schedule &sc = _world.schedule;
			Schedule::Entry e = sc.entry(sc.index[actor] + a.scheduleIndex[actor]);
			if (o.x == e.x && o.y == e.y)
				dir = (wt - 0x8B) * 2;
		}
		uint8_t saved = a.moves[actor];
		if (!stepDir(actor, dir)) {
			a.moves[actor] = saved; // (the moves of the failed step are given back)
			stepDir(actor, dir ^ 4);
		}
		return;
	}
	// wt_work_12 (29740, worktype 0x12): the member of the party nearest to the person is walked up to; once next to one the person goes back to its schedule (sub_298D0: the arrest
	// it would otherwise make depends on byte_48B40, which nothing sets)
	if (wt == 0x12) {
		if (workApproach(actor) >= 0)
			a.worktype[actor] = 0x81;
		return;
	}
	// the hourly bell (0x98) sounds when the clock has struck; nothing else is done
	if (wt == 0x98) {
		if (_world.game == GameId::Ultima6 && struck) { // actor_worktype_act case 0x98: the ringer strikes the hour (the bell swings while it does)
			tolls = struck;
			struck = 0;
		}
		_world.spendMoves(actor, 5);
		return;
	}
	// worktypes 0x96 and 0x97 with the player within 4 squares: the person walks up to the nearest member (wt_work_12) and, next to one, speaks to the party (sub_29B78 / sub_1EBEC) and goes back to work (0x90)
	if ((wt == 0x96 || wt == 0x97) && std::abs((int)o.x - px) < 5 && std::abs((int)o.y - py) < 5) {
		if (workApproach(actor) >= 0) {
			a.worktype[actor] = 0x90;
			_talkRequest = actor;
		}
		return;
	}
	if (wt == 0x90 || wt == 0x94 || wt == 0x96 || wt == 0x97) {
		work(actor);
		return;
	}
	// worktype 0x99: three turns in four the person works; otherwise it goes for the nearest foe within five squares of its place, waking one next to it (sub_2C20F) and going back to its place
	if (wt == 0x99) {
		const Schedule &sc = _world.schedule;
		Schedule::Entry e = sc.entry(sc.index[actor] + a.scheduleIndex[actor]);
		if (_rng.next() % 4 != 0) {
			work(actor);
			return;
		}
		int foe = pickTarget(actor);
		if (foe < 0) {
			work(actor);
			return;
		}
		const World::Obj &t = _world.objects[_world.actorObject(foe)];
		if (std::max(std::abs((int)t.x - e.x), std::abs((int)t.y - e.y)) >= 5) {
			work(actor);
			return;
		}
		if (std::max(std::abs((int)t.x - (int)o.x), std::abs((int)t.y - (int)o.y)) < 2) {
			wake(foe);
			stepToward(actor, e.x, e.y);
		} else {
			stepToward(actor, t.x, t.y);
		}
		return;
	}
	// wt_tangle (2F4E6, 0xD): the target of wt_0x99; within one square in both directions a vine strikes one time in two (10 moves). Within four squares, one time in four it grows towards
	// the target (sub_2F3C2: along the longer axis, else along the other); and then, or when it has no target in range, three turns in four it does nothing (its moves are gone) and one
	// in four it grows in a random direction (the way it faces is turned about)
	if (wt == 0x0D) {
		int foe = pickTarget(actor);
		if (foe >= 0) {
			const World::Obj &t = _world.objects[_world.actorObject(foe)];
			int dx = (int)t.x - (int)o.x, dy = (int)t.y - (int)o.y;
			if (std::abs(dx) < 2 && std::abs(dy) < 2 && _rng.next() % 2) {
				performAttack(actor, foe, -1);
				_world.spendMoves(actor, 10);
				return;
			}
			if (std::abs(dx) < 5 && std::abs(dy) < 5 && _rng.next() % 4 == 0) {
				bool along = std::abs(dx) > std::abs(dy);
				int first = along ? (dx > 0 ? 2 : 6) : (dy > 0 ? 4 : 0), second = along ? (dy > 0 ? 4 : 0) : (dx > 0 ? 2 : 6);
				if (!vineGrow(actor, first)) {
					vineGrow(actor, second);
					return;
				}
			}
		}
		if (_rng.next() % 4 != 0) {
			a.moves[actor] = 0;
			return;
		}
		int dir = (int)(_rng.next() % 4) * 2;
		if ((a.movementFlags[actor] & 7) == dir)
			dir ^= 4;
		vineGrow(actor, dir);
		return;
	}
	// wt_immobile (2F2DE, 0xE): one that is on a side tries sixteen squares of the 9 x 9 about it, chosen at random (two numbers, 0-8 each, for each), and strikes the first on which stands
	// somebody it may attack (attackable_actor_at) who is on a side, not its own (10 moves); otherwise five moves pass
	if (wt == 0x0E) {
		int sides = _world.game == GameId::Ultima6 ? a.status[actor] & 0x60 : 0; // (the spin-offs' own tables do not say this)
		if (sides) {
			for (int i = 0; i < 16; ++i) {
				int tx = (int)(_rng.next() % 9) + o.x - 4;
				int ty = (int)(_rng.next() % 9) + o.y - 4;
				int foe = _combat.targetAt(actor, tx, ty);
				if (foe < 0 || (a.status[foe] & 0x60) == sides || !(a.status[foe] & 0x60))
					continue;
				performAttack(actor, foe, pickWeapon(actor, foe));
				_world.spendMoves(actor, 10);
				return;
			}
		}
		_world.spendMoves(actor, 5);
		return;
	}
	// wt_combat_retreat (2EEC2, worktypes 7, 9, 0x13, 0x9A): more than 7 squares from the party (square_distance) its moves are gone; with no target (wt_0x99) it wanders (and no more is
	// done); with a target within 8 squares in both directions (worktype 7) or 3 (the others) it steps to the point opposite to it, and if that step fails (the moves it cost are given back)
	// it fights as wt_combat_assault does, except worktypes 9 and 0x9A; further off, one on the party's side (status bits 0x60 = 0x40) goes to the party's centre (except worktypes 9 and 0x9A),
	// the others wander. A retreating creature (7) then, one turn in four, recovers a hit point and, once it has a quarter of its hit points, returns to the worktype it had (12f1)
	if (wt == 7 || wt == 9 || wt == 0x13 || wt == 0x9A) {
		if (std::max(std::abs((int)o.x - px), std::abs((int)o.y - py)) > 7) {
			a.moves[actor] = 0;
			return;
		}
		int foe = pickTarget(actor);
		if (foe < 0) {
			wander(actor, px, py);
			return;
		}
		const World::Obj &t = _world.objects[_world.actorObject(foe)];
		int dx = (int)t.x - (int)o.x, dy = (int)t.y - (int)o.y, range = wt == 7 ? 8 : 3;
		if (std::abs(dx) < range && std::abs(dy) < range) {
			uint8_t saved = a.moves[actor];
			if (!stepToward(actor, o.x - dx, o.y - dy)) {
				a.moves[actor] = saved;
				if (a.worktype[actor] != 0x9A && a.worktype[actor] != 9)
					assault(actor, px, py);
			}
		} else if ((a.status[actor] & 0x60) == 0x40 && wt != 9 && wt != 0x9A) {
			stepToward(actor, _f.partyX, _f.partyY);
		} else {
			wander(actor, px, py);
		}
		if (a.worktype[actor] == 7 && _rng.next() % 4 == 0) {
			int most = std::max(1, std::min(255, a.level[actor] * 30));
			if (most > a.hp[actor])
				++a.hp[actor];
			if (a.hp[actor] * 4 / most > 0)
				a.worktype[actor] = _world.keptWorktype(actor);
		}
		return;
	}
	// wt_combat_like (2F06F, 0xA) and wt_combat_unfriendly (2F1A7, 0xB): with a party member less than three squares away in both directions, one turn in two (like: it steps to the
	// party's centre) or one in eight (unfriendly: it takes worktype 8 for good and fights as wt_combat_assault does) it acts; otherwise half the turns are five passed moves and half a walk
	// towards a spot ten squares off, along an axis and in a direction chosen by chance
	if (wt == 0x0A || wt == 0x0B) {
		bool near = false;
		for (int m = 0; m < a.partySize; ++m) {
			int mk = _world.actorObject(a.partyRoster[m]);
			if (mk >= 0 && std::abs((int)_world.objects[mk].x - (int)o.x) < 3 && std::abs((int)_world.objects[mk].y - (int)o.y) < 3)
				near = true;
		}
		if (near && _rng.next() % (wt == 0x0A ? 2 : 8) == 0) {
			if (wt == 0x0A) {
				stepToward(actor, _f.partyX, _f.partyY);
			} else {
				a.worktype[actor] = 8;
				assault(actor, px, py);
			}
			return;
		}
		if (_rng.next() % 2) {
			int tx = o.x, ty = o.y;
			bool horizontal = _rng.next() % 2 != 0;
			int off = _rng.next() % 2 ? 10 : -10;
			if (horizontal)
				tx += off;
			else
				ty += off;
			stepToward(actor, tx, ty);
		} else {
			_world.spendMoves(actor, 5);
		}
		return;
	}
	// the other worktypes of Ultima VI that actor_worktype_act (29BDA) does not know (0, 1, 2, 0x11, 0x14-0x81 ...) pass five moves
	if (_world.game == GameId::Ultima6 && !(wt >= 3 && wt <= 0x10) && wt != 0x8F && wt != 0x9B) {
		_world.spendMoves(actor, 5);
		return;
	}
	if (wt == 3)
		combatFront(actor, px, py);
	else if (wt == 4)
		combatRear(actor, px, py);
	else if (wt == 5)
		combatFlank(actor, px, py);
	else if (wt == 6)
		berserk(actor, px, py);
	else
		assault(actor, px, py);
}

// wt_combat_assault (2DF2E): see Creatures::act; the worktypes that are not handled elsewhere end here
void Creatures::assault(int actor, int px, int py) {
	ObjList &a = _world.actors;
	const World::Obj o = _world.objects[_world.actorObject(actor)];
	int wt = a.worktype[actor];
	int target = wt == 0x0C || wt == 0x8F ? -1 : pickTarget(actor, wt == 6);
	int weapon = wt == 0x0C || wt == 0x8F ? -1 : pickWeapon(actor, target); // sub_2DC33, also when there is nobody to fight
	if (target >= 0) {
		const World::Obj &t = _world.objects[_world.actorObject(target)];
		int dx = std::abs((int)t.x - (int)o.x), dy = std::abs((int)t.y - (int)o.y);
		int range = weaponReach(actor, weapon), gx = t.x, gy = t.y;
		if (dx < 8 && dy < 8 && DIST[dx][dy] <= range) {
			if (lineOfFire(actor, t.x, t.y, range)) {
				performAttack(actor, target, weapon);
				_world.spendMoves(actor, 10);
				return;
			}
			// no clear shot: a quarter turn about the target, the way chosen by chance
			if (_rng.next() % 2) {
				gx = o.x - ((int)t.y - o.y);
				gy = o.y + ((int)t.x - o.x);
			} else {
				gx = ((int)t.y - o.y) + o.x;
				gy = o.y - ((int)t.x - o.x);
			}
		}
		if (wt != 3 || (dx < 8 && dy < 8 && DIST[dx][dy] <= range))
			stepToward(actor, gx, gy);
		else
			_world.spendMoves(actor, 5);
		return;
	}
	if (wt == 3) {
		_world.spendMoves(actor, 5);
		return;
	}
	wander(actor, px, py);
}

// perform_attack (2D13D-2D7AD) for the actors of Ultima VI that act by themselves: a bow wants an arrow (0x37) and a crossbow a bolt (0x38) in the pack, else nothing is done; the attacker turns to the
// target (the longer way: west, east, north or south; a ship turns about its own way; the kinds 0x170-0x174 take the next pose of their frame); a shot (a missile) is stopped, silently, by the one
// next to the shooter that struck it (sub_2BA3E); a spell charge (0x150) or spellbook (0x39) casts its spell on the target (a wisp's 0x81 teleports it near the party), a spellbook costing
// its circle (from its spell number) in magic points and a level at least that; else the blow is the weapon's (attackWith).
void Creatures::performAttack(int actor, int target, int weaponObj) {
	if (_world.game != GameId::Ultima6) {
		_combat.attack(actor, target);
		return;
	}
	ObjList &a = _world.actors;
	int ka = _world.actorObject(actor), kd = _world.actorObject(target);
	if (ka < 0 || kd < 0)
		return;
	int type = _combat.typeOfWeapon(actor, weaponObj);
	auto holds = [&](int what) {
		std::vector<int> inv;
		_world.inventory(actor, inv, false);
		for (int i : inv)
			if (_world.objects[i].type == what)
				return true;
		return false;
	};
	if (((type == 0x29 || type == 0x36) && !holds(0x37)) || ((type == 0x2A || type == 0x32) && !holds(0x38)))
		return;
	int dx = (int)_world.objects[kd].x - (int)_world.objects[ka].x, dy = (int)_world.objects[kd].y - (int)_world.objects[ka].y;
	int dir = std::abs(dx) > std::abs(dy) ? (dx < 0 ? 6 : 2) : (dy < 0 ? 0 : 4);
	int own = _world.objects[ka].type;
	if (own == 0x19C) {
		if (((a.movementFlags[actor] & 6) ^ dir) & 2)
			dir = a.movementFlags[actor] & 7;
		else
			dir ^= 2;
	}
	a.movementFlags[actor] = (uint8_t)((a.movementFlags[actor] & 0xF8) | dir);
	_actors.face(actor, dir);
	if (own >= 0x170 && own <= 0x174) {
		World::Obj &o = _world.objects[ka];
		o.frame = (uint8_t)((o.frame & 0x0C) + 2);
	}
	if (type != 0x28 && type != 0x2F && _combat.isMissile(actor, target, type) && _combat.interferer(actor, _combat.timeStop && *_combat.timeStop > 0) >= 0)
		return;
	if (weaponObj >= 0 && (type == 0x150 || type == 0x39)) {
		int quality = _world.objects[weaponObj].quality;
		if (quality == 0x81 && own == 0x175) { // the wisp: put on the party's square and then near it; nothing of the kind is done if there is no room
			int ox = _world.objects[ka].x, oy = _world.objects[ka].y, oz = _world.objects[ka].z;
			_world.moveObject(ka, _turnPx, _turnPy, _fz);
			if (placeNear(ka, false, true)) {
				_scroll.print("Wisp teleports!" + std::string(1, (char)10));
			} else {
				_world.moveObject(ka, ox, oy, oz);
			}
			return;
		}
		if (type == 0x39) {
			int circle = quality / 16 + 1;
			if (a.unknown13f1[actor] < circle || a.level[actor] < circle)
				return;
			a.unknown13f1[actor] = (uint8_t)(a.unknown13f1[actor] - circle);
		}
		if (castCharge && castCharge(actor, quality, target, _world.objects[kd].x, _world.objects[kd].y)) {
			if (quality == 0x50)
				_scroll.print(_combat.nameOf(target) + " is charmed." + std::string(1, (char)10));
			else if (quality == 0x45)
				_scroll.print(_combat.nameOf(target) + " is paralyzed." + std::string(1, (char)10));
		}
		return;
	}
	_combat.attackWith(actor, target, type, false, weaponObj);
}

// wt_combat_berserk (2EC2A, worktype 6): the strongest (strength + dexterity + intelligence) of the actors within 8 squares that it may fight; none, it fights as wt_combat_assault does. One within the
// weapon's reach with a clear line is struck (10 moves); one in reach without is gone round by a quarter turn about it; one out of reach is walked up to; when the step fails (the moves
// it cost are given back) it fights as wt_combat_assault does. Five moves more are paid at the end, whatever was done.
void Creatures::berserk(int actor, int px, int py) {
	ObjList &a = _world.actors;
	const World::Obj o = _world.objects[_world.actorObject(actor)];
	int target = pickTarget(actor, true);
	if (target < 0) {
		assault(actor, px, py);
		_world.spendMoves(actor, 5);
		return;
	}
	const World::Obj &t = _world.objects[_world.actorObject(target)];
	int dx = std::abs((int)t.x - (int)o.x), dy = std::abs((int)t.y - (int)o.y);
	int weapon = pickWeapon(actor, target);
	int range = weaponReach(actor, weapon), gx = t.x, gy = t.y;
	if (dx < 8 && dy < 8 && DIST[dx][dy] <= range) {
		if (lineOfFire(actor, t.x, t.y, range)) {
			performAttack(actor, target, weapon);
			_world.spendMoves(actor, 10);
			_world.spendMoves(actor, 5);
			return;
		}
		if (_rng.next() % 2) {
			gx = o.x - ((int)t.y - o.y);
			gy = o.y + ((int)t.x - o.x);
		} else {
			gx = ((int)t.y - o.y) + o.x;
			gy = o.y - ((int)t.x - o.x);
		}
	}
	uint8_t saved = a.moves[actor];
	if (!stepToward(actor, gx, gy)) {
		a.moves[actor] = saved;
		assault(actor, px, py);
	}
	_world.spendMoves(actor, 5);
}

// wt_work (29134): one turn in eight a step, otherwise five moves passed; the step is along the axis the worker is further off its place on (a signed random number,
// from sub_28F37, decides between the two ways) so that it hovers about its schedule place
void Creatures::work(int actor) {
	ObjList &a = _world.actors;
	const World::Obj o = _world.objects[_world.actorObject(actor)];
	if (_rng.next() % 8 != 0) {
		_world.spendMoves(actor, 5);
		return;
	}
	const Schedule &sc = _world.schedule;
	Schedule::Entry e = sc.entry(sc.index[actor] + a.scheduleIndex[actor]);
	auto laplace = [&]() {
		int n = 0;
		while (_rng.next() % 2)
			++n;
		return _rng.next() % 2 ? -n : n;
	};
	int dx = (int)o.x - e.x, dy = (int)o.y - e.y, dir;
	if (std::abs(dy) - std::abs(dx) >= laplace())
		dir = laplace() > dy ? 4 : 0;
	else
		dir = laplace() > dx ? 2 : 6;
	stepDir(actor, dir);
}

// wt_work_12 (29740): the party member nearest the person (a squared distance under 50, ties by chance) that it can see is walked up to; its number once the person is next to it, else -1
int Creatures::workApproach(int actor) {
	ObjList &a = _world.actors;
	int cx = posX(_world, actor), cy = posY(_world, actor), best = 50, found = -1;
	for (int m = 0; m < a.partySize; ++m) {
		int member = a.partyRoster[m], k = _world.actorObject(member);
		if (k < 0 || _world.objects[k].deleted || (a.status[member] & 0x10) || !validTarget(actor, member))
			continue;
		int dx = _world.objects[k].x - cx, dy = _world.objects[k].y - cy, d = w16(w16(dx * dx) + w16(dy * dy));
		if (d < best || (d == best && _rng.next() % 2)) {
			best = d;
			found = member;
		}
	}
	if (found < 0) {
		stepToward(actor, _f.partyX, _f.partyY);
		return -1;
	}
	stepToward(actor, posX(_world, found), posY(_world, found));
	if (std::abs(posX(_world, found) - posX(_world, actor)) > 1 || std::abs(posY(_world, found) - posY(_world, actor)) > 1)
		return -1;
	return found;
}

// sub_2C20F: a sleeper wakes (its own sprite comes back); the one it is said to be about to be revealed to is noticed (movement flag 8) from the second time on
void Creatures::wake(int actor) {
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	if (_revealed) {
		// 2C224-2C2A2: one that is in the window of eleven squares gets the noise (effect 4)
		int px, py, pz;
		_world.avatarPosition(px, py, pz);
		int dx = _world.objects[k].x - px + 5, dy = _world.objects[k].y - py + 5;
		if (dx >= 0 && dx < 11 && dy >= 0 && dy < 11 && _combat.onSfx)
			_combat.onSfx(4, 0);
		if (actor < 0x100)
			a.movementFlags[actor] |= 8;
	}
	if (a.status[actor] & 0x04) {
		a.status[actor] &= ~0x04;
		_world.objects[k].type = a.baseObjFrame[actor] & 0x3FF;
		_world.objects[k].frame = (uint8_t)(a.baseObjFrame[actor] >> 10);
	}
	_revealed = true;
}

// sub_2C2E5 2C576-2C632 with sub_2C14F: a slime (movement class 0x30) that is hurt and lives divides: on one of up to eight random squares next to it (each try picks a square
// within one of it, its own square included) that it may enter, a copy of it (all its numbers, hit points as they are now) appears: "Slime divides!"
void Creatures::divide(int actor) {
	ObjList &a = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0 || actor >= 0x100 || MovementClasses::classOf(_world.objects[k].type) != 0x30)
		return;
	const World::Obj o = _world.objects[k];
	MoveRules rules;
	rules.partyMayShuffle = false;
	int mask = o.z == 0 ? 0x3FF : 0xFF;
	for (int tries = 0; tries < 8; ++tries) {
		int nx = (o.x + (int)(_rng.next() % 3) - 1) & mask, ny = (o.y + (int)(_rng.next() % 3) - 1) & mask;
		if (!_movement.check(nx, ny, o.z, k, rules).passable)
			continue;
		int n = spawn(o.type, a.worktype[actor], nx, ny, o.z);
		if (n < 0)
			return;
		int kn = _world.actorObject(n);
		_world.objects[kn].status = _world.objects[k].status;
		if (o.type != 0x177)
			_world.objects[kn].frame = _world.objects[k].frame;
		_world.objects[kn].quantity = _world.objects[k].quantity;
		_world.objects[kn].quality = _world.objects[k].quality;
		a.status[n] = a.status[actor];
		a.strength[n] = a.strength[actor];
		a.dexterity[n] = a.dexterity[actor];
		a.intelligence[n] = a.intelligence[actor];
		a.level[n] = a.level[actor];
		a.exp[n] = a.exp[actor];
		a.hp[n] = a.hp[actor];
		a.worktype[n] = a.worktype[actor];
		a.unknown12f1[n] = a.unknown12f1[actor];
		a.unknown13f1[n] = a.unknown13f1[actor];
		a.scheduleIndex[n] = a.scheduleIndex[actor];
		a.unknown18f1[n] = a.unknown18f1[actor];
		a.movementFlags[n] = a.movementFlags[actor];
		a.moves[n] = 0;
		_scroll.print("Slime divides!\n");
		return;
	}
}

// wt_wander (2954B)
void Creatures::wander(int actor, int px, int py) {
	ObjList &a = _world.actors;
	const World::Obj o = _world.objects[_world.actorObject(actor)];
	// wt_wander (2954B): a party member that is not on the leader's square walks towards the leader one turn in four
	if ((a.status[actor] & 0x80) && !(o.x == px && o.y == py) && _rng.next() % 4 == 0) {
		stepToward(actor, px, py);
		return;
	}
	// ... otherwise one turn in eight a step in a random one of the four directions, five moves passed else
	if (_rng.next() % 8 == 0)
		stepDir(actor, (_rng.next() % 4) * 2);
	else
		_world.spendMoves(actor, 5);
}

// sub_19FFD: the first living actor (from 1) standing on a square of the party's level, or -1
int Creatures::actorAt(int x, int y) const {
	for (int i = 1; i < ObjList::ACTORS; ++i) {
		int k = _world.actorObject(i);
		if (k < 0 || _world.objects[k].deleted || (_world.actors.status[i] & 0x10))
			continue;
		const World::Obj &o = _world.objects[k];
		if (o.x == x && o.y == y && o.z == _fz)
			return i;
	}
	return -1;
}

// sub_2B827: whether an actor can be a target of another: not invisible (but party members see each other), not dead, not the hidden kind (type 0x165, tile flags3 bit 0x10)
// and on the same level
bool Creatures::validTarget(int actor, int target) const {
	return _combat.validTarget(actor, target);
}

// sub_2BB2F: whether a missile flies from the actor to a square. APPROX(57): sub_37CBD flies it with its own Bresenham and may change the square it hits; here it is the
// pixel line of World::boltPath
bool Creatures::lineOfFire(int actor, int tx, int ty, int range) const {
	const World::Obj &o = _world.objects[_world.actorObject(actor)];
	std::vector<std::pair<int, int>> path;
	if (_world.boltPath(o.z, o.x, o.y, tx, ty, range, path))
		return true;
	// a target standing on a square that blocks is still struck from the square before it
	int lx = path.empty() ? o.x : path.back().first, ly = path.empty() ? o.y : path.back().second;
	return std::max(std::abs(lx - tx), std::abs(ly - ty)) <= 1;
}

// sub_2A4B6, once at the start of every round of turns: the party's centre (leaving out the members on worktypes 5 and 6) and its enemies' (the other side's actors within 24
// squares, those retreating (7) only within 5), the actor of each side that lies furthest ahead and furthest to either side (only the actors in the front, worktypes 2 and 3,
// count), and the first such actor of the other side.
void Creatures::formation(int px, int py, int pz) {
	ObjList &a = _world.actors;
	_heardThisRound = false;
	_fz = pz;
	_winX = (px - 16) & 0x3F8;
	_winY = (py - 16) & 0x3F8;
	auto X = [&](int i) { return posX(_world, i); };
	auto Y = [&](int i) { return posY(_world, i); };
	auto alive = [&](int i) {
		int k = _world.actorObject(i);
		return k >= 0 && !_world.objects[k].deleted;
	};
	int n = 0;
	long sumX = 0, sumY = 0;
	for (int m = 0; m < a.partySize; ++m) {
		int actor = a.partyRoster[m];
		if (!alive(actor) || a.worktype[actor] == 5 || a.worktype[actor] == 6)
			continue;
		++n;
		sumX += X(actor);
		sumY += Y(actor);
	}
	if (n) {
		_f.partyX = (int)((sumX + (a.partySize >> 1)) / n);
		_f.partyY = (int)((sumY + (a.partySize >> 1)) / n);
	} else {
		_f.partyX = px;
		_f.partyY = py;
	}
	n = 0;
	sumX = sumY = 0;
	for (int i = 1; i < ObjList::ACTORS; ++i) {
		if (!alive(i) || (a.status[i] & 0x10) || !(a.status[i] & 0x20))
			continue;
		int x = X(i), y = Y(i);
		if (a.worktype[i] == 7 && (std::abs(x - px) > 5 || std::abs(y - py) > 5))
			continue;
		if (std::abs(x - px) >= 24 || std::abs(y - py) >= 24)
			continue;
		++n;
		sumX += x;
		sumY += y;
	}
	_f.enemies = n;
	int facing = a.movementFlags[a.partyRoster[0]] & 7;
	if (n) {
		_f.enemyX = (int)((sumX + (n >> 1)) / n);
		_f.enemyY = (int)((sumY + (n >> 1)) / n);
		int vx = _f.enemyX - _f.partyX, vy = _f.enemyY - _f.partyY;
		int front = -0x8000, right = 0, left = 0, enemyRight = 0, enemyLeft = 0;
		_f.enemyRight = _f.enemyLeft = _f.lead = -1;
		for (int i = 0; i < ObjList::ACTORS; ++i) {
			if (!alive(i) || (a.status[i] & 0x10) || (a.worktype[i] != 3 && a.worktype[i] != 2))
				continue;
			int dx = X(i) - _f.partyX, dy = Y(i) - _f.partyY;
			int ahead = w16(w16(dx * vx) + w16(dy * vy)), across = w16(w16(dx * vy) - w16(dy * vx));
			if (a.status[i] & 0x80) {
				if (ahead > front) {
					front = ahead;
					_f.partyFront = i;
				}
				if (across > right) {
					right = across;
					_f.partyRight = i;
				}
				if (across < left) {
					left = across;
					_f.partyLeft = i;
				}
			} else {
				if (_f.lead < 0)
					_f.lead = i;
				if (across > enemyRight) {
					enemyRight = across;
					_f.enemyRight = i;
				}
				if (across < enemyLeft) {
					enemyLeft = across;
					_f.enemyLeft = i;
				}
			}
		}
	} else {
		_f.enemyX = px + DX[facing];
		_f.enemyY = py + DY[facing];
	}
	if (_f.enemyX == _f.partyX && _f.enemyY == _f.partyY) {
		_f.enemyX += DX[facing];
		_f.enemyY += DY[facing];
	}
}

// sub_2E0FE: the actor goes to its place in the line. The place is on the line across the way from the party's centre (from the leader, for a party member) to the enemies'
// (to the enemy that leads, for an enemy), as far along it as the leader of that line stands, and to the side the actor is already on; a place taken by someone else is
// shifted along the line, to whichever side lies nearer. Returns false when the actor has acted, true when it has not (it passed, or is in its place or the place lies
// outside the 40 x 40 squares), and then the caller goes on to fight.
bool Creatures::formationWalk(int actor, int px, int py) {
	ObjList &a = _world.actors;
	bool party = (a.status[actor] & 0x80) != 0;
	if (!(_f.enemies && _f.lead != 0) && !party) {
		_world.spendMoves(actor, 5);
		return true;
	}
	if (!party && _f.lead < 0) { // the original reads past the table here
		_world.spendMoves(actor, 5);
		return true;
	}
	auto X = [&](int i) { return posX(_world, i); };
	auto Y = [&](int i) { return posY(_world, i); };
	int cx = X(actor), cy = Y(actor);
	int ref, p0x, p0y, vx, vy;
	if (party) {
		ref = a.partyRoster[0];
		p0x = X(ref);
		p0y = Y(ref);
		vx = w16(_f.enemyX - p0x);
		vy = w16(_f.enemyY - p0y);
	} else {
		ref = _f.lead;
		p0x = _f.partyX;
		p0y = _f.partyY;
		vx = w16(X(ref) - p0x);
		vy = w16(Y(ref) - p0y);
	}
	int cross = w16(w16((cx - p0x) * vy) - w16((cy - p0y) * vx));
	bool onLeft = cross > 0;
	if (cross == 0)
		onLeft = _rng.next() % 2 != 0;
	int stepX = vy > 0 ? 1 : -1, stepY = vx > 0 ? -1 : 1;
	if (!onLeft) {
		stepX = -stepX;
		stepY = -stepY;
	}
	int along = w16(w16((X(ref) - p0x) * vx) + w16((Y(ref) - p0y) * vy));
	if (a.partyRoster[0] == ref)
		along = w16(along + std::abs(vx) + std::abs(vy));
	int len2 = w16(w16(vx * vx) + w16(vy * vy));
	if (len2 == 0)
		len2 = 1;
	int tx = w16(w16(along * vx) / len2) + p0x, ty = w16(w16(along * vy) / len2) + p0y;
	_shuffle = false;
	for (int guard = 0; guard < 400; ++guard) {
		if (tx < _winX || _winX + 0x27 < tx || ty < _winY || _winY + 0x27 < ty || (cx == tx && cy == ty)) {
			_shuffle = true;
			return true;
		}
		if (actorAt(tx, ty) < 0)
			break;
		int ax = w16(w16((tx + stepX - p0x) * vx) + w16((ty - p0y) * vy));
		int ay = w16(w16((tx - p0x) * vx) + w16((ty + stepY - p0y) * vy));
		if (std::abs(w16(ax - along)) < std::abs(w16(ay - along)))
			tx += stepX;
		else
			ty += stepY;
	}
	_shuffle = true;
	int saved = (int8_t)a.moves[actor];
	if (!stepToward(actor, tx, ty)) {
		a.moves[actor] = (uint8_t)saved;
		assault(actor, px, py);
		return false;
	}
	if (party && !(X(actor) == tx && Y(actor) == ty)) {
		if (_f.enemies == 0)
			a.moves[actor] = (uint8_t)saved;
		if (!stepToward(actor, tx, ty))
			assault(actor, px, py);
	}
	return false;
}

// wt_combat_front (2E454): the actor takes its place in the line; once there an enemy 8 or more squares from the party waits, the enemy that leads now and then (one turn in
// eight) goes for the party's centre, and everyone else fights as wt_combat_assault does
void Creatures::combatFront(int actor, int px, int py) {
	ObjList &a = _world.actors;
	if (!formationWalk(actor, px, py))
		return;
	if (!(a.status[actor] & 0x80)) {
		const World::Obj &o = _world.objects[_world.actorObject(actor)];
		if (std::max(std::abs((int)o.x - _f.partyX), std::abs((int)o.y - _f.partyY)) >= 8) {
			_world.spendMoves(actor, 5);
			return;
		}
		if (actor == _f.lead && _rng.next() % 8 == 0) {
			stepToward(actor, _f.partyX, _f.partyY);
			return;
		}
	}
	assault(actor, px, py);
}

// wt_combat_rear (2E4B9): the actor keeps behind the front line of its side (the front-line actors, worktype 3, of the same side): behind the foremost of them it moves
// along the line to the side the actor is not yet past the flank actors on; otherwise it steps back; a party member more than 3 squares from the player comes to the player.
// When it cannot move it fights.
void Creatures::combatRear(int actor, int px, int py) {
	ObjList &a = _world.actors;
	bool party = (a.status[actor] & 0x80) != 0;
	auto X = [&](int i) { return posX(_world, i); };
	auto Y = [&](int i) { return posY(_world, i); };
	int ref1, ref2, bx, by, vx, vy;
	if (party) {
		if (_f.enemies == 0) {
			stepToward(actor, px, py);
			return;
		}
		ref1 = _f.partyRight;
		ref2 = _f.partyLeft;
		bx = _f.partyX;
		by = _f.partyY;
		vx = _f.enemyX - _f.partyX;
		vy = _f.enemyY - _f.partyY;
	} else {
		if (_f.enemies == 0) {
			_world.spendMoves(actor, 5);
			return;
		}
		ref1 = _f.enemyLeft < 0 ? actor : _f.enemyLeft;
		ref2 = _f.enemyRight < 0 ? actor : _f.enemyRight;
		bx = _f.enemyX;
		by = _f.enemyY;
		vx = _f.partyX - _f.enemyX;
		vy = _f.partyY - _f.enemyY;
	}
	int foremost = 0x7FFF, side = a.status[actor] & 0x60;
	for (int i = 0; i < ObjList::ACTORS; ++i) {
		int k = _world.actorObject(i);
		if (k < 0 || _world.objects[k].deleted || (a.status[i] & 0x10) || a.worktype[i] != 3 || (a.status[i] & 0x60) != side)
			continue;
		int d = w16(w16((X(i) - bx) * vx) + w16((Y(i) - by) * vy));
		if (d < foremost)
			foremost = d;
	}
	int ax = X(actor), ay = Y(actor);
	int mine = w16(w16((ax - bx) * vx) + w16((ay - by) * vy));
	int saved = (int8_t)a.moves[actor];
	bool failed;
	if (party && std::max(std::abs(ax - px), std::abs(ay - py)) > 3) {
		failed = !stepToward(actor, px, py);
	} else if (mine >= foremost) {
		failed = !stepToward(actor, ax - vx, ay - vy);
	} else {
		int across = w16(w16((ax - bx) * vy) - w16((ay - by) * vx));
		int across1 = w16(w16((X(ref1) - bx) * vy) - w16((Y(ref1) - by) * vx));
		int across2 = w16(w16((X(ref2) - bx) * vy) - w16((Y(ref2) - by) * vx));
		if (across1 < across)
			failed = !stepToward(actor, ax - vy, ay + vx);
		else if (across2 > across)
			failed = !stepToward(actor, ax + vy, ay - vx);
		else
			failed = true;
	}
	if (failed) {
		a.moves[actor] = (uint8_t)saved;
		assault(actor, px, py);
	}
}

// wt_combat_flank (2E7E2): with enemies about (and, for an enemy, the player within 7 squares) the actor picks the foe that lies furthest to the side it is on of the line
// between the two sides (a foe must be one it can see, of the other side and near: within 7 of the player or within 5 of the actor; the retreating kinds only within 5 of the
// player), shoots it when it is in reach and the line of fire is clear, turns a quarter turn about it when it is not, and otherwise comes round at the side. Without
// enemies a party member only comes to within 2 squares of the player.
void Creatures::combatFlank(int actor, int px, int py) {
	ObjList &a = _world.actors;
	bool party = (a.status[actor] & 0x80) != 0;
	auto X = [&](int i) { return posX(_world, i); };
	auto Y = [&](int i) { return posY(_world, i); };
	int ax = X(actor), ay = Y(actor);
	if (_f.enemies == 0 || (!party && std::max(std::abs(ax - px), std::abs(ay - py)) > 7)) {
		int saved = (int8_t)a.moves[actor];
		if (party && std::max(std::abs(ax - px), std::abs(ay - py)) > 2)
			stepToward(actor, px, py);
		a.moves[actor] = (uint8_t)saved;
		_world.spendMoves(actor, 5);
		return;
	}
	int mySide = a.status[actor] & 0x60;
	int vx = _f.enemyX - _f.partyX, vy = _f.enemyY - _f.partyY;
	int cross = w16(w16((ax - _f.partyX) * vy) - w16((ay - _f.partyY) * vx));
	bool onLeft = cross > 0;
	if (cross == 0)
		onLeft = _rng.next() % 2 != 0;
	int sideX, sideY;
	if (onLeft) {
		sideX = vy;
		sideY = -vx;
	} else {
		sideX = -vy;
		sideY = vx;
		cross = -cross;
	}
	int best = -0x8000, foe = -1;
	for (int i = 0; i < ObjList::ACTORS; ++i) {
		int k = _world.actorObject(i);
		if (k < 0 || _world.objects[k].deleted || (a.status[i] & 0x10) || (a.status[i] & 0x60) == mySide || !validTarget(actor, i))
			continue;
		if (mySide == 0x40 && !(a.status[i] & 0x20))
			continue;
		if (mySide == 0x20 && !(a.status[i] & 0x40))
			continue;
		int tx = X(i), ty = Y(i), wt = a.worktype[i];
		if ((wt == 7 || wt == 9 || wt == 0x9A) && (tx < px - 5 || tx > px + 5 || ty < py - 5 || ty > py + 5))
			continue;
		if (!(std::abs(tx - px) <= 7 && std::abs(ty - py) <= 7) && (std::abs(tx - ax) > 5 || std::abs(ty - ay) > 5))
			continue;
		int c = w16(w16((tx - _f.partyX) * vy) - w16((ty - _f.partyY) * vx));
		if (!onLeft)
			c = -c;
		if (c > best) {
			best = c;
			foe = i;
		}
	}
	if (foe < 0) {
		wander(actor, px, py);
		return;
	}
	int tx = X(foe), ty = Y(foe);
	int weapon = pickWeapon(actor, foe), range = weaponReach(actor, weapon);
	int adx = std::abs(tx - ax), ady = std::abs(ty - ay);
	if (adx < 8 && ady < 8 && DIST[adx][ady] <= range) {
		if (lineOfFire(actor, tx, ty, range)) {
			performAttack(actor, foe, weapon);
			_world.spendMoves(actor, 10);
			return;
		}
		// no clear shot: a quarter turn about the foe, the way chosen by chance
		int gx, gy;
		if (_rng.next() % 2) {
			gx = ax - (ty - ay);
			gy = ay + (tx - ax);
		} else {
			gx = (ty - ay) + ax;
			gy = ay - (tx - ax);
		}
		tx = gx;
		ty = gy;
	} else {
		tx += sideX > 0 ? 1 : (sideX < 0 ? -1 : 0);
		ty += sideY > 0 ? 1 : (sideY < 0 ? -1 : 0);
	}
	int saved = (int8_t)a.moves[actor];
	if (!stepToward(actor, tx, ty)) {
		a.moves[actor] = (uint8_t)saved;
		assault(actor, px, py);
	}
}

} // namespace Ultima6
} // namespace Ultima6
