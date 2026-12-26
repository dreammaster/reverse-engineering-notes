// Savage Empire's Use command (cmd_use = sub_35E46 of its GAME.EXE, see docs/spinoffs.md): built like Ultima VI's, a table of object types whose handlers are blocks of code that end in a
// jump to loc_36508 (five moves, redraw). The table is 80 types at cs:8967 with the handler offsets 0xA2 bytes after it; the handlers are named here by the address of the routine they call.

#include "ultima6/describe.h"
#include "ultima6/equipment.h"
#include "ultima6/flight.h"
#include "ultima6/session.h"
#include "ultima6/stats_view.h"

#include <cstdio>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

namespace {

// sub_2E85C: the types a person may try to use (84 words at ds:11AA); the others are "Not possible."
const uint16_t SE_USABLE[84] = {0x3E, 0x2F, 0x12E, 0x133, 0xD6, 0x69, 0x6E, 0xD5, 0x67, 0xA, 0x6A, 0xEA, 0x5D, 0x6F, 0xC5, 0xA1, 0x66, 0x68, 0x6B, 0x6C, 0x6D, 0x2B, 0x71, 0x52, 0x4F, 0x50, 0x51,
								0x72, 0xF0, 0x78, 0x3F, 0x113, 0xCF, 0xC0, 0x3D, 0xBC, 0xD8, 0x83, 0xAD, 0xD4, 0x5E, 0x6, 0x3C, 0xCC, 0xF7, 0xFC, 0xDD, 0x94, 0x2C, 0x34, 0x19, 0xD9, 0x5F, 0xA5,
								0x6E, 0x88, 0x77, 0xBE, 0x3B, 0x31, 0x33, 0x14, 0x2A, 0x16, 0x89, 0xE9, 0xED, 0x32, 0x1D, 0x5C, 0x86, 0xBF, 0xD0, 0xD1, 0x56, 0x58, 0x57, 0x8F, 0xB1, 0xE5, 0x101,
								0xF2, 0xBA, 0xFE};

// The switch of cmd_use: object type -> the routine its handler calls (0 where the handler is a block of its own, named in seAction).
struct Handler {
	uint16_t type;
	uint32_t sub;
};
const Handler SE_HANDLERS[] = {
	{0x0A, 0x34F6B}, {0x14, 0x362F7}, {0x16, 0x36312}, {0x19, 0x32488}, {0x1D, 0x31436}, {0x2A, 0x34FDE}, {0x2B, 0x31293}, {0x2C, 0x32488}, {0x2F, 0x34783}, {0x31, 0x34D88}, {0x32, 0x31E67},
	{0x33, 0x34EDF}, {0x34, 0x32488}, {0x3B, 0x310AD}, {0x3C, 0x310AD}, {0x3D, 0x33EA5}, {0x3E, 0x33E52}, {0x3F, 0x354BC}, {0x4F, 0x33F4B}, {0x50, 0x33F4B}, {0x51, 0x33F4B}, {0x52, 0x33F4B},
	{0x56, 0x3646E}, {0x57, 0x3646E}, {0x58, 0x3646E}, {0x5C, 0x35C2E}, {0x5D, 0x31DF5}, {0x5E, 0x343E9}, {0x5F, 0x31C2D}, {0x66, 0x31DF5}, {0x67, 0x31DF5}, {0x68, 0x31DF5}, {0x69, 0x31DF5},
	{0x6A, 0x31DF5}, {0x6B, 0x31DF5}, {0x6C, 0x31DF5}, {0x6D, 0x31DF5}, {0x6E, 0x31DF5}, {0x6F, 0x31DF5}, {0x71, 0x31DF5}, {0x72, 0x31DF5}, {0x77, 0x31436}, {0x78, 0x31DF5}, {0x83, 0x31F60},
	{0x86, 0x33C06}, {0x88, 0x335A9}, {0x89, 0x31671}, {0x8F, 0x35B44}, {0x94, 0x3542B}, {0xA1, 0x353D0}, {0xA5, 0x33F9E}, {0xAD, 0x3215F}, {0xB1, 0x33B10}, {0xBA, 0x36206}, {0xBC, 0x361BA},
	{0xBE, 0x34147}, {0xBF, 0x33777}, {0xC0, 0x3204A}, {0xC5, 0x31DF5}, {0xCC, 0x34C0A}, {0xCF, 0x3623D}, {0xD0, 0x30ECC}, {0xD1, 0x35686}, {0xD4, 0x31B48}, {0xD5, 0x31DF5}, {0xD6, 0x31DF5},
	{0xD8, 0x35D54}, {0xE5, 0x33211}, {0xE9, 0x31C98}, {0xEA, 0x35150}, {0xED, 0x31C98}, {0xF0, 0x31671}, {0xF2, 0x3215F}, {0xF7, 0x3423A}, {0xFC, 0x35972}, {0xFE, 0x3215F}, {0x101, 0x3215F},
	{0x113, 0x346A8}, {0x12E, 0x34B00}, {0x133, 0x349A9}};

uint32_t handlerOf(int type) {
	for (const Handler &h : SE_HANDLERS)
		if (h.type == type)
			return h.sub;
	return 0;
}

} // namespace

bool Game::seUsable(int type) const {
	for (uint16_t t : SE_USABLE)
		if (t == type)
			return true;
	return false;
}

// sub_1ABE3: whether an actor is within five squares east or west and four north or south of the party's leader (the 11 x 9 squares of the view)
bool Game::seInView(int actor) const {
	int a = _world.actorObject(actor);
	int l = _world.actorObject(_world.actors.partyRoster[0]);
	if (a < 0 || l < 0)
		return false;
	return std::abs((int)_world.objects[a].x - (int)_world.objects[l].x) <= 5 && std::abs((int)_world.objects[a].y - (int)_world.objects[l].y) <= 4;
}

// sub_34DD4: a flash at a square (of the camera or a magnesium ribbon). Once the story has not yet come to it (flag 2 of actor 3 not set) and the ghost (actor 0x19) has not been seen (flag 0x80 of actor 0x35),
// a ghost within two squares to the west and one to the east (and the same north and south) of the flash starts to talk (its flag is 0x28), a ghost that is only in view whispers "Closer...".
// APPROX(79): the picture of the flash (the palette goes white for a moment) is not drawn
void Game::seFlash(int fx, int fy) {
	ObjList &al = _world.actors;
	if ((al.talkFlags[3] & 2) || (al.talkFlags[0x35] & 0x80) || !seInView(0x19))
		return;
	int g = _world.actorObject(0x19);
	int dx = fx - (int)_world.objects[g].x, dy = fy - (int)_world.objects[g].y;
	if (dx > 1 || dy > 1 || dx < -2 || dy < -2) {
		message("\nYou hear a barely audible voice whisper, \"Closer...\".\n");
		return;
	}
	al.talkFlags[0x19] = 0x28;
	al.talkFlags[0x35] |= 0x80;
	startTalk(0x19);
}

// sub_1B486: a new object lies on the map
int Game::seMake(int type, int x, int y, int z, int quantity, int quality) {
	World::Obj o;
	o.status = 0;
	o.x = (uint16_t)x;
	o.y = (uint16_t)y;
	o.z = (uint8_t)z;
	o.type = (uint16_t)type;
	o.frame = 0;
	o.quantity = (uint8_t)quantity;
	o.quality = (uint8_t)quality;
	o.actor = -1;
	o.parent = -1;
	_world.objects.push_back(o);
	_world.addToMap((int)_world.objects.size() - 1);
	return (int)_world.objects.size() - 1;
}

// sub_1AC47: the first object of the type on a square of the level the party is on, -1 if there is none
int Game::seFind(int type, int x, int y) const {
	std::vector<int> here;
	_world.objectsAt(x, y, z, here);
	for (size_t n = here.size(); n-- > 0;) // (the first of the original's chain is the last of objectsAt)
		if (_world.objects[here[n]].type == type && !_world.objects[here[n]].deleted)
			return here[n];
	return -1;
}

// sub_1B5FA into a container: a new thing inside
void Game::seFill(int container, int type, int quantity) {
	World::Obj o;
	o.status = ObjRecord::IN_CONTAINER;
	o.x = o.y = 0;
	o.z = 0;
	o.type = (uint16_t)type;
	o.frame = 0;
	o.quantity = (uint8_t)quantity;
	o.quality = 0;
	o.actor = -1;
	o.parent = container;
	_world.objects.push_back(o);
}

// sub_1B5FA with a quantity: the thing goes into the pack of the actor unless it would be too heavy (the original's "carrying too much already")
bool Game::seGive(int actor, int type, int quantity) {
	if (_world.carriedWeight(actor) + _world.weightOfType(type, quantity) > _world.actors.strength[actor] * 20)
		return false;
	_world.addToInventory(actor, type, 0, quantity);
	return true;
}

// cmd_use of Savage Empire after the object is chosen (the name is printed): "Not possible." for a type that is not usable at all, "Out of range!" beyond one square (a carried thing is
// always in reach), then the handler of the type; every handler ends with five moves. APPROX(79): the choice of the object by the cursor is the engine's, the clicks on the party panel and
// the terrain (a tree, lava, a yucca: sub_33DFF, sub_3215F, sub_33EF8) are not used; many handlers are not ported yet (seAction).
void Game::seUseObject(int idx) {
	pageLines(); // cmd_use of Savage Empire
	_seAsync = false;
	World::Obj &o = _world.objects[idx];
	bool usable = false;
	for (uint16_t t : SE_USABLE)
		usable |= t == o.type;
	if (!usable) {
		message("Not possible.\n");
		return;
	}
	uint32_t sub = handlerOf(o.type);
	if (sub)
		seAction(sub, idx);
	if (_pending != 'Y') // (a handler that asks "On " ends when the object is chosen)
		seEnd();
}

// loc_36508: five moves; the prompt comes after a handler that waited for a key
void Game::seEnd() {
	_world.spendMoves(actingActor(), 5);
	if (_seAsync) {
		_seAsync = false;
		prompt();
	}
}

// "On ": the cursor chooses an object; `then` is called with the object (-1 for an empty square, -2 when none was chosen) and the square
void Game::seAsk(std::function<void(int, int, int)> then) {
	message("On ");
	_seThen = then;
	_seAsync = true;
	_pending = 'Y';
	_cursor = true;
	_cx = _cy = 5;
}

// the object the cursor chose: the one on top of the square (a person too); its name is printed
void Game::seChosen(int tx, int ty) {
	int pick = seTargetAt(tx, ty);
	if (pick >= 0)
		message(Describe::object(_world, _world.objects[pick]) + "\n");
	std::function<void(int, int, int)> then = _seThen;
	_seThen = nullptr;
	if (then)
		then(pick, tx, ty);
	seEnd();
}

// the handler named by the routine it calls
void Game::seAction(uint32_t sub, int idx) {
	World::Obj &o = _world.objects[idx];
	int actor = actingActor();
	switch (sub) {
	case 0x31C2D: // drink the liquor: gone, one more on the drunkenness counter (byte_4226E, which counts down a minute at a time)
		_world.deleteObject(idx);
		if (_world.actors.globals.size() > 0x26)
			++_world.actors.globals[0x26];
		message("\nYou drink it.\n");
		break;
	case 0x31DF5: // eat: one of a stack goes, anything else is deleted
		message("\nYou eat the food.\n");
		consumeOne(idx);
		break;
	case 0x31C98: { // a raft (0xE9 lying about, or 0xED under the party: sub_31C98): not in solo mode, at least four members of whom four have a paddle (0x0C), else the refusals; boarded the party is the raft (the leader's body 0xED, frame 3, the others out of sight), left (Use on it) next to land (the raft's square or one of the three squares to its west and north that can be walked on: "Only next to land.") the raft (0xE9, with its hit points) is put down where it was
		// APPROX(79): the original keeps the raft as actor 0 beyond the roster, with the members inside it (sub_252BB, sub_25433, sub_1C4AB); here the leader's body takes its type as on Ultima VI's boats, and the party steps ashore onto the land square found
		ObjList &al = _world.actors;
		int mask = z == 0 ? 0x3FF : 0xFF;
		if (_aboard && o.actor >= 0) {
			int ox = o.x, oy = o.y, lx = -1, ly = -1;
			for (int dx = 0; dx < 2 && lx < 0; ++dx)
				for (int dy = 0; dy < 2 && lx < 0; ++dy) {
					int sx = (ox - dx) & mask, sy = (oy - dy) & mask;
					if (!(_world.flags.flags1[_world.map.tile(z, sx, sy) & (TileFlags::TILES - 1)] & 2)) {
						lx = sx;
						ly = sy;
					}
				}
			if (lx < 0) {
				message("\nOnly next to land.\n");
				break;
			}
			o.type = (uint16_t)_footType;
			o.frame = (uint8_t)_footFrame;
			int raft = seMake(0xE9, ox, oy, z, _shipQuantity, 0);
			_world.objects[raft].frame = 3;
			_aboard = false;
			for (int m = 0; m < al.partySize; ++m) {
				int k = _world.actorObject(al.partyRoster[m]);
				if (k >= 0) {
					_world.objects[k].status &= ~0x02;
					_world.moveObject(k, lx, ly, z);
				}
			}
			x = lx;
			y = ly;
			chooseMusic();
			break;
		}
		if (_solo >= 0) {
			message("Not in solo mode!\n");
			break;
		}
		if (al.partySize < 4) {
			message("You don't have enough people to paddle.\n");
			break;
		}
		int paddlers = 0;
		for (int m = 0; m < al.partySize && paddlers < 4; ++m)
			if (sePackItem(al.partyRoster[m], 0x0C) >= 0)
				++paddlers;
		if (paddlers < 4) {
			message("You would need at least four people carrying paddles to operate the raft effectively.\n");
			break;
		}
		World::Obj &me = _world.objects[_leaderObject];
		_footType = me.type;
		_footFrame = me.frame;
		me.type = 0xED;
		me.frame = 3;
		_shipQuantity = o.quantity;
		int vx = o.x, vy = o.y;
		_world.deleteObject(idx);
		_aboard = true;
		for (int m = 1; m < al.partySize; ++m) {
			int k = _world.actorObject(al.partyRoster[m]);
			if (k >= 0)
				_world.objects[k].status |= 0x02;
		}
		_world.moveObject(_leaderObject, vx, vy, z);
		x = vx;
		y = vy;
		chooseMusic();
		break;
	}
	case 0x34B00: { // a turtle (the creature 0x12E, sub_34B00): the acting member climbs on (its body becomes 0x133 with the turtle's frame, on the turtle's square, sub_34965); if that member is on a turtle already, another member next to the turtle does; none: "You're already on a turtle!"
		int rider = actor, tx = o.x, ty = o.y, turtleActor = o.actor, frame = o.frame;
		int rk = _world.actorObject(rider);
		if (rk >= 0 && _world.objects[rk].type == 0x133) {
			rider = -1;
			for (int m = 0; m < _world.actors.partySize && rider < 0; ++m) {
				int a = _world.actors.partyRoster[m], k = _world.actorObject(a);
				if (k >= 0 && std::abs((int)_world.objects[k].x - tx) <= 1 && std::abs((int)_world.objects[k].y - ty) <= 1 && _world.objects[k].type != 0x133)
					rider = a;
			}
			if (rider < 0) {
				message("\nYou're already on a turtle!\n");
				break;
			}
		}
		_world.deleteObject(idx);
		if (turtleActor >= 0)
			_world.actors.hp[turtleActor] = 0;
		int k = _world.actorObject(rider);
		_world.moveObject(k, tx, ty, z);
		_world.objects[k].type = 0x133;
		_world.objects[k].frame = (uint8_t)frame;
		if (k == _leaderObject) {
			x = tx;
			y = ty;
		}
		break;
	}
	case 0x349A9: { // a member on a turtle (0x133, sub_349A9): steps to a square of land next to it (the first of the eight round it that can be walked on), and the turtle (0x12E, friendly) is left in the water; "Only next to land!" if there is none
		if (o.actor < 0)
			break;
		int who = o.actor, ox = o.x, oy = o.y, mask = z == 0 ? 0x3FF : 0xFF, lx = -1, ly = -1;
		for (int dx = 0; dx < 3 && lx < 0; ++dx)
			for (int dy = 0; dy < 3 && lx < 0; ++dy) {
				if (dx == 1 && dy == 1)
					continue;
				int sx = (ox + dx - 1) & mask, sy = (oy + dy - 1) & mask;
				if (!(_world.flags.flags1[_world.map.tile(z, sx, sy) & (TileFlags::TILES - 1)] & 2)) {
					lx = sx;
					ly = sy;
				}
			}
		if (lx < 0) {
			message("\nOnly next to land!\n");
			break;
		}
		int k = _world.actorObject(who);
		_world.moveObject(k, lx, ly, z);
		_world.objects[k].type = _world.actors.baseObjFrame[who] & 0x3FF;
		_world.objects[k].frame = (uint8_t)(_world.actors.baseObjFrame[who] >> 10);
		if (k == _leaderObject) {
			x = lx;
			y = ly;
		}
		int turtle = _creatures.spawn(0x12E, 0x8F, ox, oy, z, false);
		if (turtle >= 0)
			_world.actors.status[turtle] = (uint8_t)((_world.actors.status[turtle] & 0x9F) | 0x40);
		break;
	}
	case 0x3542B: { // the jungle drum (sub_3542B): drumsticks (0x5B) must be in the pack, else "You have nothing with which to play the drum."; once the tribes are friends (flag 0x80 of the eleven actors 0x10, 0x11, 0x13, 0x14, 0x1B, 0x1D, 0x20, 0x22, 0x28, 0x30 and 0x35) and the drum has not been played (flag 8 of actor 1) it starts the story's last scene
		// APPROX(79): the scene itself (sub_2E1AC: its pictures and conversation) is not done; only its flag (8 of actor 1) is set
		if (sePackItem(actor, 0x5B) < 0) {
			message("You have nothing with which to play the drum.\n");
			break;
		}
		ObjList &al = _world.actors;
		static const int FRIENDS[11] = {0x10, 0x11, 0x13, 0x14, 0x1B, 0x1D, 0x20, 0x22, 0x28, 0x30, 0x35};
		bool all = !(al.talkFlags[1] & 8);
		for (int f : FRIENDS)
			all &= (al.talkFlags[f] & 0x80) != 0;
		if (all)
			al.talkFlags[1] |= 8;
		break;
	}
	case 0x34783: { // turtle bait (sub_34783): a turtle (0x12E, friendly, standing still) comes up on a water square (tiles with flag 1 and 2) next to the member: "You must be near water." if there is none (the bait is kept); in the lake (x 0x335-0x3ED, y 0xE7-0x1E7) it stays, anywhere else, or when no square is free, "Nothing takes the bait."; the bait is used up
		int me = _world.actorObject(actor);
		if (me < 0)
			break;
		int hx = _world.objects[me].x, hy = _world.objects[me].y, mask = z == 0 ? 0x3FF : 0xFF;
		bool water = false;
		int px = -1, py = -1;
		for (int dx = 0; dx < 3 && px < 0; ++dx)
			for (int dy = 0; dy < 3 && px < 0; ++dy) {
				if (dx == 1 && dy == 1)
					continue;
				int sx = (hx + dx - 1) & mask, sy = (hy + dy - 1) & mask;
				int f = _world.flags.flags1[_world.map.tile(z, sx, sy) & (TileFlags::TILES - 1)];
				water |= (f & 1) != 0;
				if (!(f & 1) || !(f & 2))
					continue;
				std::vector<int> there;
				_world.objectsAt(sx, sy, z, there);
				bool free = true;
				for (int i : there)
					free &= _world.objects[i].deleted || _world.objects[i].actor < 0; // (nobody stands there)
				if (free) {
					px = sx;
					py = sy;
				}
			}
		if (px < 0 && !water) {
			message("\nYou must be near water.\n");
			break;
		}
		bool lake = hx >= 0x335 && hx <= 0x3ED && hy >= 0xE7 && hy <= 0x1E7;
		if (px >= 0 && lake) {
			int turtle = _creatures.spawn(0x12E, 0, px, py, z, false);
			if (turtle >= 0)
				_world.actors.status[turtle] = (uint8_t)((_world.actors.status[turtle] & 0x9F) | 0x40);
		} else {
			message("\nNothing takes the bait.\n");
		}
		consumeOne(idx);
		break;
	}
	case 0x353D0: { // the sealed door: Yunapotli (actor 11) in the party and in view makes it slide open
		bool open = (_world.actors.status[0xB] & 0x80) && seInView(0xB);
		if (open) {
			message("\nYunapotli closes its eyes and appears to concentrate.");
			message("  There is a grinding noise froom the direction of the doors... ");
			_world.deleteObject(idx);
			message(" and they slide open!\n");
		} else {
			message("You can't budge it!\n");
		}
		break;
	}
	case 0x30ECC: { // a torch is lit in a free hand: one of the stack goes, a lit torch (0xD1) with 100 minutes in the quality is readied
		Equipment::Slots slots = Equipment::of(_world, actor);
		if (slots.twoHanded || (slots.object[2] >= 0 && slots.object[5] >= 0)) {
			message("\nYour hands are full.\n"); // (the original goes on to set the quality of whatever object its register held: left out)
			break;
		}
		consumeOne(idx);
		int n = _world.addToInventory(actor, 0xD1, 0, 1);
		World::Obj &lit = _world.objects[n];
		lit.status = (uint8_t)((lit.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
		lit.quantity = 1;
		lit.quality = 100;
		break;
	}
	case 0x361BA: { // a crate: shut (frame 1) it opens, else "Not possible."; then what is in it is looked for (sub_2EC8A)
		if (o.frame == 1)
			o.frame = 0;
		else
			message("Not possible.\n");
		seSearch(idx);
		break;
	}
	case 0x33F4B: // bones: a rib bone (0xD3)
	case 0x33E52: // a bean stalk: beans (0x6D)
	case 0x33EA5: { // a corn stalk: corn (0x6C)
		int type = sub == 0x33F4B ? 0xD3 : sub == 0x33E52 ? 0x6D : 0x6C;
		if (seGive(actor, type, 1))
			message(sub == 0x33F4B ? "\nYou got some rib bones.\n" : sub == 0x33E52 ? "\nYou got some beans from the plant.\n" : "\nYou got some corn from the plant.\n");
		else
			message("You are carrying too much already.\n");
		break;
	}
	case 0x34D88: // the notebook: Jimmy reads his shorthand, nobody else can
		if (_world.actors.baseObjFrame[actor] == 0x138) {
			message("\nJimmy says, \"Hey, boss, you'll never be able to figure out my ");
			message("shorthand.\"\n\n\"Why don't you just ask me what ");
			message("you want to know?\"\n");
		} else {
			message("\nYou can't read Jimmy's shorthand.\n");
		}
		break;
	case 0x34EDF: { // the camera: the film (the quality) counts down, the flash works without it
		bool carried = carriedObject(o);
		if (o.quality > 0) {
			--o.quality;
			message("\nYou take a picture.\n");
		} else {
			message("\nThe camera's out of film, ");
			message("but the flash still works.\n");
		}
		{
			int hk = carried ? _world.actorObject(actor) : idx;
			if (hk >= 0)
				seFlash(_world.objects[hk].x, _world.objects[hk].y);
		}
		break;
	}
	case 0x33B10: { // the wire screen: sifting at a square of the eight around the member where there is a 0xE7 gives ten of 0x7B (sulphur powder)
		int a = _world.actorObject(actor);
		if (a < 0)
			break;
		int px = _world.objects[a].x, py = _world.objects[a].y;
		bool made = false;
		for (int dx = 0; dx < 3 && !made; ++dx) {
			for (int dy = 0; dy < 3 && !made; ++dy) {
				if (dx == 1 && dy == 1)
					continue;
				if (seFind(0xE7, px + dx - 1, py + dy - 1) < 0)
					continue;
				message("\nYou made some sulphur powder.\n");
				if (!seGive(actor, 0x7B, 10))
					seMake(0x7B, px, py, z, 10);
				made = true;
			}
		}
		if (!made)
			message("\nThere is nothing to sift.\n");
		break;
	}
	case 0x362F7: // a rope: only in party mode (else "Not in solo mode!"), then sub_19505 takes the party to the square its quality names (table ds:4D4 + 4 x (9 + quality)) on level 1, where the hole gets its rope (frame 1)
		if (_solo != -1)
			message("Not in solo mode!\n");
		else
			seClimb(idx);
		break;
	case 0x36312: // a hole in the ceiling: frame 1 with the party together is the way up (sub_19505: table ds:4D4 by quality, level 0, or 2 for quality 8), frame 0 needs a rope from above
		if (_solo == -1 && o.frame == 1) {
			seClimb(idx);
		} else if (o.frame == 0) {
			message("\nYou need a rope dropped from above.\n");
		} else {
			message("Not in solo mode!\n");
		}
		break;
	case 0x36206: // a brazier with frame bit 2: "Not possible."; else the fire routine (sub_3215F)
		if (o.frame & 2)
			message("Not possible.\n");
		else
			seFire();
		break;
	case 0x3623D: // burnt logs: frame 0 "Not possible.", 1 starts a fire (frame 2), 2 the fire routine (sub_3215F)
		if (o.frame == 0) {
			message("Not possible.\n");
		} else if (o.frame == 1) {
			o.frame = 2;
			message("\nYou started a fire.\n");
		} else if (o.frame == 2) {
			seFire();
		}
		break;
	case 0x3215F: // an oven or a fire
		seFire();
		break;
	case 0x31F60: { // the digging stick: of the eight squares around the member the first with clay in the ground (terrain tile 0x20-0x2F or 0xBE: sub_2E5F9) gives a lump
		int a = _world.actorObject(actor);
		if (a < 0)
			break;
		int px = _world.objects[a].x, py = _world.objects[a].y;
		bool found = false;
		for (int dx = 0; dx < 3 && !found; ++dx) {
			for (int dy = 0; dy < 3 && !found; ++dy) {
				if (dx == 1 && dy == 1)
					continue;
				int tx = px + dx - 1, ty = py + dy - 1;
				int tile = _world.map.tile(z, tx & (z == 0 ? 0x3FF : 0xFF), ty & (z == 0 ? 0x3FF : 0xFF));
				if (!((tile >= 0x20 && tile <= 0x2F) || tile == 0xBE))
					continue;
				message("\nYou get some clay.\n");
				found = true;
				if (!seGive(actor, 0xC0, 1))
					seMake(0xC0, tx, ty, z, 1);
			}
		}
		if (!found)
			message("\nThere is nothing to dig!\n");
		break;
	}
	case 0x3204A: { // clay: one lump becomes a pot (0x84), in the pack if the clay was carried, else on the square of the clay (a carried one that does not fit is put at the member's feet)
		int a = _world.actorObject(actor);
		bool carried = carriedObject(o);
		int ox = o.x, oy = o.y;
		consumeOne(idx);
		if (carried) {
			if (!seGive(actor, 0x84, 1) && a >= 0)
				seMake(0x84, _world.objects[a].x, _world.objects[a].y, z, 1);
		} else {
			seMake(0x84, ox, oy, z, 1);
		}
		message("\nYou shaped a small, soft pot from the clay.\n");
		break;
	}
	case 0x335A9: { // the metal bucket: empty (frame 0) it takes tar from a tar pit or water from water next to the member; with water (frame 2) it is poured onto something
		int a = _world.actorObject(actor);
		if (a < 0)
			break;
		int px = _world.objects[a].x, py = _world.objects[a].y;
		int mask = z == 0 ? 0x3FF : 0xFF;
		if (o.frame == 2) { // sub_33364
			int bucket = idx;
			seAsk([this, bucket, actor](int obj, int tx, int ty) {
				World::Obj &b = _world.objects[bucket];
				auto empty = [&]() {
					for (size_t i = 0; i < _world.objects.size(); ++i)
						if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == bucket && _world.objects[i].type == 0x8C)
							_world.deleteObject((int)i);
					b.frame = 0;
				};
				if (obj == -2) {
					message("nothing!\n");
					return;
				}
				int ax = 0, ay = 0;
				int k = _world.actorObject(actor);
				if (k >= 0) {
					ax = _world.objects[k].x;
					ay = _world.objects[k].y;
				}
				if (obj >= 0 && !carriedObject(_world.objects[obj]) && (std::abs(tx - ax) > 1 || std::abs(ty - ay) > 1)) {
					message("Out of range!\n");
					return;
				}
				if (obj < 0) {
					int tile = _world.map.tile(z, tx & (z == 0 ? 0x3FF : 0xFF), ty & (z == 0 ? 0x3FF : 0xFF));
					message(Describe::article(_world, tile) + Describe::tileName(_world, tile, false) + "\n");
					empty();
					message("\nYou pour the water out.\n");
					return;
				}
				World::Obj &t = _world.objects[obj];
				if (t.type == 0xF2 || t.type == 0xFE) {
					empty();
					message("\nYou put the fire out.\n");
					_world.deleteObject(obj);
				} else if (t.type == 0xCF && t.frame == 2) {
					empty();
					message("\nYou put the fire out.\n");
					t.frame = 0;
				} else {
					empty();
					message("\nYou pour the water out.\n");
				}
			});
			break;
		}
		if (o.frame == 1) { // sub_32D11: tar poured onto cloth strips (0x86) tars as many as the bucket holds (the tar is used up as many as there are strips). APPROX(79): the fires it can start (eggs, nests, webs, the ground: sub_32B5E) are not ported
			int bucket = idx;
			seAsk([this, bucket, actor](int obj, int tx, int ty) {
				if (obj < 0) {
					message("No effect.\n");
					return;
				}
				if (!seReach(_world.objects[obj], tx, ty))
					return;
				if (_world.objects[obj].type != 0x86) {
					message("No effect.\n");
					return;
				}
				int tar = -1;
				for (size_t i = 0; i < _world.objects.size(); ++i)
					if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == bucket && _world.objects[i].type == 0x8B)
						tar = (int)i;
				int have = tar >= 0 ? _world.objects[tar].quantity : 0, strips = _world.objects[obj].quantity;
				int n = std::min(have, strips);
				message("cloth strips\n\nYou tarred some cloth strips.\n");
				bool held = carriedObject(_world.objects[obj]) && _world.objects[obj].parent == actor;
				int sx = _world.objects[obj].x, sy = _world.objects[obj].y;
				if (!held || !seGive(actor, 0xBF, n))
					seMake(0xBF, sx, sy, z, n);
				if (have >= strips)
					_world.deleteObject(obj);
				else
					_world.objects[obj].quantity = (uint8_t)(strips - have);
				if (have <= strips) { // the bucket is empty now
					for (size_t i = 0; i < _world.objects.size(); ++i)
						if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == bucket && _world.objects[i].type == 0x8B)
							_world.deleteObject((int)i);
					_world.objects[bucket].frame = 0;
				} else {
					_world.objects[tar].quantity = (uint8_t)(have - strips);
				}
			});
			break;
		}
		bool got = false;
		for (int dx = 0; dx < 3 && !got; ++dx) {
			for (int dy = 0; dy < 3 && !got; ++dy) {
				if (dx == 1 && dy == 1)
					continue;
				int sx = (px + dx - 1) & mask, sy = (py + dy - 1) & mask;
				std::vector<int> here;
				_world.objectsAt(sx, sy, z, here);
				int top = here.empty() ? -1 : (int)_world.objects[here.back()].type;
				if (top == 0xE5) { // a tar pit
					seFill(idx, 0x8B, 10);
					o.frame = (uint8_t)(o.frame + 1);
					message("\nYou got some tar in the bucket.\n");
					got = true;
				} else {
					// (the original asks the terrain of the square (x, y - dx + dy), a slip of its own)
					int tile = _world.map.tile(z, sx, (py + dy - dx) & mask);
					bool water = (_world.flags.flags1[tile & (TileFlags::TILES - 1)] & 1) || top == 0xA2 || top == 0xC8 || top == 0xA6 || top == 0x96 || top == 0x97;
					if (water) {
						seFill(idx, 0x8C, 10);
						o.frame = (uint8_t)(o.frame + 2);
						message("\nYou got some water in the bucket.\n");
						got = true;
					}
				}
			}
		}
		if (!got)
			message("\nThere is nothing to get in the bucket.\n");
		break;
	}
	case 0x31B48: { // the fishing pole: deep water (terrain 0x0C) on the diagonal through the member's square (the original asks (x + i - 1, y + i - 1) for both loops), a catch one time in five
		int a = _world.actorObject(actor);
		if (a < 0)
			break;
		int px = _world.objects[a].x, py = _world.objects[a].y;
		int mask = z == 0 ? 0x3FF : 0xFF;
		bool found = false;
		for (int i = 0; i < 3 && !found; ++i) {
			for (int j = 0; j < 3 && !found; ++j) {
				if (i == 1 && j == 1)
					continue;
				if (_world.map.tile(z, (px + i - 1) & mask, (py + i - 1) & mask) != 0x0C)
					continue;
				found = true;
				if (_rng.next() % 5 == 0 && seGive(actor, 0xD5, 1))
					message("\nYou caught a fish!\n");
				else
					message("\nYou didn't get a fish.\n");
			}
		}
		if (!found)
			message("\nYou need to stand next to deep water.\n");
		break;
	}
	case 0x33C06: // a cloth strip binds wounds: 1 to 5 hit points back
	case 0x35972: { // a crystal heals completely and cures poison
		bool crystal = sub == 0x35972;
		int strip = idx;
		seAsk([this, strip, crystal](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.actor < 0 && t.type != 0xF8 && t.type != 0xF9) {
				message("nothing\n");
				return;
			}
			if (t.actor < 0) {
				message("a body.\n\nThat person is beyond help.\n");
				return;
			}
			int who = t.actor;
			std::string name = Describe::object(_world, t);
			message(name + "\n");
			int most = seMaxHp(who);
			int hp = _world.actors.hp[who];
			if (most <= hp) {
				message(crystal ? "\n" + name + " Doesn't need any help.\n" : "\n" + name + " doesn't need any help.\n");
				return;
			}
			if (crystal) {
				_world.actors.hp[who] = (uint8_t)most;
				_world.actors.status[who] &= 0xF7;
				message("\n" + name + " is healed.\n");
			} else {
				int add = seRoll(1, 5);
				_world.actors.hp[who] = (uint8_t)(most > hp + add ? hp + add : most);
				message("\n" + name + "'s wounds are bound.\n");
			}
			World::Obj &s = _world.objects[strip];
			if (s.quantity > 1)
				--s.quantity;
			else
				_world.deleteObject(strip);
		});
		break;
	}
	case 0x31436: { // hammers: on a boulder (0xAC) a piece of rock flakes off, on cold burnt logs (0xCF, frame 0) charcoal is made
		int actorNo = actor;
		seAsk([this, actorNo](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			int a = _world.actorObject(actorNo);
			int px = a >= 0 ? _world.objects[a].x : 0, py = a >= 0 ? _world.objects[a].y : 0;
			if (t.type == 0xAC) {
				if (seTooWeak(seStrength(actorNo))) {
					message("\nGlanced off!\n");
					return;
				}
				message("\nA piece of rock flakes off.\n");
				if (!seGive(actorNo, 0x3A, 1))
					seMake(0x3A, px, py, z, 1);
			} else if (t.type == 0xCF && t.frame == 0) {
				int count = seRoll(1, seStrength(actorNo));
				int stack = -1;
				for (size_t i = 0; i < _world.objects.size() && stack < 0; ++i) {
					const World::Obj &c = _world.objects[i];
					if (!c.deleted && c.type == 0x81 && carriedObject(c) && c.parent == actorNo && c.quantity + count <= 255)
						stack = (int)i;
				}
				if (stack < 0) {
					message("\nYou made some charcoal.\n");
					if (!seGive(actorNo, 0x81, count))
						seMake(0x81, px, py, z, count);
				} else {
					_world.objects[stack].quantity = (uint8_t)(_world.objects[stack].quantity + count);
				}
			} else {
				message("No effect.\n");
			}
		});
		break;
	}
	case 0x31293: { // the bell: on a tame, still unbelled dinosaur (0x118, frames 0D / 11: the second kind points at its head by the quality) it is hung round its neck
		int bell = idx;
		seAsk([this, bell](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.type != 0x118 || (t.frame != 0x0D && t.frame != 0x11)) {
				message("No effect.\n");
				return;
			}
			int who = t.frame == 0x11 ? t.quality : t.actor;
			if (who < 0 || who > 255)
				return;
			if (!(_world.actors.status[who] & 4)) {
				message("No effect.\n");
				return;
			}
			if (_world.actors.talkFlags[who]) {
				message("\nIt already has a bell on its neck.\n");
				return;
			}
			_world.deleteObject(bell);
			_world.actors.talkFlags[who] = 0xFF;
			message("\nYou put the bell on the dinosaur's neck.\n");
			if (who == 0xB5)
				_world.actors.talkFlags[0x14] |= 0x80;
		});
		break;
	}
	case 0x354BC: { // the jug of plachta: on a spear (0x1A) it makes the spear of Shamap (type 1) in the member's pack (else at the member's feet); the jug is used up
		int jug = idx;
		seAsk([this, jug, actor](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.type != 0x1A) {
				message("No effect.\n");
				return;
			}
			int a = _world.actorObject(actor);
			int px = a >= 0 ? _world.objects[a].x : 0, py = a >= 0 ? _world.objects[a].y : 0;
			bool held = carriedObject(t) && t.parent == actor;
			if (t.quantity > 1)
				--t.quantity;
			else
				_world.deleteObject(obj);
			if (!held || !seGive(actor, 1, 1))
				seMake(1, px, py, z, 1);
			_world.deleteObject(jug);
		});
		break;
	}
	case 0x34FDE: { // the vine: on a hole (0xA8) a rope (0x14) hangs from the square up and to the left, with the quality of the hole; else "You can't use a rope here!"
		int vine = idx;
		seAsk([this, vine](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.type != 0xA8) {
				message("\nYou can't use a rope here!\n");
				return;
			}
			int quality = t.quality, hx = t.x, hy = t.y;
			_world.deleteObject(vine);
			seMake(0x14, hx - 1, hy - 1, z, 0, quality);
		});
		break;
	}
	case 0x343E9: { // the fire extinguisher: puts out a fire (0xF2, 0xFE: gone) or burning logs (0xCF frame 2: frame 0); on lava next to the member it hardens (an object 0x39 whose frame is the place of the tile in the table of lava tiles)
		seAsk([this](int obj, int tx, int ty) {
			static const int LAVA[15] = {0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0xAA, 0xAB};
			if (obj >= 0) {
				World::Obj &t = _world.objects[obj];
				if (!seReach(t, tx, ty))
					return;
				if (t.type == 0xF2 || t.type == 0xFE) {
					sfx(0x1D);
					message("\nYou put the fire out.\n");
					_world.deleteObject(obj);
				} else if (t.type == 0xCF && t.frame == 2) {
					sfx(0x1D);
					message("\nYou put the fire out.\n");
					t.frame = 0;
				} else {
					message("No effect.\n");
				}
				return;
			}
			if (obj != -1)
				return;
			int a = _world.actorObject(actingActor());
			if (a >= 0 && (std::abs(tx - (int)_world.objects[a].x) > 1 || std::abs(ty - (int)_world.objects[a].y) > 1)) {
				message("Out of range!\n");
				return;
			}
			int mask = z == 0 ? 0x3FF : 0xFF;
			int tile = _world.map.tile(z, tx & mask, ty & mask);
			int at = -1;
			for (int i = 0; i < 15; ++i)
				if (LAVA[i] == tile)
					at = i;
			if (at < 0) {
				message("nothing!\n");
				return;
			}
			if (z == 3) {
				message("\nThe lava is too far below you.\n");
				return;
			}
			sfx(0x1D);
			message("Lava\n");
			message("You harden some of the lava.\n");
			int n = seMake(0x39, tx, ty, z, 0);
			_world.objects[n].frame = (uint8_t)at;
		});
		break;
	}
	case 0x32488: { // knives and scissors: cloth (0xB4) becomes ten strips; the dead (0x118, by frame) are butchered; a body part (0xF9) loses its feathers (frame 15) or is made a mess of (frame 11)
		int knife = actor;
		seAsk([this, knife](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			int a = _world.actorObject(knife);
			int px = a >= 0 ? _world.objects[a].x : 0, py = a >= 0 ? _world.objects[a].y : 0;
			int x = t.x, y = t.y;
			// something lands in the pack, or on the square if it does not fit
			auto give = [&](int type, int quantity, int sx, int sy) {
				if (!seGive(knife, type, quantity))
					seMake(type, sx, sy, z, quantity);
			};
			auto gore = [&](int sx, int sy) {
				int n = seMake(0xF8, sx, sy, z, 0);
				_world.objects[n].frame = (uint8_t)seRoll(0, 2);
			};
			auto meat = [&]() {
				message("\nYou cut up some meat.\n");
				give(0x6E, seRoll(2, 7), x, y);
			};
			if (t.type == 0xB4) {
				bool held = carriedObject(t) && t.parent == knife;
				if (!held || !seGive(knife, 0x86, 10))
					seMake(0x86, px, py, z, 10);
				World::Obj &cloth = _world.objects[obj]; // (the creation above may have moved the vector)
				if (cloth.quantity > 1)
					--cloth.quantity;
				else
					_world.deleteObject(obj);
				message("\nYou made some cloth strips.\n");
			} else if (t.type == 0x118) {
				// what each frame (1 to 47) of the dead is: G ghoul, H tough hide, M meat, C clank, S big cat, X a mess, B meat and a skeleton
				static const char KIND[48] = "G.HH.H.HH.H...H.H...M.CCC.HH.HH.H.H.S.M.M.H.MXB";
				int f = t.frame;
				char k = f >= 1 && f <= 47 ? KIND[f - 1] : '.';
				switch (k) {
				case 'G':
					message("\nYou ghoul!\n");
					break;
				case 'H':
					message("\nThe hide is too tough.\n");
					break;
				case 'C':
					message("\nClank!\n");
					break;
				case 'M': {
					int bones = seMake(0x52, x, y, z, 0);
					_world.objects[bones].frame = 1;
					gore(x, y);
					gore(x - 1, y);
					_world.deleteObject(obj);
					meat();
					break;
				}
				case 'B': {
					seMake(0x50, x, y, z, 0);
					gore(x, y);
					_world.deleteObject(obj);
					meat();
					break;
				}
				case 'S': {
					int bones = seMake(0x52, x, y, z, 0);
					_world.objects[bones].frame = 1;
					gore(x, y);
					gore(x - 1, y);
					_world.deleteObject(obj);
					message("\nYou skinned the big cat.\n");
					give(0x6E, seRoll(2, 7), x, y);
					give(0x5C, 1, x, y);
					break;
				}
				case 'X':
					message("\nYou make a mess.\n");
					seMake(0xF8, x, y, z, 0);
					break;
				default:
					break;
				}
			} else if (t.type == 0xF9) {
				if (t.frame == 0x0F) {
					gore(x, y);
					_world.deleteObject(obj);
					message("\nYou remove the feathers.\n");
					give(0x30, seRoll(5, 20), x, y);
				} else if (t.frame == 0x0B) {
					message("\nYou make a mess.\n");
					seMake(0xF8, x, y, z, 0);
				} else {
					message("\nYou ghoul!\n");
				}
			} else {
				message("No effect.\n");
			}
		});
		break;
	}
	case 0x34F6B: { // a magnesium ribbon: one is used up and it flashes at the member's square (sub_34DD4, as for the camera)
		consumeOne(idx);
		int hk = _world.actorObject(actor);
		if (hk >= 0)
			seFlash(_world.objects[hk].x, _world.objects[hk].y);
		break;
	}
	case 0x35B44: { // the machine: a gem (0x48, 0x49 or 0x4A) from the member's pack goes in and an 0xC5 comes out on the machine's square
		int mx = o.x, my = o.y;
		int gem = -1;
		for (size_t i = 0; i < _world.objects.size() && gem < 0; ++i) {
			const World::Obj &c = _world.objects[i];
			if (!c.deleted && (c.type == 0x48 || c.type == 0x49 || c.type == 0x4A) && carriedObject(c) && c.parent == actor)
				gem = (int)i;
		}
		if (gem < 0) {
			message("\nYou don't have any gems.\n");
			break;
		}
		consumeOne(gem);
		sfx(0x20);
		message("\nYou put a gem in the machine.\n");
		seMake(0xC5, mx, my, z, 1);
		break;
	}
	case 0x35150: { // a sliding door (0xEA): frames 1 and 3 slide it one square east / south (to frame 5 / 7) unless something solid is there, frames 5 and 7 slide it back (to frame 1 / 3)
		int f = o.frame, ox = o.x, oy = o.y;
		int mask = z == 0 ? 0x3FF : 0xFF;
		if (f == 1 || f == 3) {
			int nx = (ox + (f == 1 ? 1 : 0)) & mask, ny = (oy + (f == 3 ? 1 : 0)) & mask;
			std::vector<int> here;
			_world.objectsAt(nx, ny, z, here);
			bool blocked = false;
			for (int i : here) {
				const World::Obj &c = _world.objects[i];
				if (c.deleted || c.type == 0xEA || c.type == 0xEC || c.type == 0xE2)
					continue;
				if (!(_world.flags.flags2[(_world.baseTile.firstTile[c.type & 0x3FF] + c.frame) & (TileFlags::TILES - 1)] & 0x10))
					blocked = true;
			}
			if (blocked) {
				message("\nThe door is blocked.\n");
				break;
			}
			_world.moveObject(idx, nx, ny, z);
			_world.objects[idx].frame = (uint8_t)(f + 4);
		} else if (f == 5) {
			_world.moveObject(idx, (ox - 1) & mask, oy, z);
			_world.objects[idx].frame = 1;
			// the door at 184,235 on the surface lets actor 4, if in view and not yet met, join and talk (sub_1F870)
			if (ox == 0x184 && oy == 0x235 && z == 0 && !(_world.actors.talkFlags[4] & 0x10) && seInView(4)) {
				_world.actors.status[4] &= 0xFB;
				_world.actors.talkFlags[4] |= 0x10;
				_world.joinParty(4);
				startTalk(4); // sub_1F870(1, 4, leader)
			}
		} else if (f == 7) {
			_world.moveObject(idx, ox, (oy - 1) & mask, z);
			_world.objects[idx].frame = 3;
		}
		break;
	}
	case 0x33777: { // tarred cloth: "On -" a log (0xCE) it makes a torch (0xD0); on a fired pot (0x85) with five pinches of gunpowder (0xCC) a grenade (0x89)
		int cloth = idx;
		seAsk([this, cloth, actor](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			if (!seReach(_world.objects[obj], tx, ty))
				return;
			int type = _world.objects[obj].type;
			bool held = carriedObject(_world.objects[obj]) && _world.objects[obj].parent == actor;
			int a = _world.actorObject(actor);
			int px = a >= 0 ? _world.objects[a].x : 0, py = a >= 0 ? _world.objects[a].y : 0;
			auto one = [&](int i) {
				World::Obj &u = _world.objects[i];
				if (u.quantity > 1)
					--u.quantity;
				else
					_world.deleteObject(i);
			};
			auto product = [&](int made) {
				if (held) {
					one(obj);
					if (!seGive(actor, made, 1))
						seMake(made, px, py, z, 1);
				} else {
					seMake(made, tx, ty, z, 1);
					one(obj);
				}
			};
			if (type == 0xCE) {
				message("\nYou make a torch\n");
				one(cloth);
				product(0xD0);
			} else if (type == 0x85) {
				int powder = sePackItem(actor, 0xCC);
				if (powder < 0 || _world.objects[powder].quantity < 5) {
					message("\nYou need five pinches of gunpowder to make a grenade.\n");
					return;
				}
				if (_world.objects[powder].quantity == 5)
					_world.deleteObject(powder);
				else
					_world.objects[powder].quantity = (uint8_t)(_world.objects[powder].quantity - 5);
				one(cloth);
				message("\nYou made a grenade.\n");
				product(0x89);
			} else {
				message("No effect.\n");
			}
		});
		break;
	}
	case 0x33F9E: { // the loom: on flax (0xD2) cloth (0xB4) is woven, in the pack if the flax was carried, else on the flax's square; the flax is used up
		seAsk([this, actor](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.type != 0xD2) {
				message("No effect.\n");
				return;
			}
			message("\nYou wove cloth from the flax.\n");
			int a = _world.actorObject(actor);
			int px = a >= 0 ? _world.objects[a].x : 0, py = a >= 0 ? _world.objects[a].y : 0;
			if (carriedObject(t)) {
				if (!seGive(actor, 0xB4, 1))
					seMake(0xB4, px, py, z, 1);
			} else {
				seMake(0xB4, tx, ty, z, 1);
			}
			World::Obj &flax = _world.objects[obj];
			if (flax.quantity > 1)
				--flax.quantity;
			else
				_world.deleteObject(obj);
		});
		break;
	}
	case 0x33211: { // a tar pit: "On -" cloth strips (0x86): all of them become tarred cloth strips (0xBF)
		seAsk([this, actor](int obj, int tx, int ty) {
			if (obj < 0) {
				message("No effect.\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.type != 0x86) {
				message("No effect.\n");
				return;
			}
			int n = t.quantity;
			message("cloth strips\n");
			bool held = carriedObject(t) && t.parent == actor;
			if (!held || !seGive(actor, 0xBF, n))
				seMake(0xBF, tx, ty, z, n);
			_world.deleteObject(obj);
		});
		break;
	}
	case 0x35C2E: { // the folded skin: a free 2 x 2 patch up and to the left of it (nothing on the two squares of the left column, the three squares passable) lets it be unfolded into a big skin (type 0xF5, three frames on); not while it is carried
		int mask = z == 0 ? 0x3FF : 0xFF;
		bool blocked = carriedObject(o);
		for (int dy = 0; dy < 2 && !blocked; ++dy) {
			std::vector<int> here;
			_world.objectsAt((o.x - 1) & mask, (o.y - dy) & mask, z, here);
			blocked = !here.empty();
		}
		int sq[3][2] = {{o.x - 1, o.y}, {o.x, o.y - 1}, {o.x - 1, o.y - 1}};
		for (auto &s : sq)
			blocked |= (_world.flags.flags1[_world.map.tile(z, s[0] & mask, s[1] & mask) & (TileFlags::TILES - 1)] & 2) != 0;
		if (blocked) {
			message("\nThere is not enough room to unfold the skin.\n");
			break;
		}
		o.type = 0xF5;
		o.frame = (uint8_t)(o.frame + 3);
		break;
	}
	case 0x34147: // the metal head: next to the member (the eight squares around) the headless statue (0xF7) gets it back
	case 0x3423A: { // the headless statue: the member's pack must hold a metal head (0xBE)
		bool head = sub == 0x34147;
		int a = _world.actorObject(actor);
		if (a < 0)
			break;
		int statue = idx, hd = idx;
		int mx = _world.objects[a].x, my = _world.objects[a].y;
		if (head) {
			statue = -1;
			for (int dx = 0; dx < 3 && statue < 0; ++dx)
				for (int dy = 0; dy < 3 && statue < 0; ++dy)
					if (!(dx == 1 && dy == 1))
						statue = seFind(0xF7, mx + dx - 1, my + dy - 1);
		} else {
			hd = -1;
			for (size_t i = 0; i < _world.objects.size() && hd < 0; ++i) {
				const World::Obj &c = _world.objects[i];
				if (!c.deleted && c.type == 0xBE && carriedObject(c) && c.parent == actor)
					hd = (int)i;
			}
		}
		if (statue < 0 || hd < 0) {
			message("No effect.\n");
			break;
		}
		int sx = head ? mx : _world.objects[statue].x, sy = head ? my : _world.objects[statue].y;
		_world.deleteObject(hd);
		_world.deleteObject(statue);
		int yuna = _world.actorObject(0xB);
		if (yuna >= 0)
			_world.moveObject(yuna, sx, sy, z);
		_world.joinParty(0xB);
		_world.actors.talkFlags[0xB] |= 0x40;
		message("\nYou replace the statue's missing head.\n");
		break;
	}
	case 0x35D54: { // the crystal garden: Rafkin (actor 7) or else Johann (actor 5), in the party, awake, in view, identifies potassium nitrate (0x82): ten of it
		int who = -1;
		for (int c : {7, 5}) {
			uint8_t st = _world.actors.status[c];
			if (who < 0 && (st & 0x80) && !(st & 0x10) && !(st & 4) && seInView(c))
				who = c;
		}
		if (who < 0) {
			message("\nThere is nobody in the party who can identify which crystals are useful.\n");
			break;
		}
		if (!seGive(actor, 0x82, 10)) {
			message("You are carrying too much already.\n");
			break;
		}
		message(who == 7 ? "\nRafkin " : "\nJohann ");
		message("identifies some potassium nitrate, ");
		message("and you scrape a quantity from the crystal.\n");
		break;
	}
	case 0x346A8: { // sub_346A8: a door (0x113) turns between frame 1 and frame 3. Opened (1 to 3) with the party within two squares of it on its level and the story not yet at it (talk flag 1 of actor 1 clear),
		// the scene of sub_2DBFE follows: actor 0x17 comes to (0x73, 0xA8), set to fight (worktype 8), and the flag is set. APPROX(79): the picture and the song of the scene, the bit 0x80 of the
		// actor flags of 2 and 0x17 (dword_42CF8) and sub_1FB60(2) are left out
		if (o.frame == 1) {
			o.frame = 3;
			int lk = _leaderObject;
			if (std::abs((int)o.x - x) <= 2 && std::abs((int)o.y - y) <= 2 && o.z == _world.objects[lk].z && !(_world.actors.talkFlags[1] & 1)) {
				int a = _world.actorObject(0x17);
				if (a >= 0 && !_world.objects[a].deleted) {
					_world.moveObject(a, 0x73, 0xA8, z);
					_world.actors.worktype[0x17] = 8;
				}
				_world.actors.talkFlags[0x10] |= 0x80;
				_world.actors.talkFlags[0x17] |= 1;
				_world.actors.talkFlags[1] |= 1;
			}
		} else if (o.frame == 3) {
			o.frame = 1;
		}
		break;
	}
	case 0x31671: { // a grenade (0x89) or a device (0xF0), frame 0: it is lit (0x8A) or activated (0xF1) and goes off after three minutes (sub_31838, in advanceTime)
		bool grenade = o.type == 0x89;
		if (o.frame != 0) {
			message("No effect.\n");
			break;
		}
		if (seTimerLeft() != 0) {
			message(grenade ? "\nA grenade has already been lit.\n" : "\nA device has already been activated.\n");
			break;
		}
		int holder = -1, container = -1;
		if (carriedObject(o)) {
			holder = o.parent;
			container = o.parent;
		} else if (o.location() == ObjRecord::IN_CONTAINER) {
			container = o.parent;
			int up = container;
			while (up >= 0 && _world.objects[up].location() == ObjRecord::IN_CONTAINER)
				up = _world.objects[up].parent;
			holder = up >= 0 && carriedObject(_world.objects[up]) ? _world.objects[up].parent : -1;
		}
		int ox = o.x, oy = o.y;
		consumeOne(idx);
		int made;
		int type = grenade ? 0x8A : 0xF1;
		if (container >= 0 && container == holder && seGive(holder, type, 1)) {
			made = sePackItem(holder, type);
		} else if (container >= 0 && container != holder) {
			seFill(container, type, 1);
			made = (int)_world.objects.size() - 1;
		} else {
			int hx = ox, hy = oy;
			int ha = holder >= 0 ? _world.actorObject(holder) : -1;
			if (ha >= 0) {
				hx = _world.objects[ha].x;
				hy = _world.objects[ha].y;
			}
			made = seMake(type, hx, hy, z, 1);
		}
		seSetTimer(3, made);
		message(grenade ? "\nGrenade lit!\n" : "\nDevice activated.\n");
		break;
	}
	case 0x35686: { // a lit torch: "On -" a pteranodon nest (0xAB) or the egg in it (0x6F), a web (0x11) or anything on the burning list sets it alight; gunpowder (0xCC) explodes
		seAsk([this](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			int type = t.type, ox = t.x, oy = t.y;
			if (type == 0xAB || type == 0x6F) {
				int nest = type == 0xAB ? obj : seFind(0xAB, ox, oy);
				if (nest < 0) {
					message("dinosaur egg\n"); // (the fire the original makes here is out again at once: an egg does not burn)
					return;
				}
				message("pteranodon nest\n");
				seMake(0x4C, ox, oy, z, 0);
				_world.objects[(int)_world.objects.size() - 1].frame = 3;
				seBurn(ox, oy);
			} else if (type == 0x11) {
				message("web\n");
				seBurn(tx, ty);
			} else if (seBurns(type)) {
				message("\nYou incinerated the " + Describe::object(_world, t) + ".\n");
				_world.deleteObject(obj);
			} else if (type == 0xCC) {
				int holder = carriedObject(t) ? t.parent : -1;
				if (holder >= 0)
					_combat.applyDamage(1, holder, seRoll(1, 30));
				_world.deleteObject(obj);
				seExplode(tx, ty, false);
			} else {
				message("No effect.\n");
			}
		});
		break;
	}
	case 0x3646E: // a totem (0x56 Heluzz, 0x57 Motazz, 0x58 Aphazz): only the shaman (actor 9) can invoke one
		if (actor == 9)
			seTotem(idx);
		else
			message("`" + _combat.nameOf(actor) + " can't use that!\n");
		break;
	case 0x31E67: { // the flintlock (frame 1 = loaded): one gunpowder (0xCC) from the pack loads it
		if (o.frame == 1) {
			message("\nFlintlock already loaded.\n");
			break;
		}
		int powder = sePackItem(actor, 0xCC);
		if (powder < 0) {
			message("\nYou don't have any gunpowder.\n");
			break;
		}
		consumeOne(powder);
		_world.objects[idx].frame = 1;
		message("\nFlintlock loaded.\n");
		break;
	}
	case 0x34C0A: { // gunpowder: on a flintlock (0x32) that is not loaded it loads it and one of the powder is used up
		int powder = idx;
		seAsk([this, powder](int obj, int tx, int ty) {
			if (obj < 0) {
				message("nothing!\n");
				return;
			}
			World::Obj &t = _world.objects[obj];
			if (!seReach(t, tx, ty))
				return;
			if (t.type != 0x32) {
				message("No effect.\n");
				return;
			}
			if (t.frame == 1) {
				message("\nFlintlock already loaded.\n");
				return;
			}
			t.frame = 1;
			consumeOne(powder);
			message("\nFlintlock loaded.\n");
		});
		break;
	}
	case 0x310AD: { // the mortar and the grinding stone: corn (0x6C) alone is ground into flour (0x5D); charcoal (0x81), sulphur powder (0x7B) and 0x82 together are mixed into gunpowder (0xCC), as much as the smallest heap
		int slot[3] = {-1, -1, -1}; // 0x81, 0x7B, 0x82
		int corn = -1, least = 0;
		bool any = false;
		for (size_t i = 0; i < _world.objects.size(); ++i) {
			const World::Obj &c = _world.objects[i];
			if (c.deleted || c.location() != ObjRecord::IN_CONTAINER || c.parent != idx)
				continue;
			any = true;
			if (c.type == 0x6C)
				corn = (int)i;
			else if (c.type == 0x81)
				slot[0] = (int)i;
			else if (c.type == 0x7B)
				slot[1] = (int)i;
			else if (c.type == 0x82)
				slot[2] = (int)i;
			else {
				message("\nYou can't grind that!\n");
				goto done;
			}
			if (corn >= 0)
				break;
			least = (c.quantity > least && least != 0) ? least : c.quantity;
		}
		if (!any) {
			message("\nThere's nothing to grind!\n");
			break;
		}
		if (corn >= 0) {
			if (slot[0] < 0 && slot[1] < 0 && slot[2] < 0) {
				message("\nYou grind the corn into corn flour.\n");
				int n = _world.objects[corn].quantity ? _world.objects[corn].quantity : 1;
				_world.deleteObject(corn);
				seFill(idx, 0x5D, n);
			} else {
				message("\nThe mixture in the " + Describe::object(_world, o) + " is wrong.\n");
			}
			break;
		}
		for (int s : slot) {
			if (s < 0) {
				message("\nYou're missing some ingredients.\n");
				goto done;
			}
			if (_world.objects[s].quantity > least)
				_world.objects[s].quantity = (uint8_t)(_world.objects[s].quantity - least);
			else
				_world.deleteObject(s);
		}
		seFill(idx, 0xCC, least);
		message("\nYou mix a batch of gunpowder.\n");
	done:
		break;
	}
	default: // APPROX(79): not ported yet
		break;
	}
}

// The Use of a square without an object (sub_35E46 35F72-35FE8, sub_33DFF, sub_33EF8): beyond one square "Out of range!"; a tree (the tiles of ds:1134) gives a branch (0xCE), the yucca plant (tile
// 0x34) flax (0xD2), lava (the tiles 0xF-0x1B, 0xAA, 0xAB) is a fire (seFire); anything else "Not possible.". Five moves are spent.
void Game::seUseTerrain(int tx, int ty) {
	static const uint16_t TREES[19] = {0x32, 0x33, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0xC0, 0xC1, 0xC2, 0xC3, 0xC6, 0xB3, 0xB4, 0x82};
	int actor = actingActor();
	int a = _world.actorObject(actor);
	if (a >= 0 && (std::abs(tx - (int)_world.objects[a].x) > 1 || std::abs(ty - (int)_world.objects[a].y) > 1)) {
		message("Out of range!\n");
		return;
	}
	int mask = z == 0 ? 0x3FF : 0xFF;
	int tile = _world.map.tile(z, tx & mask, ty & mask);
	bool tree = false;
	for (uint16_t t : TREES)
		tree |= t == tile;
	if (tree) {
		message("Tree\n");
		if (seGive(actor, 0xCE, 1))
			message("\nYou pulled a branch from the tree.\n");
		else
			message("You are carrying too much already.\n");
	} else if (tile == 0x34) {
		message("Yucca plant\n");
		if (seGive(actor, 0xD2, 1))
			message("\nYou got some flax from the yucca plant.\n");
		else
			message("You are carrying too much already.\n");
	} else if ((tile >= 0xF && tile <= 0x1B) || tile == 0xAA || tile == 0xAB) {
		message("Lava\n");
		seFire();
		return; // ("On " waits for its object)
	} else {
		message("nothing!\n"); // string 0E4h (cmd_use 35FEB) for any other terrain
		return;
	}
	_world.spendMoves(actor, 5);
}

// sub_3215F, what is done at a fire: "On " a clay pot (0x84) fires it (0x85), corn flour (0x5D) becomes tortillas (0x66), a log (0xCE) charcoal (0x81, ten),
// the things on the table at ds:118A burn up, gunpowder (0xCC) explodes. The explosion is seExplode.
void Game::seFire() {
	int actor = actingActor();
	seAsk([this, actor](int obj, int tx, int ty) {
		if (obj < 0) {
			message("nothing!\n");
			return;
		}
		World::Obj &t = _world.objects[obj];
		if (!seReach(t, tx, ty))
			return;
		int a = _world.actorObject(actor);
		int px = a >= 0 ? _world.objects[a].x : 0, py = a >= 0 ? _world.objects[a].y : 0;
		bool held = carriedObject(t) && t.parent == actor;
		auto one = [&]() {
			World::Obj &u = _world.objects[obj];
			if (u.quantity > 1)
				--u.quantity;
			else
				_world.deleteObject(obj);
		};
		auto give = [&](int type, int quantity, int sx, int sy) {
			if (!seGive(actor, type, quantity))
				seMake(type, sx, sy, z, quantity);
		};
		int type = t.type, quantity = t.quantity;
		bool burns = seBurns(type);
		if (type == 0x84) {
			message("\nYou fired the pot.\n");
			one();
			give(0x85, 1, px, py);
		} else if (type == 0x5D) {
			if (held)
				give(0x66, quantity, tx, ty);
			else
				seMake(0x66, tx, ty, z, quantity);
			_world.deleteObject(obj);
			message("\nYou made corn tortillas.\n");
		} else if (type == 0xCE) {
			message("\nYou made some charcoal.\n");
			one();
			give(0x81, 10, px, py);
		} else if (burns) {
			message("\nYou incinerated the " + Describe::object(_world, t) + ".\n");
			_world.deleteObject(obj);
		} else if (type == 0xCC) {
			int ex = held ? px : tx, ey = held ? py : ty;
			_world.deleteObject(obj);
			seExplode(ex, ey, false);
		} else {
			message("No effect.\n");
		}
	});
}

// the device timer of sub_14746: words at ds:422A2 / 422A4 = globals 0x5A / 0x5C, minutes left and the object that goes off
int Game::seTimerLeft() const {
	const std::vector<uint8_t> &g = _world.actors.globals;
	return g.size() > 0x5B ? g[0x5A] | (g[0x5B] << 8) : 0;
}
void Game::seSetTimer(int minutes, int object) {
	std::vector<uint8_t> &g = _world.actors.globals;
	if (g.size() <= 0x5D)
		return;
	g[0x5A] = (uint8_t)minutes;
	g[0x5B] = (uint8_t)(minutes >> 8);
	g[0x5C] = (uint8_t)object;
	g[0x5D] = (uint8_t)(object >> 8);
}

// sub_14746's first lines: the timer runs down by the minutes that pass; when it is out the lit grenade or device (sub_31838) goes off where it is (where its holder is)
void Game::seTimerTick(int minutes) {
	int left = seTimerLeft();
	if (left == 0)
		return;
	if (left > minutes) {
		seSetTimer(left - minutes, _world.actors.globals[0x5C] | (_world.actors.globals[0x5D] << 8));
		return;
	}
	int obj = (int16_t)(_world.actors.globals[0x5C] | (_world.actors.globals[0x5D] << 8));
	seSetTimer(0, 0xFFFF);
	if (obj < 0 || obj >= (int)_world.objects.size() || _world.objects[obj].deleted)
		return;
	int at = obj;
	while (at >= 0 && !_world.objects[at].onMap() && _world.objects[at].parent >= 0 && _world.objects[at].location() != ObjRecord::ON_MAP) {
		int p = _world.objects[at].parent;
		at = _world.objects[at].location() == ObjRecord::IN_CONTAINER ? p : _world.actorObject(p);
	}
	int ex = at >= 0 ? _world.objects[at].x : _world.objects[obj].x, ey = at >= 0 ? _world.objects[at].y : _world.objects[obj].y;
	bool device = _world.objects[obj].type == 0xF1;
	_world.deleteObject(obj);
	seExplode(ex, ey, device);
}

// sub_29A41 (a grenade) and sub_29AC1 (a device): the 3 x 3 squares around are hit, then sub_318F5 sets off the grenades that lie around and tears the webs down.
// APPROX(81): the flash (sub_37A40), the damage to objects that are not persons (sub_2A99B's other half: doors, walls, the things of ds:...) and the objects 0xA7 / 0x107 of sub_318F5 are not done;
// the persons are hurt by Combat::applyDamage, which credits a kill to the avatar.
void Game::blastPieces(int shape, int x, int y) {
	std::vector<std::pair<int, int>> goals; // the nine squares round about (ds:2672 / 267B), each three squares' flight at the most
	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
			goals.push_back({x + dx, y + dy});
	flyMissiles(shape, FLIGHT_BURST | FLIGHT_BANG, z, x, y, goals, 3);
}

void Game::seExplode(int ex, int ey, bool device) {
	int mask = z == 0 ? 0x3FF : 0xFF;
	if (device) {
		sfx(0x12);
		sfx(0x1D);
	} else {
		sfx(6);
	}
	blastPieces(device ? 0x109 : 0x105, ex, ey);
	for (int dx = -1; dx <= 1; ++dx) {
		for (int dy = -1; dy <= 1; ++dy) {
			std::vector<int> here;
			_world.objectsAt((ex + dx) & mask, (ey + dy) & mask, z, here);
			for (int i : here) {
				if (_world.objects[i].deleted)
					continue;
				if (_world.objects[i].actor < 0) { // sub_2A99B on a thing: the grenade's blast wears down whatever has strength (trees, the panel); the device's only the kinds 0x143 and 0x148
					if (!device && !_world.isStackable(_world.objects[i].type))
						seHurtThing(i, seRoll(1, 20));
					continue;
				}
				int who = _world.objects[i].actor, type = _world.objects[i].type;
				if (device) {
					if (type == 0x143 || type == 0x148)
						_combat.applyDamage(1, who, seRoll(1, 35));
				} else {
					_combat.applyDamage(1, who, seRoll(1, 20));
				}
			}
		}
	}
	// sub_318F5: a grenade in the squares around goes off at once, a web goes
	int lastTree = -1;
	for (int dx = -1; dx <= 1; ++dx) {
		for (int dy = -1; dy <= 1; ++dy) {
			int sx = (ex + dx) & mask, sy = (ey + dy) & mask;
			int nade = seFind(0x89, sx, sy);
			if (nade >= 0) {
				consumeOne(nade);
				seExplode(sx, sy, false);
			}
			int tree = seFind(0x107, sx, sy); // sub_318F5: a tree in the squares around takes thirty at once (once each)
			if (tree >= 0 && tree != lastTree) {
				seHurtThing(tree, 30);
				lastTree = tree;
			}
			int web = seFind(0x11, sx, sy);
			if (web >= 0)
				_world.deleteObject(web);
		}
	}
}

// sub_19505 for a rope (0x14) and a hole in the ceiling (0x16): the destinations are the table at ds:4D4 (x, y words by quality; the rope reads it from entry 9, where ds:4F8 begins).
// APPROX(83): the item 0x15 message and the fade-out (sub_37694) of sub_19505 are left out; the ladders 0xA3 / 0xE3 / 0x103 / 0xA0 are Game::seStepOn (the tables at ds:038C / 3DC are indexed by the object's quality 101-120).
void Game::seClimb(int idx) {
	pageLines(); // climb_between_levels
	static const uint16_t WHERE[19][2] = {{0xFFFF, 0xFFFF}, {396, 68}, {600, 223}, {138, 457}, {139, 509}, {368, 336}, {633, 464}, {666, 689}, {234, 61}, {353, 633},
										  {139, 11}, {218, 27}, {19, 83}, {11, 203}, {98, 83}, {235, 84}, {227, 179}, {243, 204}, {51, 243}};
	const World::Obj o = _world.objects[idx];
	int q = o.quality;
	bool rope = o.type == 0x14;
	int at = rope ? 9 + q : q;
	if (at < 0 || at >= 19)
		return;
	int nx = WHERE[at][0], ny = WHERE[at][1], nz = rope ? 1 : (q == 8 ? 2 : 0);
	if (nx == 0xFFFF)
		return;
	if (rope) { // the hole there hangs its rope (frame 1); another hole is replaced
		int hole = -1;
		std::vector<int> here;
		_world.objectsAt(nx, ny, nz, here);
		for (int i : here)
			if (!_world.objects[i].deleted && _world.objects[i].type == 0x16)
				hole = i;
		if (hole >= 0 && _world.objects[hole].quality == q) {
			_world.objects[hole].frame = 1;
		} else {
			if (hole >= 0)
				_world.deleteObject(hole);
			int n = seMake(0x16, nx, ny, nz, 0, q);
			_world.objects[n].frame = 1;
		}
	}
	message("\n");
	travelParty(2, o.x, o.y, [this, nx, ny, nz]() { changeLevel(nx, ny, nz); }); // (climb_between_levels: they walk to the rope or hole)
	advanceTime(0);
}

// sub_22EF7: the shaman invokes a totem and makes an offering (an object, 0x36 / 0x37 / 0x38), which picks one of the totem's three powers and is used up.
// The code of the ritual is the totem's (Heluzz 0, Aphazz 0x10, Motazz 0x20, the last only in combat) with the offering's 1 (0x36), 0 (0x37) or 2 (0x38) added.
void Game::seTotem(int totem) {
	int type = _world.objects[totem].type;
	int base = 0;
	message("\nInvoke: ");
	if (type == 0x56) {
		message("Heluzz!\n");
	} else if (type == 0x58) {
		message("Aphazz!\n");
		base = 0x10;
	} else if (_world.actors.globals.size() > 0x78 && _world.actors.globals[0x78] == 1) {
		message("Motazz!\n");
		base = 0x20;
	} else {
		sfx(0x21);
		message("Motazz aids only those who are in mortal combat.\n");
		return;
	}
	message("offering-- ");
	seAsk([this, base](int obj, int tx, int ty) {
		if (obj < 0) {
			message("nothing!\n");
			return;
		}
		if (!seReach(_world.objects[obj], tx, ty))
			return;
		int t = _world.objects[obj].type, code;
		if (t == 0x36)
			code = base | 1;
		else if (t == 0x37)
			code = base;
		else if (t == 0x38)
			code = base | 2;
		else {
			message("\nOffering refused.\n");
			return;
		}
		World::Obj &offering = _world.objects[obj];
		if (offering.quantity > 1 && _world.isStackable(offering.type))
			--offering.quantity;
		else
			_world.deleteObject(obj);
		seRitual(code);
	});
}

// sub_22D86: what the offering buys. Heluzz: 0 the shaman's spirit looks down at the party (APPROX(85): the picture is not drawn), 1 light for 200 minutes, 2 a sense of the danger around.
// Aphazz: 0x10 heals, 0x11 charms, 0x12 protects. Motazz: 0x20 curses, 0x21 calls a helper (not underground), 0x22 makes the party wild.
void Game::seRitual(int code) {
	message("\n");
	std::vector<uint8_t> &g = _world.actors.globals;
	switch (code) {
	case 0:
		message("\nTriolo leaves his body and looks down at the party!\n");
		break;
	case 1:
		if (g.size() > 0x12)
			g[0x12] = 0xC8;
		sfx(0x10);
		message("\nTriolo creates light.\n");
		advanceTime(0);
		break;
	case 2:
		seDanger();
		break;
	case 0x21:
		if (z != 0) {
			message("\nNo help available.\n");
			sfx(0x21);
		} else {
			seAid(actingActor());
		}
		break;
	case 0x10:
	case 0x11:
	case 0x12:
	case 0x20:
	case 0x22:
		seGroup(code);
		break;
	default:
		break;
	}
}

// sub_227AB: Triolo senses the enemies (actors 0x10 and up on this level, awake, evil or on the attack with worktype 0x9B) within 25 squares by the compass. APPROX-free copy of the original:
// it takes absolute differences, so the directions it names are the original's (north for what is mostly above or below, east for what is mostly beside, southeast for the rest).
void Game::seDanger() {
	static const char *NAMES[8] = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
	int count[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	for (int actor = 0x10; actor < 0x100; ++actor) {
		int k = _world.actorObject(actor);
		if (k < 0 || _world.objects[k].deleted || _world.objects[k].z != z)
			continue;
		if (_world.actors.status[actor] & 0x10)
			continue;
		if (!(_world.actors.status[actor] & 0x20) && _world.actors.worktype[actor] != 0x9B)
			continue;
		int a = std::abs((int)_world.objects[k].x - x), b = std::abs((int)_world.objects[k].y - y);
		if (a > 25 || b > 25)
			continue;
		if (b == 0)
			b = -1;
		if (a == 0)
			a = -1;
		if (std::abs(a) < (std::abs(b) >> 1))
			++count[b > 0 ? 0 : 4];
		else if (std::abs(b) < (std::abs(a) >> 1))
			++count[a > 0 ? 2 : 6];
		else if (a > 0)
			++count[b > 0 ? 3 : 1];
		else
			++count[b > 0 ? 5 : 7];
	}
	int n = 0;
	for (int c : count)
		n += c != 0;
	message("\nTriolo senses ");
	if (n == 0) {
		message("no danger.\n");
		sfx(0x21);
		return;
	}
	if (n == 8) {
		message("danger all around!\n");
		sfx(0x10);
		return;
	}
	message("danger to the ");
	bool first = true;
	for (int left = n; left > 0; --left) {
		for (int i = 0; i < 8; ++i) {
			if (!count[i])
				continue;
			if (!first)
				message(left > 1 ? ", " : " and ");
			first = false;
			message(NAMES[i]);
			count[i] = 0;
			break;
		}
	}
	message(".\n");
	sfx(0x10);
}

// sub_229F8 with sub_226E4: the people in the 11 x 9 squares round the acting member (not those with movement flag 0x10, not the parts of the big creatures) are picked by the power and
// affected; the ones picked are named ("Aphazz protects the party." for 0x12).
void Game::seGroup(int code) {
	ObjList &a = _world.actors;
	int member = actingActor();
	int me = _world.actorObject(member);
	if (me < 0)
		return;
	int mx = _world.objects[me].x, my = _world.objects[me].y;
	int mask = z == 0 ? 0x3FF : 0xFF;
	std::vector<int> around;
	for (int dx = 0; dx < 11 && around.size() < 0x3F; ++dx) {
		for (int dy = 0; dy < 9 && around.size() < 0x3F; ++dy) {
			std::vector<int> here;
			_world.objectsAt((mx + dx - 5) & mask, (my + dy - 4) & mask, z, here);
			for (int i : here) {
				const World::Obj &o = _world.objects[i];
				if (o.deleted || o.actor < 0 || around.size() >= 0x3F)
					continue;
				if (a.movementFlags[o.actor] & 0x10)
					continue;
				around.push_back(o.actor);
			}
		}
	}
	auto part = [](int type) { // sub_1B3BF: the tails of the big creatures
		int i = type - 0x11C;
		static const bool TAIL[23] = {1, 1, 0, 0, 0, 1, 1, 0, 0, 1, 1, 1, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1};
		return i >= 0 && i <= 0x16 && TAIL[i];
	};
	auto charmable = [](int type) { // sub_231DD
		return (type >= 0x133 && type <= 0x146) || type >= 0x150 || type == 0x12D || type == 0x12E || type == 0x12B || type == 0x123 || type == 0x11A || type == 0x124;
	};
	auto resists = [&](int target) { // sub_28662 (the intelligence of sub_2862A, less 3 when cursed or wild)
		int type = _world.objects[_world.actorObject(target)].type;
		if (type == 0x143)
			return seRoll(1, 10) == 1;
		if (type == 0x148)
			return false;
		auto intel = [&](int who) {
			int v = a.intelligence[who];
			int st = _world.objects[_world.actorObject(who)].status;
			if ((st & 0x40) || ((st & 0x80) && who != 1))
				v = std::max(1, v - 3);
			return v;
		};
		return intel(target) - intel(member) > seRoll(-12, 12);
	};
	std::vector<int> picked;
	for (int who : around) {
		int k = _world.actorObject(who);
		if (k < 0 || part(_world.objects[k].type))
			continue;
		World::Obj &ob = _world.objects[k];
		switch (code) {
		case 0x22:
			if ((a.status[who] & 0x80) && !(ob.status & 0x80)) {
				ob.status |= 0x80;
				if (who != 1)
					picked.push_back(who);
			}
			break;
		case 0x12:
			if ((a.status[who] & 0x80) && !(a.status[who] & 1))
				a.status[who] |= 1;
			break;
		case 0x20:
			if ((a.status[who] & 0x20) && !(ob.status & 0x40) && !resists(who) && charmable(ob.type)) {
				picked.push_back(who);
				ob.status |= 0x40;
			}
			break;
		case 0x10:
			if ((a.status[who] & 0x80) && !(a.status[who] & 0x10) && (seMaxHp(who) > a.hp[who] || (a.status[who] & 8)))
				picked.push_back(who);
			break;
		case 0x11:
			if ((a.status[who] & 0x20) && !(ob.status & 4) && !resists(who) && charmable(ob.type))
				picked.push_back(who);
			break;
		default:
			break;
		}
	}
	if (code == 0x12) {
		sfx(0xE);
		message("\nAphazz protects the party.\n");
		return;
	}
	const char *what = "";
	if (code == 0x22) {
		sfx(0xF);
		what = "wild!";
	} else if (code == 0x20) {
		sfx(0xC);
		what = "cursed!";
	} else if (code == 0x10) {
		sfx(0xD);
		what = "healed.";
		for (int who : picked) {
			int add = seRoll(1, 10);
			int most = seMaxHp(who);
			a.hp[who] = (uint8_t)(most > a.hp[who] + add ? a.hp[who] + add : most);
			a.status[who] &= 0xF7;
		}
	} else if (code == 0x11) {
		sfx(0xB);
		what = "charmed.";
		for (int who : picked) {
			a.movementFlags[who] = (uint8_t)((a.movementFlags[who] & 0x9F) | (a.status[who] & 0x60));
			_world.objects[_world.actorObject(who)].status |= 4;
			a.status[who] = (uint8_t)((a.status[who] & 0x9F) | (a.status[member] & 0x60));
			a.worktype[who] = 8;
		}
	}
	if (picked.empty()) {
		sfx(0x21);
		message("No effect.\n");
		return;
	}
	message("\n");
	size_t n = picked.size();
	for (size_t i = 0; i + 2 < n; ++i)
		message(_combat.nameOf(picked[i]) + ", ");
	if (n > 1)
		message(_combat.nameOf(picked[n - 2]) + " and " + _combat.nameOf(picked[n - 1]) + " are ");
	else
		message(_combat.nameOf(picked[0]) + " is ");
	message(std::string(what) + "\n");
}

// sub_2259E: Motazz sends a helper (type 0x12C, or 0x14B when the shaman is of type 0x133) to fight beside the party, once at a time: it appears within five squares, takes the member's side
// and goes when the fight is over (advance_time). APPROX(85): the creature's numbers are the engine's default for a type it has no table for, and the square is the engine's idea of a free one.
void Game::seAid(int member) {
	sfx(0xA);
	int k = _world.actorObject(member);
	int type = k >= 0 && _world.objects[k].type == 0x133 ? 0x12C : 0x14B;
	if (_seAid != 0) {
		message("Failed.\n");
		sfx(0x21);
		return;
	}
	for (int tries = 0; tries < 8; ++tries) {
		int dx = seRoll(0, 10), dy = seRoll(0, 10);
		int actor = _creatures.spawn(type, 8, x + dx - 5, y + dy - 5, z, true);
		if (actor < 0)
			continue;
		_world.actors.status[actor] = (uint8_t)((_world.actors.status[actor] & 0x9F) | (_world.actors.status[member] & 0x60));
		_world.actors.worktype[actor] = 8;
		_seAid = actor;
		dissolve();
		message("Success!\n");
		sfx(0x1B);
		return;
	}
	message("Failed.\n");
	sfx(0x21);
}

// the table at ds:118A (sub_2E7A2): what burns up
bool Game::seBurns(int type) const {
	static const uint16_t BURNS[16] = {0x04, 0x05, 0x0D, 0x07, 0x09, 0x24, 0x27, 0x2A, 0x11, 0x2D, 0x86, 0xB7, 0xB4, 0xBF, 0xD2, 0xAB};
	for (uint16_t b : BURNS)
		if (b == type)
			return true;
	return false;
}

// sub_32B5E / sub_32A28 / sub_32C39: a fire at a square burns up what burns there (and the things in a 0xE6), a web or a nest passes it on to the webs next to it, until it is out
void Game::seBurn(int bx, int by) {
	int mask = z == 0 ? 0x3FF : 0xFF;
	std::vector<std::pair<int, int>> todo;
	todo.push_back({bx & mask, by & mask});
	for (size_t k = 0; k < todo.size() && k < 400; ++k) {
		int fx = todo[k].first, fy = todo[k].second;
		std::vector<int> here;
		_world.objectsAt(fx, fy, z, here);
		for (int i : here) // fire_burn: every person on the square feels the fire's tile (0x406: 1-15)
			if (!_world.objects[i].deleted && _world.objects[i].actor >= 0)
				seHazardEffect(_world.objects[i].actor, _world.baseTile.firstTile[0xF2] & (TileFlags::TILES - 1));
		for (int i : here) {
			World::Obj &c = _world.objects[i];
			if (c.deleted || c.actor >= 0)
				continue;
			int type = c.type;
			if (!seBurns(type) && type != 0xE6)
				continue;
			if (type == 0x11 || type == 0xAB) {
				_world.deleteObject(i);
				for (int dx = -1; dx <= 1; ++dx)
					for (int dy = -1; dy <= 1; ++dy) {
						if (dx == 0 && dy == 0)
							continue;
						int nx = (fx + dx) & mask, ny = (fy + dy) & mask;
						if (seFind(0x11, nx, ny) >= 0)
							todo.push_back({nx, ny});
					}
			} else if (type == 0xE6) {
				for (size_t j = 0; j < _world.objects.size(); ++j)
					if (!_world.objects[j].deleted && _world.objects[j].location() == ObjRecord::IN_CONTAINER && _world.objects[j].parent == i)
						_world.deleteObject((int)j);
				_world.deleteObject(i);
			} else {
				_world.deleteObject(i);
			}
		}
	}
}

// sub_1ADDA: the first thing of the type that the actor holds and does not wear or wield (status 0x18 is readied), -1 if there is none
int Game::sePackItem(int actor, int type) const {
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &c = _world.objects[i];
		if (!c.deleted && c.type == type && carriedObject(c) && c.location() != ObjRecord::READIED && c.parent == actor)
			return (int)i;
	}
	return -1;
}

// the sums of the "On " handlers
int Game::seRoll(int lo, int hi) {
	return lo + (int)(_rng.next() % (unsigned)(hi - lo + 1));
}

// sub_285A0
int Game::seStrength(int actor) const {
	int s = _world.actors.strength[actor];
	int a = _world.actorObject(actor);
	int st = a >= 0 ? _world.objects[a].status : 0;
	if (st & 0x40) {
		s = std::max(1, s - 3);
		if (st & 0x80)
			s = std::min(30, s + 3);
	}
	return s;
}

// sub_2872A (APPROX(80): the other places that use a maximum of 30 hit points per level are Ultima VI's)
int Game::seMaxHp(int actor) const {
	int h = seStrength(actor) * 2 + _world.actors.level[actor] * 4;
	return h == 0 ? 1 : std::min(h, 255);
}

// sub_30E72
bool Game::seTooWeak(int strength) {
	return seRoll(1, 30) < (45 - strength) / 2;
}

// the first part of the "On " handlers after the object is named: a thing that is not carried must be within one square of the member
bool Game::seReach(const World::Obj &target, int tx, int ty) {
	if (carriedObject(target))
		return true;
	int a = _world.actorObject(actingActor());
	if (a >= 0 && (std::abs(tx - (int)_world.objects[a].x) > 1 || std::abs(ty - (int)_world.objects[a].y) > 1)) {
		message("Out of range!\n");
		return false;
	}
	return true;
}

// sub_2EC8A: searching a container or surface next to the member (the types of the table at ds:1122 and 0xF9; a crate must be open): what is inside lands on the square
void Game::seSearch(int idx) {
	static const uint16_t SEARCHABLE[9] = {0x3B, 0x3C, 0x102, 0xB5, 0xBC, 0xB7, 0xB6, 0xB8, 0x61};
	World::Obj &o = _world.objects[idx];
	int a = _world.actorObject(actingActor());
	if (a < 0 || o.actor >= 0 || std::abs((int)_world.objects[a].x - (int)o.x) > 1 || std::abs((int)_world.objects[a].y - (int)o.y) > 1)
		return;
	bool searchable = o.type == 0xF9;
	for (uint16_t t : SEARCHABLE)
		searchable |= t == o.type;
	if (!searchable || (o.type == 0xBC && o.frame != 0) || o.type == 0x61)
		return;
	std::vector<int> contents;
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		const World::Obj &c = _world.objects[i];
		if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx)
			contents.push_back((int)i);
	}
	if (contents.empty()) {
		message("\nSearching here, you find nothing.\n");
		return;
	}
	message("\nSearching here, you find ");
	for (size_t n = 0; n < contents.size(); ++n) {
		World::Obj &c = _world.objects[contents[n]];
		if (n > 0)
			message(n + 1 < contents.size() ? ", " : " and ");
		if (_world.isStackable(c.type) && c.quantity == 0)
			c.quantity = 1;
		message(Describe::object(_world, c));
		c.status = (uint8_t)(c.status & ~ObjRecord::LOCATION_MASK);
		c.parent = -1;
		c.x = o.x;
		c.y = o.y;
		c.z = o.z;
		_world.addToMap(contents[n]);
	}
	message(".\n");
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_37566 / sub_19923: the Avatar is dead. "Overcome by your wounds, you fall unconscious....." The dead of the party are raised, all are cured and healed, the party wakes in Intanya's hut
// (x 0x19C, y 0x123 of the surface): "....You awaken in Intanya's hut, feeling restored."; a week has gone (the day goes up by 7, the hour is as it was).
// APPROX(80): the fades, the picture of the hut (the dword_4E770 calls) and the members' moves are left out
void Game::seAwaken() {
	pageLines(); // avatar_dead_wake
	ObjList &al = _world.actors;
	message("\nOvercome by your wounds, you fall unconscious..... \n");
	if (_combatMode)
		toggleCombat();
	for (int a = 1; a < 0xC0; ++a)
		if ((al.status[a] & 0x80) && (al.status[a] & 0x10))
			_world.resurrect(a);
	for (int m = 0; m < al.partySize; ++m) {
		int a = al.partyRoster[m], k = _world.actorObject(a);
		if (k < 0)
			continue;
		al.status[a] = (uint8_t)(((al.status[a] & 0x9F) | 0x40) & 0xE1);
		_world.objects[k].status &= 0xB9;
		al.hp[a] = (uint8_t)ActorStats::maxHealth(_world, a);
	}
	changeLevel(0x19C, 0x123, 0);
	_leaderObject = _world.actorObject(1);
	dissolve();
	message("\n....You awaken in Intanya's hut, feeling restored.\n");
	gameClock.day += 7;
	if (gameClock.day > 28) {
		gameClock.day -= 28;
		if (++gameClock.month > 12) {
			gameClock.month = 1;
			++gameClock.year;
		}
	}
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// Savage Empire's own worktypes of sub_27211 that are not Ultima VI's: 7, 9, 19 and 154 (sub_2D1CA, the one that runs away: more than seven squares from the party it does nothing; with a target it makes
// for the square as far from it as it is near, without one it wanders, of side 0x40 it comes to the party; one turn in four, if it is not of the party, it gets a hit point back and, once it has a
// quarter of its strength, its own worktype again), 10 (sub_2D33E: with a member within three squares one time in two it comes to the party, else it drifts ten squares along one axis or rests) and 11
// (sub_2D470: with a member within three squares one turn in eight it turns on the party, worktype 8, else it drifts or rests).
// APPROX(80): the walks are the engine's `walkTo`, the wandering of the first is the engine's (false is returned)
bool Game::seWorktype(int actor) {
	ObjList &al = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0 || _world.objects[k].deleted || actor >= 0x100)
		return false;
	int wt = al.worktype[actor];
	if (wt != 0 && (_world.objects[k].status & 0x80)) // sub_27211: whatever the worktype, an object with the bit 0x80 of its status fights as the berserk one
		wt = 6;
	if (wt != 7 && wt != 9 && wt != 19 && wt != 154 && wt != 10 && wt != 11 && wt != 14 && wt != 8 && wt != 155 && wt != 6 && wt != 4)
		return false;
	_world.objects.reserve(_world.objects.size() + 8);
	World::Obj &o = _world.objects[k];
	auto gapOf = [&](int a, int b) {
		int d = (a - b) & 0x3FF;
		return d > 0x200 ? d - 0x400 : d;
	};
	auto memberNear = [&]() {
		for (int m = 0; m < al.partySize; ++m) {
			int mk = _world.actorObject(al.partyRoster[m]);
			if (mk >= 0 && std::abs(gapOf(_world.objects[mk].x, o.x)) < 3 && std::abs(gapOf(_world.objects[mk].y, o.y)) < 3)
				return true;
		}
		return false;
	};
	auto drift = [&]() {
		int gx = o.x, gy = o.y;
		if (seRoll(0, 1))
			gx = (o.x + (seRoll(0, 1) ? 10 : -10)) & 0x3FF;
		else
			gy = (o.y + (seRoll(0, 1) ? 10 : -10)) & 0x3FF;
		_creatures.walkTo(actor, gx, gy);
	};
	auto fight = [&]() -> bool { // sub_2C86D, the fighter: it goes for whom sub_2C491 names (targetFor), with the weapon of its pack that reaches and hurts most (sub_2C377); out of reach it walks up; in reach it strikes
		// (10 moves) when next to the target or when there is a line, else it sidesteps by a quarter turn about itself (to (x - dy, y + dx) or (x + dy, y - dx)) and, as the original does, walks to the
		// same square again. APPROX(100): a grenade or a ray gun (0x89, 0x8A, 0xF0, 0xF1) is aimed by sub_2C661, the centre of the busiest 3 x 3 square within five squares of the party; here it goes at the target
		int t = _creatures.targetFor(actor);
		if (t < 0)
			return false;
		int tk = _world.actorObject(t), tx = _world.objects[tk].x, ty = _world.objects[tk].y;
		int d = Combat::distance(std::abs(gapOf(tx, o.x)), std::abs(gapOf(ty, o.y)));
		int weapon = _combat.weaponType(actor, d), range = Combat::rangeOf(weapon);
		if (d > range) {
			_creatures.walkTo(actor, tx, ty);
			return true;
		}
		if (d <= 1 || _creatures.lineOfFire(actor, tx, ty, range)) {
			_combat.seAttack(actor, weapon, tx, ty, false, t);
			_world.spendMoves(actor, 10);
			return true;
		}
		int dx = gapOf(tx, o.x), dy = gapOf(ty, o.y), sx = o.x, sy = o.y, gx, gy;
		if (seRoll(0, 1)) {
			gx = (sx - dy) & 0x3FF;
			gy = (sy + dx) & 0x3FF;
		} else {
			gx = (sx + dy) & 0x3FF;
			gy = (sy - dx) & 0x3FF;
		}
		_creatures.walkTo(actor, gx, gy);
		_creatures.walkTo(actor, gx, gy);
		return true;
	};
	if (wt == 8 || wt == 155)
		return fight();
	if (wt == 4) { // sub_2CBA9 (with the weapon choice of sub_2CA68), the ranged fighter: with a target within two squares it runs, the original's goal being the small square (x - his x, y - his y) of the map
		// (a slip: it heads for the corner of the map); with no weapon of range 3 or more in hand it says so (5 moves); more than five squares from the party it comes to it; else it shoots when in reach
		// with a line, sidesteps a quarter turn when there is none and walks up when out of reach; without a target it wanders (the engine's). The weapon is the one of range 3 or more with most
		// reach while that is short of the target, else the one of most strength (sub_2A03D: the engine's damage). APPROX(100): the aiming of grenades, as the fighter's
		int t = _creatures.targetFor(actor), tx = 0, ty = 0, d = 99;
		if (t >= 0) {
			int tk = _world.actorObject(t);
			tx = _world.objects[tk].x;
			ty = _world.objects[tk].y;
			d = Combat::distance(std::abs(gapOf(tx, o.x)), std::abs(gapOf(ty, o.y)));
		}
		int best = -1, bestRange = 0, bestDamage = 0;
		std::vector<int> inv;
		_world.inventory(actor, inv, false);
		for (int i : inv) {
			const World::Obj &it = _world.objects[i];
			int range = Combat::rangeOf(it.type), dmg = std::max(0, Combat::weaponDamageOf(it.type));
			if (range < 3 || (it.status & 0x18) != 0x18)
				continue;
			if (bestRange < d) {
				if (range > bestRange) {
					bestRange = range;
					bestDamage = dmg;
					best = i;
				}
			} else if (dmg > bestDamage) {
				bestRange = range;
				bestDamage = dmg;
				best = i;
			}
		}
		if (t >= 0 && std::abs(gapOf(tx, o.x)) < 3 && std::abs(gapOf(ty, o.y)) < 3) {
			_creatures.walkTo(actor, (o.x - tx) & 0x3FF, (o.y - ty) & 0x3FF);
			return true;
		}
		if (best < 0) {
			message("\n" + _combat.nameOf(actor) + " has no ranged weapons!\n");
			return true; // (it spends no moves: the dispatcher spends ten, `Creatures::turn`)
		}
		if (std::abs(gapOf(o.x, x)) > 5 || std::abs(gapOf(o.y, y)) > 4) {
			_creatures.walkTo(actor, x, y);
			return true;
		}
		if (t < 0)
			return false;
		if (d > bestRange) {
			_creatures.walkTo(actor, tx, ty);
			return true;
		}
		if (d <= 1 || _creatures.lineOfFire(actor, tx, ty, bestRange)) {
			_combat.seAttack(actor, _world.objects[best].type, tx, ty, false, t);
			_world.spendMoves(actor, 10);
			return true;
		}
		int dx = gapOf(tx, o.x), dy = gapOf(ty, o.y);
		if (seRoll(0, 1))
			_creatures.walkTo(actor, (o.x - dy) & 0x3FF, (o.y + dx) & 0x3FF);
		else
			_creatures.walkTo(actor, (o.x + dy) & 0x3FF, (o.y - dx) & 0x3FF);
		return true;
	}
	if (wt == 6) { // sub_2CE85, the berserk fighter: of the people within eight squares that it sees (not invisible, not hidden, on its level) and that are of the other side (side 0x40 against 0x20 and the
		// other way round, side 0x60 against any side but 0x60 and none, no side against anyone) it goes for the one with most of strength + dexterity + intelligence (the first when equal); in reach it strikes
		// (10 moves) when next to it or with a line, else it walks up (or sidesteps as the fighter does); when the step fails it fights as sub_2C86D; 5 moves more at the end. Nobody: the fighter
		const int side = al.status[actor] & 0x60;
		int best = -1, bestScore = 0;
		for (int cand = 0; cand < ObjList::ACTORS; ++cand) {
			int ck = _world.actorObject(cand);
			if (ck < 0 || cand == actor || _world.objects[ck].deleted || (al.status[cand] & 0x10))
				continue;
			const World::Obj &c = _world.objects[ck];
			if (std::max(std::abs((int)c.x - o.x), std::abs((int)c.y - o.y)) > 8)
				continue;
			bool seen = !(c.status & 2);
			if (!seen && (al.status[actor] & 0x80) && (al.status[cand] & 0x80))
				seen = true;
			if ((al.movementFlags[cand] & 0x10) || (MovementClasses::flags(MovementClasses::classOf(c.type)) & 0x10) || c.z != o.z)
				seen = false;
			if (!seen)
				continue;
			int ts = al.status[cand] & 0x60;
			if ((side == 0x40 && ts != 0x20) || (side == 0x20 && ts != 0x40) || (side == 0x60 && (ts == 0x60 || ts == 0)))
				continue;
			int score = al.strength[cand] + al.dexterity[cand] + al.intelligence[cand];
			if (score > bestScore) {
				bestScore = score;
				best = cand;
			}
		}
		if (best < 0) {
			if (!fight())
				return false;
			_world.spendMoves(actor, 5);
			return true;
		}
		int bk = _world.actorObject(best), tx = _world.objects[bk].x, ty = _world.objects[bk].y;
		int d = Combat::distance(std::abs((int)tx - o.x), std::abs((int)ty - o.y));
		int weapon = _combat.weaponType(actor, d), range = Combat::rangeOf(weapon);
		int gx = tx, gy = ty;
		bool move = true;
		if (d <= range) {
			if (d <= 1 || _creatures.lineOfFire(actor, tx, ty, range)) {
				_combat.seAttack(actor, weapon, tx, ty, false, best);
				_world.spendMoves(actor, 10);
				move = false;
			} else if (seRoll(0, 1)) {
				gx = (o.x - (ty - o.y)) & 0x3FF;
				gy = (o.y + (tx - o.x)) & 0x3FF;
			} else {
				gx = (o.x + (ty - o.y)) & 0x3FF;
				gy = (o.y - (tx - o.x)) & 0x3FF;
			}
		}
		if (move) {
			int saved = al.moves[actor];
			if (!_creatures.walkTo(actor, gx, gy)) {
				al.moves[actor] = (uint8_t)saved;
				fight();
			}
		}
		_world.spendMoves(actor, 5);
		return true;
	}
	if (wt == 14) { // sub_2D5A9, the one that shoots where it stands: with no side it rests; with a grenade or a ray gun (0x89, 0x8A, 0xF0, 0xF1) it fires at its target (the engine's choice);
		// else it tries sixteen squares round it (up to four off on each axis) and strikes the first that holds somebody it sees of another side (10 moves); 5 moves when nothing came of it
		int side = al.status[actor] & 0x60;
		if (!side) {
			_world.spendMoves(actor, 5);
			return true;
		}
		int weapon = _combat.weaponType(actor);
		if (weapon == 0x89 || weapon == 0x8A || weapon == 0xF0 || weapon == 0xF1) {
			int t = _creatures.targetFor(actor);
			if (t >= 0) {
				_combat.seAttack(actor, weapon, _world.objects[_world.actorObject(t)].x, _world.objects[_world.actorObject(t)].y, false, t);
				_world.spendMoves(actor, 10);
				return true;
			}
			_world.spendMoves(actor, 5);
			return true;
		}
		for (int i = 0; i < 16; ++i) {
			int tx = (o.x + seRoll(0, 8) - 4) & 0x3FF, ty = (o.y + seRoll(0, 8) - 4) & 0x3FF;
			std::vector<int> here;
			_world.objectsAt(tx, ty, o.z, here);
			for (int h : here) {
				int a = _world.objects[h].actor;
				if (a < 0 || a == actor || _world.objects[h].deleted || (_world.objects[h].status & 2))
					continue;
				int ts = al.status[a] & 0x60;
				if (ts == side || !ts)
					continue;
				_combat.seAttack(actor, weapon, tx, ty, false, a);
				_world.spendMoves(actor, 10);
				return true;
			}
		}
		_world.spendMoves(actor, 5);
		return true;
	}
	if (wt == 10 || wt == 11) {
		if (memberNear() && (wt == 10 ? seRoll(0, 1) == 0 : seRoll(0, 7) == 0)) {
			if (wt == 10) {
				_creatures.walkTo(actor, x, y);
				return true;
			}
			al.worktype[actor] = 8; // it turns on the party; the fighter of the engine does the rest
			return false;
		}
		if (seRoll(0, 1))
			drift();
		else
			_world.spendMoves(actor, 5);
		return true;
	}
	if (std::max(std::abs(gapOf(o.x, x)), std::abs(gapOf(o.y, y))) > 7) {
		_world.spendMoves(actor, al.moves[actor] ? al.moves[actor] : 1);
		return true;
	}
	int t = _creatures.targetFor(actor);
	if (t < 0)
		return false;
	int tk = _world.actorObject(t), dx = gapOf(_world.objects[tk].x, o.x), dy = gapOf(_world.objects[tk].y, o.y);
	if (std::abs(dx) < 8 && std::abs(dy) < 8) {
		int saved = al.moves[actor];
		if (!_creatures.walkTo(actor, (o.x - dx) & 0x3FF, (o.y - dy) & 0x3FF))
			al.moves[actor] = (uint8_t)saved;
	} else if ((al.status[actor] & 0x60) == 0x40) {
		_creatures.walkTo(actor, x, y);
	} else {
		return false;
	}
	if (!(al.status[actor] & 0x80) && seRoll(0, 3) == 0) {
		int most = ActorStats::maxHealth(_world, actor);
		if (al.hp[actor] < most)
			++al.hp[actor];
		if (most > 0 && al.hp[actor] * 4 / most > 0 && _world.keptWorktype(actor))
			al.worktype[actor] = _world.keptWorktype(actor);
	}
	return true;
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_145A4 and sub_14338: what the square an actor stands on does to it, each minute, to every actor in view that is not of a kind proof against it (class flags 0x100 and 0x400 both; the 0xE9). A thing on
// the square whose tile has the hazard flag (flags 1, 8) or a 0x124 counts, else the terrain, and a thing with the flag 4 of the tile flags 3 on the square hides the hazard. The tile then does: the terrain
// 0x10-0x1B, 0xAA and 0xAB 1-40 (double for a class with the flag 0x10; none for one with 8 or for the protected, status 1); a web (0x210-0x219) "is stuck in a web!" (paralysed, unless the strength, by
// `sub_285A0`, is at least a roll of 1-30, or the protected, or a 0x150); the tile 0x3A7 1-7 to the kinds 0x143 and 0x148; the tiles 0x383, 0x406, 0x42B-0x42F and 0x434-0x437 1-15 (double the same way);
// the tiles 0x54A-0x54F 1-5 (not to the protected or the 0x11A)
// APPROX(84): the flash (`sub_1431D`) is left out and the damage is `Combat::applyDamage`
void Game::seHazards() {
	for (int actor = 0; actor < ObjList::ACTORS; ++actor)
		seHazardsOf(actor);
}

// hazards_actors_in_view (sub_145A4) for one actor: not the 0xE9, not a kind of the classes with both bits 0x100 and 0x400, not one that was hit this minute (movement flag 8, set by hit_flash), on the
// level of the party and in the 40 x 40 squares of the window round it (aligned to eight); the things on its square are looked at in turn: one that is itself hidden (flag 4 of the tile flags 3)
// ends it, one that has the hazard flag (flags 1, 8) or is a 0x124 is made seen (the bit 2 of its own object status goes) and its tile is the hazard; else the terrain's tile, if it has the flag
void Game::seHazardsOf(int actor) {
	ObjList &al = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0 || _world.objects[k].deleted || _world.objects[k].type == 0)
		return;
	const World::Obj me = _world.objects[k];
	if (me.type == 0xE9)
		return;
	int cls = MovementClasses::flags(MovementClasses::classOf(me.type));
	if ((cls & 0x100) && (cls & 0x400))
		return;
	if (al.movementFlags[actor] & 8)
		return;
	if (me.z != z)
		return;
	int mask = z == 0 ? 0x3FF : 0xFF;
	if ((((int)me.x - ((x - 16) & 0x3F8)) & mask) >= 0x28 || (((int)me.y - ((y - 16) & 0x3F8)) & mask) >= 0x28)
		return;
	int hazard = -1;
	std::vector<int> here;
	_world.objectsAt(me.x, me.y, me.z, here);
	for (int h : here) {
		World::Obj &o = _world.objects[h];
		if (h == k || o.deleted)
			continue;
		int tile = (_world.baseTile.firstTile[o.type] + o.frame) & (TileFlags::TILES - 1);
		if (_world.flags.flags3[tile] & 4)
			return;
		if ((_world.flags.flags1[tile] & 8) || o.type == 0x124) {
			o.status &= 0xFD;
			hazard = tile;
			break;
		}
	}
	if (hazard < 0) {
		int tile = _world.map.tile(me.z, me.x & mask, me.y & mask) & (TileFlags::TILES - 1);
		if (!(_world.flags.flags1[tile] & 8))
			return;
		hazard = tile;
	}
	seHazardEffect(actor, hazard);
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_1983B: the teleporting pad (0x44). Below the surface it takes the party to the other pad of its quality on the level; on the surface the quality indexes the table of places at ds:5C0
void Game::sePad(int pad) {
	static const uint16_t PLACES[15][2] = {{412, 291}, {206, 619}, {369, 604}, {689, 775}, {619, 602}, {103, 615}, {534, 286}, {376, 173},
										   {182, 456}, {184, 457}, {186, 457}, {187, 455}, {182, 454}, {187, 453}, {183, 452}};
	const World::Obj o = _world.objects[pad];
	int nx = x, ny = y;
	if (z != 0) {
		for (size_t j = 0; j < _world.objects.size(); ++j) {
			const World::Obj &c = _world.objects[j];
			if ((int)j != pad && !c.deleted && c.onMap() && c.z == z && c.type == 0x44 && c.quality == o.quality) {
				nx = c.x;
				ny = c.y;
				break;
			}
		}
	} else if (o.quality < 15) {
		nx = PLACES[o.quality][0];
		ny = PLACES[o.quality][1];
	}
	gateTravel(nx, ny, z);
	advanceTime(0);
}

// sub_254F4 (the party has stepped on a square) and sub_19505 for the ladders: a thing of type 0xA3 (the way down into the caves, level 0 to 2), 0xE3 (the way up, level 2 to 0), 0x103 (to 0xC0, 0x1CC
// of the surface) or 0xA0 (to 0x9D, 0x89 of level 3) on the square takes the party to the place its quality names (the tables of ds:038C and ds:03DC, indexed by the quality, which is 101-120; the
// stored base is 400 bytes before the first entry) when the party is together ("You must be in party mode to enter." when somebody walks alone). The 0x103, once actor 1's flag 4 is set (the
// mechanism of the trap door), says that it fails as the party leaves the stairwell and seals the entrance, and the 0x1CC at 0xC0, 0xA0 goes.
void Game::seStepOn() {
	static const uint16_t UP[20][2] = {{291, 69}, {272, 69}, {497, 77}, {905, 749}, {821, 349}, {986, 413}, {140, 590}, {124, 598}, {108, 606}, {845, 654},
									   {877, 654}, {861, 662}, {893, 662}, {685, 374}, {709, 397}, {725, 414}, {733, 414}, {701, 342}, {956, 236}, {929, 845}};
	static const uint16_t DOWN[20][2] = {{45, 130}, {25, 131}, {81, 147}, {209, 91}, {149, 236}, {74, 195}, {244, 172}, {228, 180}, {212, 188}, {141, 60},
										 {173, 60}, {157, 68}, {189, 68}, {13, 244}, {181, 228}, {197, 244}, {205, 244}, {237, 244}, {20, 218}, {177, 131}};
	std::vector<int> here;
	_world.objectsAt(x, y, z, here);
	for (int i : here) {
		const World::Obj o = _world.objects[i];
		if (o.deleted || i == _leaderObject || (o.type != 0xA3 && o.type != 0xE3 && o.type != 0x103 && o.type != 0xA0 && o.type != 0x44))
			continue;
		if (_solo >= 0) {
			message("You must be in party mode to enter.\n");
			return;
		}
		if (o.type == 0x44) {
			sePad(i);
			return;
		}
		int nx, ny, nz;
		int q = o.quality - 101;
		if (o.type == 0xE3 || o.type == 0xA3) {
			if (q < 0 || q >= 20)
				return;
			nx = (o.type == 0xE3 ? UP : DOWN)[q][0];
			ny = (o.type == 0xE3 ? UP : DOWN)[q][1];
			nz = o.type == 0xE3 ? 0 : 2;
		} else if (o.type == 0x103) {
			nx = 0xC0;
			ny = 0x1CC;
			nz = 0;
		} else {
			nx = 0x9D;
			ny = 0x89;
			nz = 3;
		}
		travelParty(o.type == 0xE3 ? 0 : 2, x, y, [this, nx, ny, nz]() { changeLevel(nx, ny, nz); }); // (climb_between_levels: up the 0xE3 nobody walks)
		if (o.type == 0x103 && (_world.actors.talkFlags[1] & 4)) {
			message("\nThe mechanism supporting the trap door fails just as you and your companions leave the stairwell, sealing the entrance to the underground city.\n");
			int seal = seFind(0x1CC, 0xC0, 0xA0);
			if (seal >= 0)
				_world.deleteObject(seal);
		}
		return;
	}
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_2EE8D after the name has been found: the headless statue (0xF7) whose head has not been put back (quality 0) lets the finder read the note of a piece of paper (APPROX(101): the closing '&' of the
// last line is printed as the closing quote); a bucket (0x88) with a frame says what it holds (frame 1 tar, 2 water, in pints); the full stop; a sundial (0x92) shows the time from five in the morning
// until eight in the evening; the things of the table at ds:1122 and 0xF9 beside the member are searched (seSearch)
void Game::seLook(int idx, const std::string &name) {
	const World::Obj o = _world.objects[idx];
	const std::string nl(1, (char)10);
	std::string t = name;
	if (o.type == 0xF7 && o.quality == 0)
		t += nl + "Searching here, you find a piece of paper with notes written on it:" + nl + nl +
			 "\"The statue is of the same materials and workmanship as that golden head Fritz found.  It appears to be a mechanism of some sort.  I will have to talk to Fritz about this...\"";
	if (o.type == 0x88 && o.frame > 0) {
		t += " holding ";
		if (o.frame == 1 || o.frame == 2) {
			int n = 0, kind = o.frame == 1 ? 0x8B : 0x8C;
			for (size_t i = 0; i < _world.objects.size(); ++i) {
				const World::Obj &c = _world.objects[i];
				if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx && c.type == kind)
					n += c.quantity ? c.quantity : 1;
			}
			t += std::to_string(n) + " pint" + (n == 1 ? "" : "s") + (o.frame == 1 ? " of tar" : " of water");
		}
	}
	t += "." + nl;
	if (o.type == 0x92 && gameClock.hour >= 5 && gameClock.hour < 20) {
		int h = gameClock.hour, m = gameClock.minute;
		char buf[32];
		std::snprintf(buf, sizeof buf, "%d:%02d %s", h == 12 ? 12 : h > 12 ? h - 12 : h, m, h < 12 ? "A.M." : "P.M.");
		t += nl + nl + "The time is " + buf + nl;
	}
	message(t);
	seSearch(idx);
	prompt();
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_1C4AB: a thing, with what it holds, goes into the pack of an actor (a new object takes its place; what was inside is handed over)
int Game::sePickUp(int idx, int actor) {
	const World::Obj o = _world.objects[idx];
	int n = _world.addToInventory(actor, o.type, o.quality, _world.quantityOf(o));
	_world.objects[n].frame = o.frame;
	for (World::Obj &c : _world.objects)
		if (!c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == idx)
			c.parent = n;
	_world.deleteObject(idx);
	return n;
}

// sub_2FBBA, Get: the top thing of the chosen square is named; further than a square away it is "Out of range!"; what weighs nothing (and is not on the list at ds:08DF), an actor or a thing that cannot
// be carried is "Not possible."; more than twenty times the strength in all is "The total is too heavy."; a stack goes into the pack ("You are carrying too much already." if it does not fit);
// a body (0xF9) gives up what it holds onto the square first ("Searching the body, you find ...") and is taken too; a burning torch (0xD1) needs a free hand ("Your hands are full."); picking
// a 0x6F gives a 0x6A, a 0xF5 a 0x5C, a 0x47 3-11 of the 0x48 (as many as the load allows); a 0x4E (taken from a 0xE6 that holds a 0x124) takes the holder with it; the rest goes into the pack.
// APPROX(103): the free hand of the torch is found by `Equipment` (the original keeps the two hands in ds:4E0BC / 4E0C2); the failures of sub_1C4AB ("You are carrying too much already.") cannot happen after the weight check
// the things "on" a square in the order of object_next_at (SE 1AA18): those standing on it, then those whose wide (flags2 0x80) or tall (0x40) tile spills over it from the square to the
// east, south and south-east
void Game::seChain(int x, int y, std::vector<int> &out) const {
	const TileFlags &fl = _world.flags;
	static const int NEAR_X[4] = {0, 1, 0, 1}, NEAR_Y[4] = {0, 0, 1, 1}, NEED[4] = {0, 0x80, 0x40, 0xC0};
	for (int q = 0; q < 4; ++q) {
		std::vector<int> at;
		_world.objectsAt(x + NEAR_X[q], y + NEAR_Y[q], z, at);
		for (size_t i = at.size(); i-- > 0;) {
			const World::Obj &o = _world.objects[at[i]];
			int tile = (_world.baseTile.firstTile[o.type] + o.frame) & (TileFlags::TILES - 1);
			if ((fl.flags2[tile] & NEED[q]) == NEED[q])
				out.push_back(at[i]);
		}
	}
}

// target_at_square (SE 28E5x): the first thing the party sees on the square, but an awake person before it; -1 for nothing. This is what the cursor of every command chooses.
int Game::seTargetAt(int tx, int ty) const {
	std::vector<int> here;
	seChain(tx, ty, here);
	int firstSeen = -1, firstUnseen = -1, awake = -1;
	for (int k : here) {
		const World::Obj &o = _world.objects[k];
		if (_world.game == GameId::MartianDreams && (_world.flags.flags3[((_world.baseTile.firstTile[o.type] + o.frame)) & (TileFlags::TILES - 1)] & 0x10))
			continue; // (sub_188F1: a thing whose tile has bit 0x10 of the third flags is passed over)
		if (o.invisible()) {
			if (firstUnseen < 0)
				firstUnseen = k;
			continue;
		}
		if (firstSeen < 0)
			firstSeen = k;
		if (o.actor >= 0 && !(_world.actors.status[o.actor] & 0x10) && awake < 0)
			awake = k;
	}
	return awake >= 0 ? awake : firstSeen >= 0 ? firstSeen : firstUnseen;
}

// main_part_of_object (SE 2EC1x), which cmd_get calls for a person (the cursor gives a square): the first other thing on the person's own square, spill included (the skin a sleeper lies on)
int Game::seMainPart(int who, bool personOnly) const {
	if (who < 0 || (personOnly && _world.objects[who].actor < 0))
		return who;
	std::vector<int> own;
	seChain(_world.objects[who].x, _world.objects[who].y, own);
	for (int k : own)
		if (k != who && _world.objects[k].actor < 0)
			return k;
	return -1;
}

void Game::seGetAt(int tx, int ty) {
	static const uint16_t NO_WEIGHT_OK[17] = {0x29, 0x36, 0x37, 0x38, 0x47, 0x40, 0x49, 0x4A, 0x7B, 0x81, 0x82, 0x86, 0xBF, 0x45, 0x78, 0x48, 0x30};
	const std::string nl(1, (char)10);
	int pick = seMainPart(seTargetAt(tx, ty), true);
	if (pick >= 0 && (_world.objects[pick].deleted || (_world.objects[pick].status & 0x18)))
		pick = -1;
	if (pick < 0) {
		message("nothing!" + nl);
		prompt();
		return;
	}
	int member = _world.actors.partyRoster[_member];
	int mk = _world.actorObject(member);
	const World::Obj o = _world.objects[pick];
	message(Describe::object(_world, o) + nl);
	if (mk < 0 || std::abs(tx - (int)_world.objects[mk].x) > 1 || std::abs(ty - (int)_world.objects[mk].y) > 1) {
		message("Out of range!" + nl);
		prompt();
		return;
	}
	const int type = o.type;
	int w = _world.weightOf(pick);
	if (type != 0xF9)
		w += _world.contentsWeight(pick);
	bool zeroOk = false;
	for (uint16_t t : NO_WEIGHT_OK)
		zeroOk |= t == type;
	if ((w == 0 && !zeroOk) || w >= 10000) {
		message("Not possible." + nl);
		prompt();
		return;
	}
	if (_world.actors.strength[member] * 20 < w + _world.carriedWeight(member)) {
		message(nl + "The total is too heavy." + nl);
		prompt();
		return;
	}
	_world.spendMoves(member, 3);
	if (_world.isStackable(type)) {
		int n = _world.addToInventory(member, type, o.quality, _world.quantityOf(o));
		_world.objects[n].frame = o.frame;
		_world.deleteObject(pick);
		prompt();
		return;
	}
	if (type == 0xF9) { // a body: what it holds lies on its square, named one by one
		std::vector<int> held;
		for (size_t i = 0; i < _world.objects.size(); ++i)
			if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == pick)
				held.push_back((int)i);
		if (held.empty()) {
			message(nl + "Searching the body, you find nothing." + nl);
		} else {
			message(nl + "Searching the body, you find ");
			for (size_t k = 0; k < held.size(); ++k) {
				World::Obj &c = _world.objects[held[k]];
				if (k > 0)
					message(k + 1 < held.size() ? ", " : " and ");
				if (_world.isStackable(c.type) && c.quantity == 0)
					c.quantity = 1;
				message(Describe::object(_world, c));
				c.status = (uint8_t)(c.status & ~ObjRecord::LOCATION_MASK);
				c.parent = -1;
				c.x = o.x;
				c.y = o.y;
				c.z = o.z;
				_world.addToMap(held[k]);
			}
			message("." + nl);
		}
		sePickUp(pick, member);
		prompt();
		return;
	}
	if (type == 0xD1) { // a burning torch goes into a free hand
		Equipment::Slots slots = Equipment::of(_world, member);
		if (slots.twoHanded || (slots.object[2] >= 0 && slots.object[5] >= 0)) {
			message("Your hands are full." + nl);
			prompt();
			return;
		}
		int n = sePickUp(pick, member);
		World::Obj &lit = _world.objects[n];
		lit.status = (uint8_t)((lit.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::READIED);
		lit.quality = 100;
		prompt();
		return;
	}
	if (type == 0x6F || type == 0xF5) { // the plant gives its fruit, the skin its cut
		_world.addToInventory(member, type == 0x6F ? 0x6A : 0x5C, 0, 1);
		_world.deleteObject(pick);
		prompt();
		return;
	}
	if (type == 0x47) { // 3-11 of the 0x48, as many as the load allows (sub_3B58F(3, 11))
		int room = _world.actors.strength[member] * 20 - _world.carriedWeight(member);
		int n = seRoll(3, 11);
		if (room * 10 < n)
			n = room * 10;
		_world.addToInventory(member, 0x48, 0, n);
		_world.deleteObject(pick);
		prompt();
		return;
	}
	int holder = type == 0x4E ? seFind(0xE6, o.x, o.y) : -1;
	sePickUp(pick, member);
	if (holder >= 0) {
		for (size_t i = 0; i < _world.objects.size(); ++i)
			if (!_world.objects[i].deleted && _world.objects[i].location() == ObjRecord::IN_CONTAINER && _world.objects[i].parent == holder && _world.objects[i].type == 0x124) {
				_world.deleteObject((int)i);
				_world.deleteObject(holder);
				break;
			}
	}
	prompt();
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_2A99B for a thing that is not a person (a thing that does not stack and whose quantity byte, the strength, is not zero): the damage is taken off the strength; when it is used up the thing goes:
// a 0x7F (bamboo plant) leaves a 0x80 (pole); a tree (0x107, with its three other parts 0x108 at (x-2, y-1), 0x109 at (x, y-2) and 0x10A at (x-2, y-3)) falls northwards, leaving the stump 0x104
// and the 0x105 / 0x106 parts of the trunk, and crushes whoever is under it (seTreeFalls); anything else is destroyed. APPROX(104): the control panel 0xDE, whose destruction is the scene of sub_2DED4, is not destroyed (its
// strength stays at 1); the dark moonstone 0x93 ends the game at once (sub_2E34E; its screen effects are left out); the flash of the blow (sub_2A181) is not drawn
void Game::seHurtThing(int idx, int dmg) {
	World::Obj o = _world.objects[idx];
	if (o.deleted || o.actor >= 0 || dmg < 0 || _world.isStackable(o.type) || o.quantity == 0)
		return;
	if (o.quantity > dmg) {
		_world.objects[idx].quantity = (uint8_t)(o.quantity - dmg);
		return;
	}
	if (o.type == 0x93) { // the dark moonstone: sub_2E34E starts SAVAGE.EXE with the time played, and the game is over
		for (int shape : {0x104, 0x106, 0x102}) { // (after three rounds of pieces)
			blastPieces(shape, o.x, o.y);
			blastPieces(shape, o.x, o.y);
		}
		_ending = 2;
		return;
	}
	if (o.type == 0xDE) { // sub_2A99B: the panel stays, and the scene runs once (talk flags[1] bit 2, byte_4695D)
		_world.objects[idx].quantity = 1;
		blastPieces(0x106, o.x, o.y);
		for (size_t i = 0; i < _world.objects.size(); ++i) // (the things of type 0x100 become 0xDF)
			if (_world.objects[i].actor < 0 && !_world.objects[i].deleted && _world.objects[i].type == 0x100)
				_world.objects[i].type = 0xDF;
		if (!(_world.actors.talkFlags[1] & 4))
			seControlPanel();
		return;
	}
	_world.objects.reserve(_world.objects.size() + 16);
	_world.deleteObject(idx);
	if (o.type == 0x7F) {
		seMake(0x80, o.x, o.y, o.z, 0);
	} else if (o.type == 0x107) {
		const int x = o.x, y = o.y;
		const int parts[3][3] = {{0x108, x - 2, y - 1}, {0x109, x, y - 2}, {0x10A, x - 2, y - 3}};
		for (const auto &part : parts) {
			int p = seFind(part[0], part[1], part[2]);
			if (p >= 0)
				_world.deleteObject(p);
		}
		sfx(0x1F);
		const int made[5][4] = {{0x104, 1, x, y}, {0x105, 1, x - 1, y - 2}, {0x105, 5, x + 1, y - 2}, {0x105, 9, x + 1, y - 4}, {0x106, 3, x + 1, y - 5}};
		for (const auto &m : made) {
			int n = seMake(m[0], m[2], m[3], o.z, 0);
			_world.objects[n].frame = (uint8_t)m[1];
		}
		seTreeFalls(x, y);
	}
}

// sub_2A29F: the squares a falling tree covers (x and x + 1, y - 6 to y - 3, and x + 1 at y - 2): a person there is moved to a free square next to the spot, hurt by two rolls of 1-10, or, with
// no free square at hand, struck for all the strength he has
void Game::seTreeFalls(int x, int y) {
	static const uint8_t FOOT[5][2] = {{1, 1}, {1, 1}, {1, 1}, {1, 1}, {0, 1}};
	for (int row = 0; row < 2; ++row) {
		for (int col = 0; col < 5; ++col) {
			if (!FOOT[col][row])
				continue;
			int sx = x + row, sy = y + col - 6;
			std::vector<int> here;
			_world.objectsAt(sx, sy, z, here);
			for (int i : here) {
				if (_world.objects[i].deleted || _world.objects[i].actor < 0)
					continue;
				int who = _world.objects[i].actor, found = 0, fx = 0, fy = 0;
				for (int a = 0; a < 3 && !found; ++a)
					for (int b = 0; b < 3 && !found; ++b) {
						if (a == 1 && b == 1)
							continue;
						MoveRules rules;
						if (_movement.check(sx + a - 1, sy + b - 1, z, i, rules).passable) {
							found = 1;
							fx = sx + a - 1;
							fy = sy + b - 1;
						}
					}
				if (!found) {
					_combat.applyDamage(1, who, _world.actors.hp[who]);
				} else {
					_world.moveObject(i, fx, fy, z);
					_combat.applyDamage(1, who, seRoll(1, 10) + seRoll(1, 10));
				}
			}
		}
	}
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// ending_launch (sub_2E34E): D = byte_4224C + 99 (the day of 1 to 31 less one), B = byte_4224D + 99 (the month less one), Y = word_4224E + 100 (the years); a new game starts at day 1, month 1, year 0. The letter
// that says whom the story ended with is bit 0x20 of byte_4695E for 'A' (Aiela) and of byte_4698F for 'T' (Tristia): the talk flags of actors 2 and 0x33 (the array at ds:6EFC, loaded from the
// objlist's talk flags, the flags the conversations set)
void Game::seElapsed(int &days, int &months, int &years, char &who) const {
	days = gameClock.day - 1;
	months = gameClock.month - 1;
	years = gameClock.year;
	who = (_world.actors.talkFlags[2] & 0x20) ? 'A' : (_world.actors.talkFlags[0x33] & 0x20) ? 'T' : 0;
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// scene_control_panel (sub_2DED4): the scene of the destroyed control panel. Actor 0xB's pack falls to the ground where he stands and his body (the frame 11 of his type) is made there; the actors 0x2F, 0x1F, 0x37,
// 0x23 and 0x0B die; actor 5 is moved to the place; actors 0x28 and 0x2C take the type 0x142; the flags (talk flags 0x28 bit 7, 1 bit 2, 0x31 bit 5) are set; a day goes by (24 times advance_time (sub_14746)(60));
// every actor of type 0x12D or 0x129 dies, the things of type 0x44 become 0x26 and an egg (0xE6) that holds such a creature goes with it. APPROX(106): the screen effects (music_play (sub_371A0), sub_182AD, the driver's
// fills), the unnamed calls max_hit_points (sub_2872A), sub_1FB60, sub_24FB7, the flags byte_46755 and byte_46859, and the kill's own routine kill_actor (sub_2A6AD) (here the damage that uses the hit points up) are left out
void Game::seControlPanel() {
	int box = _world.actorObject(0x0B);
	int px = 0, py = 0, pz = 0;
	if (box >= 0) {
		px = _world.objects[box].x;
		py = _world.objects[box].y;
		pz = _world.objects[box].z;
		std::vector<int> pack;
		_world.inventory(0x0B, pack, false);
		for (int i : pack) {
			World::Obj &c = _world.objects[i];
			c.status = (uint8_t)(c.status & ~ObjRecord::LOCATION_MASK);
			c.parent = -1;
			c.x = (uint16_t)px;
			c.y = (uint16_t)py;
			c.z = (uint8_t)pz;
			_world.addToMap(i);
		}
		int type = _world.actors.objType(0x0B);
		_world.objects.reserve(_world.objects.size() + 16);
		int body = seMake(type, px, py, pz, 0);
		_world.objects[body].frame = 11;
	}
	for (int a : {0x2F, 0x1F, 0x37, 0x23, 0x0B})
		if (!_world.actorFree(a))
			_combat.die(a); // kill_actor (sub_2A6AD) itself: these cannot be hurt
	int five = _world.actorObject(5);
	if (five >= 0 && box >= 0)
		_world.moveObject(five, px, py, pz);
	for (int a : {0x28, 0x2C}) {
		_world.actors.objFrame[a] = (uint16_t)((_world.actors.objFrame[a] & 0xFC00) | 0x142);
		int k = _world.actorObject(a);
		if (k >= 0)
			_world.objects[k].type = 0x142;
	}
	_world.actors.talkFlags[0x28] |= 0x80;
	_world.actors.talkFlags[1] |= 4;
	_world.actors.talkFlags[0x31] |= 0x20;
	for (int m = 0; m < 24 * 60; ++m)
		minutePassed();
	seChooseSong(); // (the scene's song 0x10 plays while it lasts; at its end music_choose)
	for (int a = 0; a < 256; ++a) {
		int t = _world.actors.objType(a);
		if ((t == 0x12D || t == 0x129) && !_world.actorFree(a))
			_combat.die(a);
	}
	for (size_t i = 0; i < _world.objects.size(); ++i) {
		World::Obj &o = _world.objects[i];
		if (o.deleted || o.actor >= 0)
			continue;
		if (o.type == 0x44) {
			o.type = 0x26;
		} else if (o.type == 0xE6) {
			for (size_t j = 0; j < _world.objects.size(); ++j) {
				World::Obj &c = _world.objects[j];
				if (!c.deleted && c.actor < 0 && c.location() == ObjRecord::IN_CONTAINER && c.parent == (int)i && (c.type == 0x129 || c.type == 0x12D)) {
					_world.deleteObject((int)j);
					_world.deleteObject((int)i);
					break;
				}
			}
		}
	}
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_2DD70: the gem put on the stand (0x42): the day goes on to noon, the way down at (0xC0, 0x1CC) of the surface is opened (a 0xA0 of frame 1), the flag 2 of actor 1 is set.
// APPROX(108): the picture of the sun on the gem and the song (0xF) are left out
void Game::seGemScene() {
	_world.actors.talkFlags[1] |= 2;
	for (int guard = 0; guard < 24 * 60 && gameClock.hour != 12; ++guard)
		minutePassed();
	_world.objects.reserve(_world.objects.size() + 4);
	int n = seMake(0xA0, 0xC0, 0x1CC, 0, 0);
	_world.objects[n].frame = 1;
}

// sub_302B8, the second half of Move (a thing of the pack, the target chosen with the cursor): the target is a person (the thing is given: "yourself." is the mover himself; "That person is not
// around!", "Only within the party!", "<name> is carrying too much already." (strength x 20, or sixteen things)); a container that is carried (the thing goes into it, or out of it into the pack
// when it is there already: "into " / "out of " and the name; "You can't do that!", "That container belongs to someone else!", "That container is already full.", "You have to unready it first.",
// "How can a container go into itself!"); or the stand (0x42) on the map, which takes anything onto the square up and to the left of it (and sets off sub_2DD70 once); anything else is "nobody.".
// Out of range is further than a square from the mover for a thing on the map. 5 moves. APPROX(108): what a container takes (`container_takes_item`) is `dropRecipient`'s Savage Empire branch (done), the frames that
// some containers get from their contents (the table at cs:3249) are not set
void Game::seMoveItemTo(int tx, int ty) {
	seMoveItemOnto(seTargetAt(tx, ty), tx, ty);
}

// The thing "Move-" holds goes to `target`: a person, a thing on the map (square tx, ty) or a container chosen on a member's page. Martian Dreams' words and order of the checks differ (MD 16E45)
void Game::seMoveItemOnto(int target, int tx, int ty) {
	const std::string nl(1, (char)10);
	const bool md = _world.game == GameId::MartianDreams;
	const std::string nobody = md ? "Nobody." : "nobody.";
	int idx = _dropItem, count = _dropCount;
	_dropItem = -1;
	int member = actingActor(), mk = _world.actorObject(member);
	auto done = [&]() {
		prompt();
	};
	if (target < 0 || idx < 0) {
		message(nobody + nl);
		done();
		return;
	}
	World::Obj t = _world.objects[target];
	const bool carried = carriedObject(t) || t.location() == ObjRecord::IN_CONTAINER;
	if (!carried) {
		bool near = t.actor >= 0 ? memberNear(t.actor) : (mk >= 0 && std::abs(tx - (int)_world.objects[mk].x) <= 1 && std::abs(ty - (int)_world.objects[mk].y) <= 1);
		if (!near) {
			message("Out of range!" + nl);
			done();
			return;
		}
	}
	World::Obj o = _world.objects[idx];
	if (t.type == 0x42 && !carried && !md) { // the stand
		_world.objects[idx].status = (uint8_t)(_world.objects[idx].status & ~ObjRecord::LOCATION_MASK);
		_world.objects[idx].parent = -1;
		_world.objects[idx].x = (uint16_t)(t.x - 1);
		_world.objects[idx].y = (uint16_t)(t.y - 1);
		_world.objects[idx].z = t.z;
		_world.addToMap(idx);
		message(nl + "You place the gem on the stand." + nl);
		if (!(_world.actors.talkFlags[1] & 2))
			seGemScene();
		done();
		return;
	}
	const bool stack = _world.isStackable(o.type);
	if (t.actor >= 0) { // a person
		int who = t.actor;
		if (who == member) {
			message((md ? "Yourself" : "yourself.") + nl);
			_world.spendMoves(member, 5);
			done();
			return;
		}
		std::string person = Describe::object(_world, t);
		for (int m = 0; m < _world.actors.partySize; ++m)
			if (_world.actors.partyRoster[m] == who)
				person = (const char *)_world.actors.partyNames[m];
		message(person + "." + nl);
		if (!memberNear(who)) {
			message(nl + (md ? "That person isn't here!" : "That person is not around!") + nl);
			done();
			return;
		}
		if (!(_world.actors.status[who] & 0x80)) {
			message(nl + "Only within the party!" + nl);
			done();
			return;
		}
		int weight = stack ? _world.weightOfType(o.type, count) : _world.weightOf(idx) + _world.contentsWeight(idx);
		std::vector<int> pack;
		_world.inventory(who, pack, false);
		if (_world.actors.strength[who] * 20 < weight + _world.carriedWeight(who) || pack.size() >= 16) {
			message(Describe::object(_world, t) + " is carrying too much already." + nl);
			done();
			return;
		}
		if (o.location() == ObjRecord::READIED)
			_world.objects[idx].status = (uint8_t)((_world.objects[idx].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
		if (stack) {
			int have = _world.quantityOf(o);
			_world.addToInventory(who, o.type, o.quality, count);
			if (count >= have)
				_world.deleteObject(idx);
			else
				_world.setQuantity(_world.objects[idx], have - count);
		} else {
			_world.objects[idx].parent = who;
		}
		_world.spendMoves(member, 5);
		done();
		return;
	}
	if (carried) { // a container in a pack
		std::string name = Describe::object(_world, t);
		if (!md && !dropRecipient(target, idx)) {
			message(name + nl + nl + "You can't do that!" + nl);
			done();
			return;
		}
		auto owner = [&](int k) { // sub_2E56A: whose pack it is in
			while (_world.objects[k].location() == ObjRecord::IN_CONTAINER)
				k = _world.objects[k].parent;
			return _world.objects[k].parent;
		};
		if (owner(target) != owner(idx)) {
			message(name + nl + nl + "That container belongs to someone else!" + nl);
			done();
			return;
		}
		int inside = 0;
		for (const World::Obj &c : _world.objects)
			inside += !c.deleted && c.location() == ObjRecord::IN_CONTAINER && c.parent == target;
		if (inside >= 16 && !md) {
			message(name + nl + nl + "That container is already full." + nl);
			done();
			return;
		}
		if (o.location() == ObjRecord::READIED) {
			message(name + nl + nl + "You have to unready it first." + nl);
			done();
			return;
		}
		if (target == idx) {
			message(nl + nl + (md ? "An item can't be placed inside itself!" : "How can a container go into itself!") + nl);
			done();
			return;
		}
		if (o.location() == ObjRecord::IN_CONTAINER && o.parent == target) { // out of it, into the pack
			message("out of " + name + nl);
			_world.spendMoves(member, 5);
			_world.objects[idx].status = (uint8_t)((_world.objects[idx].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
			_world.objects[idx].parent = member;
			done();
			return;
		}
		message("into " + name + nl);
		if (md) { // Martian Dreams names the container before it looks whether there is room and whether it takes the thing
			if (inside >= 16) {
				message("That container is full." + nl);
				done();
				return;
			}
			if (!dropRecipient(target, idx)) {
				message(nl + nl + "You can't do that!" + nl);
				done();
				return;
			}
			if (o.type == 0x100 && t.type == 0xA0) { // ice into a bucket: it is in the bucket's frame, or there is something there already
				if (t.frame == 0) {
					_world.objects[target].frame = 2;
					_world.deleteObject(idx);
				} else {
					message("There is already something in the bucket." + nl);
				}
				_world.spendMoves(member, 5);
				done();
				return;
			}
		}
		_world.spendMoves(member, 5);
		if (stack && count < _world.quantityOf(o)) {
			World::Obj part = o;
			_world.setQuantity(part, count);
			_world.setQuantity(_world.objects[idx], _world.quantityOf(o) - count);
			part.status = (uint8_t)((part.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER);
			part.parent = target;
			_world.objects.push_back(part);
		} else {
			_world.objects[idx].status = (uint8_t)((_world.objects[idx].status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_CONTAINER);
			_world.objects[idx].parent = target;
		}
		done();
		return;
	}
	message(nobody + nl);
	done();
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_3A28B (Savage Empire's Rest, run by the command loop's R key): "Rest" and then the things that forbid it, each with its own words: combat mode, somebody of the evil side (status 0x20)
// within 39 squares (sub_39E42), somebody awake, not of the party and seen within five squares (sub_39ECB: "It's too noisy to sleep here!"), solo mode, aboard a ship, a member on a turtle (0x133).
// "Rest until sunrise? " (before seven and after five in the evening) or "sunset? " (hours 7-17), "N" asking "How many hours? " for a digit 1-9 (anything else is "0" and ends it), any other key "Y".
// More than four hours: each member (but actor 0x0B, who "does not eat") eats one thing of the list at ds:286C from his pack or any other member's (" has food.") or has none (" has no food.");
// when the rest has not been taken for twelve hours the fed gain 5 hit points (the cooldown byte_42249). The sleep is hours x 3 steps of twenty minutes; when there are more steps than members,
// in the step of each member (the first of them) he whose experience has come to the level's number (ds:28A4) goes up a level and dreams of a bear, a jaguar and a monkey: B, J or M raise
// strength, dexterity or intelligence by one (to 30), anything else the highest of the three.
// The party walks to its camp places (ds:28B6 / 28BE, facing ds:28C6) and lies down under blankets until it wakes.
// APPROX(109): the dream's answer is one key (the original reads a line and takes its first letter); the pace of the night on screen is the port's
void Game::seRest() {
	ObjList &al = _world.actors;
	const std::string nl(1, (char)10);
	message("Rest");
	auto refuse = [&](const std::string &text) {
		message(text);
		sfx(5);
		prompt();
	};
	if (_combatMode) {
		refuse(nl + "Not in combat mode!" + nl);
		return;
	}
	for (int a = 0x10; a < 0x100; ++a) { // sub_39E42
		int k = _world.actorObject(a);
		if (k < 0 || _world.objects[k].deleted || !(al.status[a] & 0x20))
			continue;
		const World::Obj &o = _world.objects[k];
		if (std::abs((int)o.x - x) <= 0x27 && std::abs((int)o.y - y) <= 0x27 && o.z == z) {
			refuse(nl + "Not while foes are near!" + nl);
			return;
		}
	}
	for (int a = 1; a < 0x100; ++a) { // sub_39ECB
		int k = _world.actorObject(a);
		if (k < 0 || _world.objects[k].deleted || (al.status[a] & 0x94))
			continue;
		const World::Obj &o = _world.objects[k];
		if (std::abs((int)o.x - x) > 5 || std::abs((int)o.y - y) > 5 || o.z != z || o.invisible())
			continue;
		refuse(nl + "It's too noisy to sleep here!" + nl);
		return;
	}
	if (_solo >= 0) {
		refuse(nl + "Not in solo mode!" + nl);
		return;
	}
	if (_aboard) {
		refuse(nl + "Not while aboard ship!" + nl);
		return;
	}
	for (int m = 0; m < al.partySize; ++m) {
		int k = _world.actorObject(al.partyRoster[m]);
		if (k >= 0 && _world.objects[k].type == 0x133) {
			refuse("-Not on a turtle!" + nl);
			return;
		}
	}
	int hour = gameClock.hour;
	message(nl + "Rest until ");
	if (hour < 7 || hour > 17) {
		message("sunrise? ");
		_mdRestHours = hour < 7 ? 7 - hour : 24 - hour + 7;
	} else {
		message("sunset? ");
		_mdRestHours = 18 - hour;
	}
	mdAskKey([this, nl](int key) {
		if (key == 'N' || key == 'n') {
			message("N" + nl + "How many hours? ");
			mdAskKey([this, nl](int digit) {
				if (digit < '1' || digit > '9') {
					message("0" + nl);
					return true;
				}
				message(std::string(1, (char)digit) + nl);
				_mdRestHours = digit - '0';
				return seRestSleep();
			});
			return false;
		}
		message("Y" + nl);
		return seRestSleep();
	});
}

// the food and the sleep of the rest (see seRest); true when it is over, false while a dream waits for its key
bool Game::seRestSleep() {
	ObjList &al = _world.actors;
	const std::string nl(1, (char)10);
	static const uint16_t FOOD[19] = {0x3D, 0x3E, 0x5D, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x71, 0x72, 0x78, 0xC5, 0xD5, 0xD6};
	auto eatFrom = [&](int actor) { // sub_39DA7: one of the first food in the pack is used up
		std::vector<int> pack;
		_world.inventory(actor, pack, false);
		for (int i : pack) {
			bool food = false;
			for (uint16_t f : FOOD)
				food |= _world.objects[i].type == f;
			if (food) {
				consumeOne(i);
				return true;
			}
		}
		return false;
	};
	// cmd_rest 3A467: the party gathers round the leader's place (up to 20 rounds of steps to the places of the tables at ds:28B6 / 28BE) and, once there, faces outward (ds:28C6)
	{
		static const int GX[8] = {0, 0, 1, -1, 1, -1, 1, -1}, GY[8] = {-1, 1, 0, 0, -1, 1, 1, -1}, FACE[8] = {4, 0, 6, 2, 4, 0, 6, 2};
		for (int round = 20, moving = 1; moving && round > 0; --round) {
			moving = 0;
			for (int m = 0; m < al.partySize; ++m) {
				int actor = al.partyRoster[m];
				if (_world.actorObject(actor) < 0)
					continue;
				if (_creatures.walkTo(actor, x + GX[m & 7], y + GY[m & 7]))
					moving = 1;
				else
					_actors.face(actor, FACE[m & 7]);
			}
			if (animationFrame)
				animationFrame();
		}
	}
	if (_mdRestHours > 4) {
		bool healed = false;
		for (int m = 0; m < al.partySize; ++m) {
			int actor = al.partyRoster[m];
			message(std::string((const char *)al.partyNames[m]));
			if (actor == 0x0B) {
				message(" does not eat." + nl);
				continue;
			}
			bool fed = eatFrom(actor);
			for (int o = 0; o < al.partySize && !fed; ++o)
				fed = eatFrom(al.partyRoster[o]);
			if (!fed) {
				message(" has no food." + nl);
				continue;
			}
			message(" has food." + nl);
			int most = ActorStats::maxHealth(_world, actor);
			if (_restCooldown == 0 && most >= al.hp[actor] + 5) {
				al.hp[actor] = (uint8_t)(al.hp[actor] + 5);
				healed = true;
			}
		}
		if (healed)
			_restCooldown = 12;
	}
	// cmd_rest 3A5F0: they lie down: each but actor 0x0B takes the shape become_corpse gives a body, under a blanket (0xF6 of frame 1)
	_seBlankets.clear();
	for (int m = 0; m < al.partySize; ++m) {
		const int actor = al.partyRoster[m], k = _world.actorObject(actor);
		if (k < 0 || actor == 0x0B)
			continue;
		const int word = actor == 0x1F || actor == 0x2F || actor == 0x37 ? -1 : Combat::seBodyWord(_world.objects[k].type);
		if (word >= 0) {
			_world.objects[k].type = (uint16_t)(word & 0x3FF);
			_world.objects[k].frame = (uint8_t)(word >> 10);
		}
		const int blanket = seMake(0xF6, _world.objects[k].x, _world.objects[k].y, _world.objects[k].z, 0, 0);
		_world.objects[blanket].frame = 1;
		_seBlankets.push_back(blanket);
	}
	if (animationFrame)
		animationFrame();
	_mdRestStep = 0;
	return seRestRun();
}

bool Game::seRestRun() {
	ObjList &al = _world.actors;
	int steps = _mdRestHours * 3;
	bool dreams = steps > al.partySize;
	while (_mdRestStep < steps) {
		int s = _mdRestStep++;
		advanceTime(20);
		if (animationFrame) { // (the view is drawn at every step: the night goes by over the sleepers)
			animationFrame();
			animationFrame();
		}
		if (dreams && s < al.partySize && seDream(al.partyRoster[s]))
			return false;
	}
	// cmd_rest 3A6F0: the members wake: each takes its own picture again and has as many moves as its dexterity; the party's place is where the member in control stands
	for (int m = 0; m < al.partySize; ++m) {
		int actor = al.partyRoster[m], k = _world.actorObject(actor);
		if (k < 0)
			continue;
		_world.objects[k].type = al.baseObjFrame[actor] & 0x3FF;
		_world.objects[k].frame = (uint8_t)(al.baseObjFrame[actor] >> 10);
		al.moves[actor] = al.dexterity[actor];
	}
	for (int b : _seBlankets)
		if (!_world.objects[b].deleted && _world.objects[b].type == 0xF6)
			_world.deleteObject(b);
	_seBlankets.clear();
	{
		int k = _world.actorObject(al.partyRoster[_member < al.partySize ? _member : 0]);
		if (k >= 0) {
			x = _world.objects[k].x;
			y = _world.objects[k].y;
		}
	}
	return true;
}

// sub_39F78: a member whose experience has come to the number the level asks for goes up a level and dreams of the three animals; true while the dream waits for its answer
bool Game::seDream(int actor) {
	ObjList &al = _world.actors;
	static const uint16_t NEED[9] = {0, 100, 200, 400, 800, 1600, 3200, 6400, 32767};
	if (actor < 0 || actor >= 0x100 || al.level[actor] >= 9 || NEED[al.level[actor]] > al.exp[actor])
		return false;
	++al.level[actor];
	pageLines(); // level_dream
	const std::string nl(1, (char)10);
	std::string name = mdMemberName(actor), he = actor == 2 ? "She" : "He";
	message(name + " has a dream..." + nl + nl);
	message(he + " chases three animals through the jungle: a bear, a jaguar and a monkey." + nl + nl);
	message("The path branches, each animal going a separate way." + nl + nl);
	message("Does " + name + " follow the bear, the jaguar or the monkey?" + nl);
	message("Your choice:");
	auto line = std::make_shared<std::string>();
	mdAskKey([this, actor, nl, line](int key) { // level_dream reads a line of up to 13 characters (read_line) and takes its first letter; Escape leaves it empty
		if (key == KEY_BACKSPACE) {
			if (!line->empty()) {
				line->pop_back();
				message("\b");
			}
			return false;
		}
		if (key != KEY_ENTER && key != KEY_ESC) {
			if (key >= ' ' && key < 127 && line->size() < 13) {
				line->push_back((char)key);
				message(std::string(1, (char)key));
			}
			return false;
		}
		const int first = key == KEY_ESC || line->empty() ? 0 : (*line)[0];
		ObjList &a = _world.actors;
		message(nl);
		uint8_t &str = a.strength[actor], &dex = a.dexterity[actor], &intel = a.intelligence[actor];
		auto raise = [](uint8_t &v) {
			if (v < 0x1E)
				++v;
		};
		const int c = first >= 'a' && first <= 'z' ? first - 32 : first;
		if (c == 'B') {
			raise(str);
		} else if (c == 'J') {
			raise(dex);
		} else if (c == 'M') {
			raise(intel);
		} else if (str > dex) { // anything else: the highest of the three (a tie goes to the intelligence)
			raise(str > intel ? str : intel);
		} else {
			raise(dex > intel ? dex : intel);
		}
		return seRestRun();
	});
	return true;
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// sub_14338: what the tile (or the thing of that tile) that an actor stands on does to him: the lava tiles 0xF-0x1B (is_water_tile), 0xAA and 0xAB burn for 1-40 (twice for a kind that burns twice as hard) unless
// he is protected or immune, the webs 0x210-0x219 may paralyse him, 0x3A7 hurts the kinds 0x143 and 0x148, the fires and the like 1-15, 0x54A-0x54F 1-5
void Game::seHazardEffect(int actor, int hazard) {
	ObjList &al = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	al.movementFlags[actor] |= 8; // hazard_square_effect starts by marking the actor (flag 8: it has been dealt with this minute)
	if (al.status[actor] & 0x10)
		return;
	const World::Obj me = _world.objects[k];
	int cls = MovementClasses::flags(MovementClasses::classOf(me.type));
	bool protectedOne = (al.status[actor] & 1) != 0;
	auto hurt = [&](int dmg) { _combat.applyDamage(actor, actor, dmg); };
	if ((hazard >= 0x0F && hazard <= 0x1B) || hazard == 0xAA || hazard == 0xAB) {
		if (!protectedOne && !(cls & 8))
			hurt(seRoll(1, 40) * ((cls & 0x10) ? 2 : 1));
	}
	if (hazard >= 0x210 && hazard <= 0x219) {
		int str = _combat.adjustedStrength(actor); // adjusted_strength (sub_285A0)
		if (!protectedOne && str < seRoll(1, 30) && me.type != 0x150) {
			al.status[actor] |= 2;
			message(_combat.nameOf(actor) + " is stuck in a web!\n");
		}
	} else if (hazard == 0x3A7) {
		if (me.type == 0x143 || me.type == 0x148)
			hurt(seRoll(1, 7));
	} else if (hazard == 0x383 || hazard == 0x406 || (hazard >= 0x42B && hazard <= 0x42F) || (hazard >= 0x434 && hazard <= 0x437)) {
		if (!protectedOne && !(cls & 8))
			hurt(seRoll(1, 15) * ((cls & 0x10) ? 2 : 1));
	} else if (hazard >= 0x54A && hazard <= 0x54F) {
		if (!protectedOne && me.type != 0x11A)
			hurt(seRoll(1, 5));
	}
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// advance_time (sub_14746), what an advance of `minutes` does in Savage Empire; the turn loop calls it for one minute, resting for twenty, the scenes for an hour, a change of level for none:
// the device timer; for every actor that is there: the torches the member holds, then the minutes one by one (seActorMinute), then the hazards (sub_145A4, once for the call); then the clock (an hour that
// goes by lowers the rest cooldown byte_42249 and the liquor counter byte_4226E and sets the people to their schedules, sub_2800B; a new hour clears the flags 0x24/0x25 and sets 0x27 of the globals,
// byte_4226C/D/F), and the light of the place (byte_42253).
// APPROX(114): the stray local var_C of the awakening (it is never set: the original looks for a bed 0xF6 on a square it does not know, and for 0x126 it makes the parts 0x125 / 0x127) is not done: the
// sleeper takes its own picture again and that is all; word_3FC6A (a chance of one in eight, read by a routine of the sky) and the
// sky picture at a long advance (sub_38E06) are left out
void Game::seAdvanceTime(int minutes) {
	ObjList &al = _world.actors;
	std::vector<uint8_t> &g = al.globals;
	seTimerTick(minutes);
	for (int t = 0; t < 2 && g.size() > 0x13; ++t) { // the two counters at ds:27FA (byte_4225A, the totem's light, and the byte after it) fall by the minutes of the call, to 0
		if (g[0x12 + t])
			g[0x12 + t] = g[0x12 + t] > minutes ? (uint8_t)(g[0x12 + t] - minutes) : 0;
	}
	seRoll(0, 7); // (word_3FC6A: a flag the sky reads; its roll is made here so that the random numbers go as the original's)
	bool lit = false;
	for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
		int k = _world.actorObject(actor);
		if (k < 0 || _world.objects[k].deleted || _world.objects[k].type == 0)
			continue;
		if (al.status[actor] & 0x80)
			seTorches(actor, minutes, lit);
		for (int m = 0; m < minutes; ++m)
			seActorMinute(actor);
		seHazardsOf(actor);
		al.movementFlags[actor] &= 0xF7; // (the flag of a hit, set by hit_flash, lasts to here)
	}
	for (int m = 0; m < minutes; ++m) {
		gameClock.advance(1);
		if (gameClock.minute != 0)
			continue;
		if (_restCooldown > 0)
			--_restCooldown;
		if (g.size() > 0x26 && g[0x26])
			--g[0x26];
		_actors.seHourChanged(gameClock);
	}
	if (_seLastHour != gameClock.hour) {
		if (_seLastHour >= 0 && g.size() > 0x27) {
			g[0x24] = 0;
			g[0x25] = 0;
			g[0x27] = 1;
		}
		_seLastHour = gameClock.hour;
	}
	seLightLevel(lit);
	_creatures.despawn(x, y, z);
	_creatures.checkEggs(x, y, z, gameClock.hour);
	if (al.hp[1] == 0 && (al.status[1] & 0x10))
		avatarDied();
}

// the lit torches (0xD1) a member holds in the hands: half of the time one burns, and when its quality (the minutes it has left) is not more than the minutes that pass it is gone ("A torch burned out.")
void Game::seTorches(int actor, int minutes, bool &lit) {
	std::vector<int> inv;
	_world.inventory(actor, inv, false);
	for (int i : inv) {
		World::Obj &t = _world.objects[i];
		if (t.deleted || t.location() != ObjRecord::READIED || t.type != 0xD1)
			continue;
		if (seRoll(0, 1) == 0) {
			lit = true;
			continue;
		}
		if (t.quality <= minutes) {
			message("A torch burned out.\n");
			_world.deleteObject(i);
		} else {
			lit = true;
			t.quality = (uint8_t)(t.quality - minutes);
		}
	}
}

// one minute of one actor: the helper Motazz sent goes when the fight is over; protection (status 1), the wild state (object status 0x80, at the end of the fight), the curse (0x40) and the charm
// (4) wear off one minute in 26 (the charm through end_charm, sub_281BB); paralysis (status 2) one minute in four when the strength reaches a roll of 1 to 30; sleep (status 4, except the sleep
// of a schedule, worktype 0x91) one minute in 21 when the actor is in the part of the world that is loaded, and it takes its own picture again; poison (status 8, not protected, not the actor 0x19) hurts one minute in eight.
void Game::seActorMinute(int actor) {
	ObjList &al = _world.actors;
	int k = _world.actorObject(actor);
	if (k < 0)
		return;
	World::Obj &o = _world.objects[k];
	std::vector<uint8_t> &g = al.globals;
	bool fight = g.size() > 0x78 && g[0x78];
	if (actor != 0 && actor == _seAid && !fight) { // sub_14746 14881
		al.worktype[actor] = 0x13;
		al.status[actor] = (uint8_t)((al.status[actor] & 0x9F) | 0x60);
		_seAid = 0;
	}
	if ((al.status[actor] & 1) && seRoll(0, 25) == 0)
		al.status[actor] &= 0xFE;
	if ((o.status & 0x80) && !fight)
		o.status &= 0x7F;
	if ((o.status & 0x40) && seRoll(0, 25) == 0)
		o.status &= 0xBF;
	if ((o.status & 4) && seRoll(0, 25) == 0)
		endCharm(actor);
	if ((al.status[actor] & 2) && seRoll(0, 3) == 0 && seStrength(actor) >= seRoll(1, 30))
		al.status[actor] &= 0xFD;
	if ((al.status[actor] & 4) && al.worktype[actor] != 0x91 && mdInViewAt(o.x, o.y, o.z) && seRoll(0, 20) == 0) {
		al.status[actor] &= 0xFB;
		o.type = al.baseObjFrame[actor] & 0x3FF;
		o.frame = (uint8_t)(al.baseObjFrame[actor] >> 10);
	}
	if ((al.status[actor] & 8) && !(al.status[actor] & 1) && actor != 0x19 && seRoll(0, 7) == 0)
		_combat.applyDamage(actor, actor, 1);
}

// byte_42253 at the end of advance_time: below the surface 0 (2 on level 2 until the lights are put out, bit 4 of the flags of actor 1); on the surface 1 at night and by day from 6:40 to 18:00
// climbing and falling by one in ten minutes from 2 to 7; a lit torch held or a totem's light (byte_4225A) makes it 2 at least
void Game::seLightLevel(bool lit) {
	int t = gameClock.hour * 60 + gameClock.minute, light;
	if (z == 2 && !(_world.actors.talkFlags[1] & 4))
		light = 2;
	else if (z > 0)
		light = 0;
	else if (t < 400 || t > 1080)
		light = 1;
	else if (t < 440)
		light = (t - 400) / 10 + 2;
	else if (t <= 1040)
		light = 7;
	else
		light = (1080 - t) / 10 + 2;
	if (light < 2 && (lit || (_world.actors.globals.size() > 0x12 && _world.actors.globals[0x12])))
		light = 2;
	_seLight = light;
}

} // namespace Ultima6
} // namespace Ultima6

namespace Ultima6 {
namespace Ultima6 {

// the Attack command's target and blow (sub_2B9E7 with attack_with_weapon, Combat::seAttack): a person or thing on the square is named ("pass." for oneself); an empty square is "nothing!" when it
// is not to be seen (black), else the name of its ground; then a line, and the blow: "Out of range!" (with the tone 0x1C) when it is too far, "Not possible." when the weapon does nothing to what
// is there (a web without fire, a tree without the fire axe)
void Game::seAttackCommand(int attacker, int weapon, int tx, int ty) {
	int ka = _world.actorObject(attacker);
	if (ka < 0)
		return;
	const World::Obj &me = _world.objects[ka];
	int victim = -1;
	int tobj = _combat.seTargetObject(attacker, tx, ty, victim);
	if (me.x == tx && me.y == ty) {
		message("pass.\n");
		return;
	}
	const int cursorTarget = seTargetAt(tx, ty); // what the cursor chose (target_at_square, spill included), named by object_name alone: no article, a person by his kind
	if (cursorTarget >= 0 && !_world.objects[cursorTarget].invisible()) {
		message(bareName(_world.objects[cursorTarget]) + ".\n");
	} else if (victim >= 0) {
		message(_combat.nameOf(victim) + ".\n");
	} else if (tobj >= 0) {
		message(bareName(_world.objects[tobj]) + ".\n");
	} else {
		ViewGrid view;
		ViewBuilder builder(_world);
		builder.build(x, y, z, _seLight, view);
		int cx = tx - x + 5, cy = ty - y + 5;
		bool dark = cx < 0 || cx > 10 || cy < 0 || cy > 10 || view.tile[cy][cx] == ViewGrid::UNSEEN || view.tile[cy][cx] == view.dark;
		if (dark) {
			message("nothing!\n");
		} else {
			int mask = z == 0 ? 0x3FF : 0xFF;
			message(Describe::tileName(_world, _world.map.tile(z, tx & mask, ty & mask), false) + ".\n");
		}
	}
	message("\n");
	if (victim >= 0 && attacker != victim) { // the attacker turns to the one it strikes
		int tk = _world.actorObject(victim);
		int fx = _world.objects[tk].x - me.x, fy = _world.objects[tk].y - me.y;
		_actors.face(attacker, std::abs(fx) > std::abs(fy) ? (fx < 0 ? 6 : 2) : (fy < 0 ? 0 : 4));
	}
	int rc = _combat.seAttack(attacker, weapon, tx, ty, true);
	if (rc == 2) {
		message("Out of range!\n");
		sfx(0x1C);
	} else if (rc == 3) {
		message("Not possible.\n");
	}
}

} // namespace Ultima6
} // namespace Ultima6
