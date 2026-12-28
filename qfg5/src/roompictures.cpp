/*
 * The pictures of the world (QG2DObject): doors, shutters, fallen things and the like, each a sprite of one view of a room that stands on one of
 * its sub-frames until a room moves it. The world builder of a new game (0x4D8830) makes them all; tools/worlddata.py records what it makes.
 * A room finds one with WorldLookup and either sets its frame (slot +0x3C) or has it play up or down to a frame, with a sound (slot +0x38), which may start a little later.
 */
#include "qgm.h"
#include "roomengine.h"
#include <algorithm>
#include <stdlib.h>

namespace {

struct WorldPicture {
	int room, id, graphic, views, frame, heading;
};
struct WorldPerson {
	int room, id, model, entry, tree, noun, verb, cond, seq;
};
struct WorldItem {
	int room, id, item, entry, count;
};
struct WorldValue {
	int id, value;
};
struct WorldStock {
	int owner, item, count;
};
#include "world_data.inc"

enum {
	kHidden = 0x7FFF, kLastFrame = -1, kMaxViews = 10, kObjId = 0x24, kObjName = 0xC0, kItemModelBase = 0x18A24,
	kObjValueId = 0x14, kObjValue = 0x1C
};

/* What _gone holds: a character's id, or an item's id and the entry point it lay at. */
uint32_t goneKey(const WorldItem &w) {
	return (uint32_t)w.id << 16 | (uint32_t)w.entry;
}

const WorldPicture *worldPicture(int id) {
	for (const WorldPicture &p : kWorldPictures)
		if (p.id == id)
			return &p;
	return 0;
}

uint32_t graphicOf(const WorldPicture &p, int view) {
	return (uint32_t)(p.room * 1000 + view * 100 + p.graphic);
}

} // End of anonymous namespace

/* The characters and items the world builder put in the room: they are at their entry points when it is entered, before its code looks them up.
   An item's model has the item's number less a fixed amount; it rests on the last frame of its animation. */
void RoomEngine::addWorldPeople() {
	for (const WorldPerson &w : kWorldPeople) {
		bool lies = false;
		for (const Body &b : _bodies)
			lies = lies || (b.room == _number && b.id == w.id);
		if (w.room != _number || (!lies && _gone.count((uint32_t)w.id)))
			continue;
		const uint32_t o = newPerson((uint32_t)w.id, w.model, 0, w.entry, 0);
		if (lies)
			if (Foe *f = foeOf(o)) {          // dead already, whatever the room asks of it
				f->dead = true;
				f->health = 0;
			}
		const QgmTree *t = w.tree > 0 ? _client->tree(w.tree) : 0;
		const QgmNode *node = t ? qgmFind(*t, w.noun, w.verb, w.cond, w.seq) : 0;
		if (!node)
			continue;
		if (RoomPerson *person = personAt(o)) {
			person->name = node->text;
			writeString(o + kObjName, person->name.substr(0, 31));
		}
	}
	for (const WorldItem &w : kWorldItems)
		if (w.room == _number && !_gone.count(goneKey(w)))
			layItem(w.id, w.item, w.entry, w.count);
	for (const Dropped &d : _dropped)
		if (d.room == _number)
			layItem(d.id, d.item, d.entry, d.count);
}

void RoomEngine::layItem(int id, int item, int entry, int count) {
	const uint32_t o = newPerson((uint32_t)id, item - kItemModelBase, 0, entry, 0);
	if (RoomPerson *thing = personAt(o)) {
		thing->item = item;
		thing->count = count;
		thing->name = itemName(item);
		write32(o, vtable(kVmFreeModel));
		write32(o + 0x1C, (uint32_t)(item - kItemModelBase));   // where a room reads what it is
		const uint32_t model = (uint32_t)thing->model * 100;
		const uint32_t frames = _world->animFrames ? _world->animFrames(model) : 0;
		_world->setActorRest(thing->actor, model, frames ? frames - 1 : 0);
	}
}

void RoomEngine::dropItem(int item, int entry) {
	const Dropped d = {_number, _nextWorldId++, item, entry, 1};
	_dropped.push_back(d);
	layItem(d.id, item, entry, d.count);
}

void RoomEngine::removeWorldObject(int id) {
	for (size_t i = 0; i < _people.size(); i++)
		if (_people[i].id == (uint32_t)id && !_people[i].hidden) {
			if (_people[i].item)   // the hand that takes an item out of the world is the hero's
				_inventory.add(_people[i].item, _people[i].count, 0);
			removeObject(_people[i].obj);
			return;
		}
	if (const WorldPicture *p = worldPicture(id))
		if (p->room == _number)
			_gone.insert((uint32_t)id);
}

/* The original's world keeps its characters, so one killed still lies in its room, unless it has been searched (which takes it out of the world
 * when the room is left, as fleeing does). Those the rooms make for themselves are theirs to make again. */
void RoomEngine::keepBody(const Foe &f) {
	const RoomPerson *p = personAt(f.obj);
	Body b = {_number, 0, {0, 0, 0}, 0};
	if (!p || !_world->actorPlace(f.actor, b.pos, &b.yaw))
		return;
	for (const WorldPerson &w : kWorldPeople)
		if (w.room == _number && (uint32_t)w.id == p->id) {
			b.id = w.id;
			_bodies.push_back(b);
			return;
		}
}

void RoomEngine::forgetBody(uint32_t object) {
	const RoomPerson *p = personAt(object);
	if (!p)
		return;
	for (size_t i = _bodies.size(); i--;)
		if (_bodies[i].room == _number && (uint32_t)_bodies[i].id == p->id)
			_bodies.erase(_bodies.begin() + i);
}

/* One of them that has been killed or taken does not come back. */
void RoomEngine::rememberGone(uint32_t object) {
	const RoomPerson *p = personAt(object);
	if (!p)
		return;
	for (const WorldPerson &w : kWorldPeople)
		if (w.room == _number && (uint32_t)w.id == p->id)
			_gone.insert((uint32_t)w.id);
	for (const WorldItem &w : kWorldItems)
		if (w.room == _number && (uint32_t)w.id == p->id && w.entry == p->entry)
			_gone.insert(goneKey(w));
	for (size_t i = 0; i < _dropped.size(); i++)
		if (_dropped[i].room == _number && (uint32_t)_dropped[i].id == p->id) {
			_dropped.erase(_dropped.begin() + i);
			break;
		}
}

void RoomEngine::removeObject(uint32_t object) {
	RoomPerson *p = personAt(object);
	if (!p || _leaving)
		return;
	rememberGone(object);
	forgetBody(object);
	p->hidden = true;
	if (Foe *f = foeOf(p->obj))
		f->dead = true;
}

/* The numbers the world keeps for its rooms: objects of their own, which rooms find by id and read and write at +0x1C. */
void RoomEngine::makeWorldValues() {
	_values.clear();
	for (const WorldValue &v : kWorldValues) {
		const uint32_t o = persist(0x40);
		write32(o, vtable(kVmValue));
		write32(o + kObjValueId, (uint32_t)v.id);
		write32(o + kObjValue, (uint32_t)v.value);
		_values[(uint32_t)v.id] = o;
	}
}

bool RoomEngine::isWorldPicture(uint32_t id) {
	return worldPicture((int)id) != 0;
}

uint32_t RoomEngine::pictureObject(uint32_t id) {
	const std::map<uint32_t, uint32_t>::const_iterator it = _pictures.find(id);
	if (it != _pictures.end())
		return it->second;
	const uint32_t o = makeActorLike(kVmObject2D, 0x400);
	write32(o + kObjId, id);
	_pictures[id] = o;
	return o;
}

void RoomEngine::addWorldStock() {
	for (const WorldStock &s : kWorldStock)
		_inventory.add(s.item, s.count, s.owner);
}

/* Returns true when a step has to wait for the picture to get there. */
bool RoomEngine::movePicture(uint32_t object, int frame, uint32_t sound, int soundDelayMs, uint32_t script, uint32_t atom) {
	const WorldPicture *p = worldPicture((int)read32(object + kObjId));
	if (!p)
		return false;
	// the number of frames and their pace, from the graphic of the first view it stands in
	int subs = 1, delay = 100;
	for (int view = 0; view < kMaxViews; view++)
		if (p->views >> view & 1) {
			_client->graphicInfo(graphicOf(*p, view), &subs, &delay);
			break;
		}
	const std::map<int, int>::const_iterator it = _pictureFrames.find(p->id);
	int from = it != _pictureFrames.end() ? it->second : p->frame;
	for (size_t i = 0; i < _pictureMoves.size();) {
		if (_pictureMoves[i].id != p->id) {
			i++;
			continue;
		}
		// turned around on its way
		const PictureMove m = _pictureMoves[i];
		const int done = std::min((int)((_clock - m.startMs) / m.stepMs), abs(m.to - m.from));
		from = m.from + (m.to < m.from ? -done : done);
		_pictureMoves.erase(_pictureMoves.begin() + i);
		if (m.atom)
			finishAtom(m.script, m.atom);
	}
	const int to = frame == kLastFrame ? subs - 1 : frame;
	_pictureFrames[p->id] = to;
	if (!sound)
		return false;
	const uint32_t s = p->room == _number ? newSound(sound) : 0;
	if (s)
		startSound(s, (uint32_t)std::max(soundDelayMs, 0));
	if (to == from || to == kHidden || from == kHidden)
		return false;
	PictureMove m = {p->id, from, to, _clock, (uint32_t)std::max(delay, 1), script, atom};
	_pictureMoves.push_back(m);
	return true;
}

void RoomEngine::updatePictures() {
	for (size_t i = 0; i < _pictureMoves.size();) {
		const PictureMove m = _pictureMoves[i];
		if (_clock - m.startMs < m.stepMs * (uint32_t)abs(m.to - m.from)) {
			i++;
			continue;
		}
		_pictureMoves.erase(_pictureMoves.begin() + i);
		if (m.atom)
			finishAtom(m.script, m.atom);
	}
}

std::vector<RoomEngine::ShownPicture> RoomEngine::shownPictures(int view) const {
	std::vector<ShownPicture> list;
	for (const WorldPicture &p : kWorldPictures) {
		if (p.room != _number || !(p.views >> view & 1) || _gone.count((uint32_t)p.id))
			continue;
		const std::map<int, int>::const_iterator it = _pictureFrames.find(p.id);
		int sub = it != _pictureFrames.end() ? it->second : p.frame;
		for (const PictureMove &m : _pictureMoves)
			if (m.id == p.id) {
				const int done = std::min((int)((_clock - m.startMs) / m.stepMs), abs(m.to - m.from));
				sub = m.from + (m.to < m.from ? -done : done);
			}
		if (sub == kHidden)
			continue;
		const ShownPicture shown = {graphicOf(p, view), sub};
		list.push_back(shown);
	}
	return list;
}
