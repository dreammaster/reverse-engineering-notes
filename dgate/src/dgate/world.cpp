#include "dgate/world.h"

namespace DGate {

// Where the fields are in the record of a room, item, container, scenery, character; -1 = it has none
static const struct {
	int8 size;
	int8 offset[5];
} kFields[] = {
	{4, {0x00, 0x00, 0x00, 0x00, 0x00}},     // name
	{4, {0x04, 0x04, 0x04, 0x04, 0x04}},     // short name
	{2, {-1,   0x0B, 0x0B, -1,   0x0A}},     // location
	{1, {-1,   0x0D, 0x0D, -1,   0x0C}},     // slot
	{2, {-1,   0x0E, 0x0E, -1,   0x0D}},     // next in the same list
	{2, {0x0A, 0x10, 0x10, 0x0A, 0x0F}},     // first in the list, per slot
	{4, {-1,   0x12, 0x14, -1,   0x15}},     // size
	{4, {-1,   -1,   0x18, -1,   0x19}},     // capacity; characters: per slot
	{4, {0x0C, 0x16, 0x1C, -1,   -1}},       // points
	{4, {0x14, 0x1A, 0x20, -1,   0x21}},     // icon
	{4, {-1,   0x1E, 0x24, 0x0C, 0x25}},     // default verb
	{4, {-1,   0x22, 0x28, 0x10, 0x29}},     // verb menu
	{4, {0x10, 0x26, 0x2C, 0x14, 0x2D}}      // handler
};

int World::fieldOffset(Field field, int obj, int more) const {
	if (!valid(obj))
		return -1;
	const int offset = kFields[field].offset[type(obj) - 1];
	if (offset < 0 || more < 0 || offset + more + kFields[field].size > ObjectRecord::kMaxSize)
		return -1;
	return offset + more;
}

int32 World::get(Field field, int obj, int more) const {
	const int offset = fieldOffset(field, obj, more);
	if (offset < 0)
		return 0;
	const byte *p = _s.objects[obj - 1].raw + offset;
	switch (kFields[field].size) {
	case 1:
		return p[0];
	case 2:
		return (int16)(p[0] | p[1] << 8);
	default:
		return (int32)(p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24);
	}
}

void World::set(Field field, int obj, int32 value, int more) {
	const int offset = fieldOffset(field, obj, more);
	for (int i = 0; offset >= 0 && i < kFields[field].size; i++)
		_s.objects[obj - 1].raw[offset + i] = (byte)((uint32)value >> 8 * i);
}

// ---- attributes

bool World::attrPlace(int obj, int attr, int &offset, byte &mask) const {
	if (!valid(obj) || attr < 1 || attr > Tables::kAttributeCount)
		return false;
	const Tables::AttributeDef &def = Tables::kAttributes[attr - 1];
	if (!(def.types >> (type(obj) - 1) & 1))
		return false;
	offset = 8 + def.bit / 8;
	mask = (byte)(1 << def.bit % 8);
	return true;
}

bool World::hasAttr(int obj, int attr) const {
	int offset;
	byte mask;
	return attrPlace(obj, attr, offset, mask) && (_s.objects[obj - 1].raw[offset] & mask);
}

void World::changeAttr(int obj, int attr, bool on) {
	int offset;
	byte mask;
	if (!attrPlace(obj, attr, offset, mask))
		return;
	byte &b = _s.objects[obj - 1].raw[offset];
	b = on ? b | mask : b & ~mask;
}

// ---- what is where

void World::move(int obj, int parent, int slot) {
	const int oldParent = location(obj), oldSlot = this->slot(obj);
	int o = first(oldParent, oldSlot);
	if (o == obj) {
		setFirst(oldParent, oldSlot, next(obj));
	} else {
		while (o && next(o) != obj)
			o = next(o);
		if (o)
			setNext(o, next(obj));
	}
	setLocation(obj, parent);
	setSlot(obj, slot);
	if (parent) {
		const int oldFirst = first(parent, slot);
		setFirst(parent, slot, obj);
		setNext(obj, oldFirst);
	}
}

bool World::isInside(int obj, int ancestor) const {
	for (int o = location(obj); o; o = location(o))
		if (o == ancestor)
			return true;
	return false;
}

World::Fit World::checkFit(int obj, int holder, int slot) const {
	if (isInside(holder, obj))
		return kInsideItself;
	uint32 sum = (uint32)size(obj);
	for (int o = first(holder, slot); o; o = next(o))
		sum += (uint32)size(o);
	return (int32)sum > capacity(holder, slot) ? kNoSpace : kFits;
}

bool World::contentsVisible(int obj, int slot) const {
	const int t = type(obj);
	if (t == kRoom || t == kCharacter || slot == 0)
		return true;
	if (slot != 1)
		return false;
	if (t == kContainer && hasAttr(obj, kAttrContainer) && (hasAttr(obj, kAttrOpen) || hasAttr(obj, kAttrTransparent)))
		return true;
	return (t == kItem || t == kContainer) && hasAttr(obj, kAttrSurface);
}

bool World::contentsReachable(int obj, int slot) const {
	const int t = type(obj);
	if (t == kRoom)
		return obj == _s.vars.currentRoom;
	if (t == kCharacter || slot == 0)
		return true;
	if (slot != 1)
		return false;
	if (t == kContainer)
		return hasAttr(obj, kAttrContainer) && hasAttr(obj, kAttrOpen);
	return t == kItem && hasAttr(obj, kAttrSurface);
}

void World::walk(int obj, bool visibleOnly, ObjectVisitor &visitor, int actor) const {
	struct Level {
		int obj, slot, relation;
	};
	const int start = obj;
	std::vector<Level> path;
	int relation = -1, inner = 0;
	for (;;) {
		if (!valid(obj) || visitor.visit(obj, (int)path.size(), relation))
			return;
		int slot = 0;
		for (;;) {
			int child = 0;
			while (hasSlot(obj, slot)) {
				if (!visibleOnly || contentsVisible(obj, slot))
					child = first(obj, slot);
				if (child)
					break;
				slot++;
			}
			if (child) {
				if (obj == start && type(start) == kRoom)
					inner = kInRoom;
				else if (obj == actor)
					inner = kCarried;
				else if (relation == kInRoom)
					inner = kHeldInRoom;
				else if (relation == kCarried)
					inner = kHeldByCarried;
				// otherwise the last one stays, as in the original
				const Level level = {obj, slot, relation};
				path.push_back(level);
				relation = inner;
				obj = child;
				break;
			}
			if (path.empty())
				return;
			const int sibling = next(obj);
			if (sibling) {
				obj = sibling;
				break;
			}
			// back to the holder, and on with its next slot
			obj = path.back().obj;
			slot = path.back().slot + 1;
			relation = path.back().relation & 0xFF;      // the original keeps a byte
			path.pop_back();
		}
	}
}

// ---- verb menus

int32 World::poolValue(int index) const {
	return index < ARRAYSIZE(_s.vars.verbMenuPool) ? _s.vars.verbMenuPool[index] : 0;
}

std::vector<int> World::verbMenu(int obj) const {
	std::vector<int> verbs;
	const int start = menuStart(obj);
	for (int i = start; start >= 0 && poolValue(i); i++)
		verbs.push_back(poolValue(i));
	return verbs;
}

void World::removeVerb(int obj, int verb) {
	int i = menuStart(obj);
	if (i < 0)
		return;
	while (poolValue(i) && poolValue(i) != verb)
		i++;
	for (; poolValue(i); i++)
		_s.vars.verbMenuPool[i] = poolValue(i + 1);
}

bool World::addVerb(int obj, int verb) {
	int i = menuStart(obj);
	if (i < 0)
		return false;
	while (poolValue(i))
		i++;
	if (i + 1 >= ARRAYSIZE(_s.vars.verbMenuPool) || poolValue(i + 1))
		return false;            // the next list starts there
	_s.vars.verbMenuPool[i] = verb;
	return true;
}

void World::clearVerbs(int obj) {
	const int start = menuStart(obj);
	for (int i = start; start >= 0 && poolValue(i); i++)
		_s.vars.verbMenuPool[i] = 0;
}

} // namespace DGate
