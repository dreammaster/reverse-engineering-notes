#include "shannara/world.h"
#include <cstdio>
#include <cstdlib>

namespace Shannara {

// The fields of the tree by object type (sub_1A200 .. sub_1A4E8): location / slot / next sibling are at +0Ah / +0Ch / +0Dh for items and characters (types 2, 5) and
// one byte later for containers (3); rooms and props (1, 4) have none. Child lists: types 1, 4 at +0Ah; 2 at +0Fh; 3 at +10h + 2 * slot; 5 at +0Fh + 2 * slot.

static bool hasTreeFields(int type) { return type == kItem || type == kContainer || type == kCharacter; }
static size_t shift(int type) { return type == kContainer ? 1 : 0; }

int World::location(int obj) const {
	if (!valid(obj) || !hasTreeFields(type(obj)))
		return 0;
	return _s.objects[obj - 1].u16(0xA + shift(type(obj)));
}

void World::setLocation(int obj, int loc) {
	if (valid(obj) && hasTreeFields(type(obj)))
		_s.objects[obj - 1].setU16(0xA + shift(type(obj)), (uint16)loc);
}

int World::slot(int obj) const {
	if (!valid(obj) || !hasTreeFields(type(obj)))
		return 0;
	return _s.objects[obj - 1].raw[0xC + shift(type(obj))];
}

void World::setSlot(int obj, int slot) {
	if (valid(obj) && hasTreeFields(type(obj)))
		_s.objects[obj - 1].raw[0xC + shift(type(obj))] = (byte)slot;
}

int World::nextSibling(int obj) const {
	if (!valid(obj) || !hasTreeFields(type(obj)))
		return 0;
	return _s.objects[obj - 1].u16(0xD + shift(type(obj)));
}

void World::setNextSibling(int obj, int next) {
	if (valid(obj) && hasTreeFields(type(obj)))
		_s.objects[obj - 1].setU16(0xD + shift(type(obj)), (uint16)next);
}

static size_t listOffset(int type, int slot) {
	switch (type) {
	case kRoom:
	case kProp:
		return 0xA;
	case kItem:
		return 0xF;
	case kContainer:
		return 0x10 + 2 * slot;
	default:
		return 0xF + 2 * slot;
	}
}

int World::listHead(int parent, int slot) const {
	if (!valid(parent) || slot < 0 || slot >= Tables::kSlotCounts[type(parent) - 1])
		return 0;
	return _s.objects[parent - 1].u16(listOffset(type(parent), slot));
}

void World::setListHead(int parent, int slot, int child) {
	if (!valid(parent) || slot < 0 || slot >= Tables::kSlotCounts[type(parent) - 1])
		return;
	_s.objects[parent - 1].setU16(listOffset(type(parent), slot), (uint16)child);
}

bool World::isWithin(int obj, int ancestor) const {
	int a = location(obj);
	for (int guard = 0; a != 0 && guard < 4096; guard++) {
		if (a == ancestor)
			return true;
		a = location(a);
	}
	return false;
}

void World::move(int obj, int newParent, int slot) {
	if (getenv("SHANNARA_TRACE_MOVE"))
		fprintf(stderr, "move %d -> %d slot %d\n", obj, newParent, slot);
	int oldParent = location(obj);
	int oldSlot = this->slot(obj);
	int p = listHead(oldParent, oldSlot);
	if (p == obj) {
		setListHead(oldParent, oldSlot, nextSibling(obj));
	} else {
		for (int guard = 0; p != 0 && guard < 4096; guard++) {
			int nx = nextSibling(p);
			if (nx == obj) {
				setNextSibling(p, nextSibling(obj));
				break;
			}
			p = nx;
		}
	}
	setLocation(obj, newParent);
	setSlot(obj, slot);
	if (newParent != 0) {
		int oldHead = listHead(newParent, slot);
		setListHead(newParent, slot, obj);
		setNextSibling(obj, oldHead);
	}
	// the original then clears the user interface's selection if it was obj (sub_10F70); the interface does that where it calls move
}

// Attributes: descriptor {bit, typeMask} per attribute (1-based), bit counted from record offset 8.
byte *World::attrByte(int obj, int attr, int &bit) const {
	if (!valid(obj) || attr < 1 || attr > Tables::kAttrCount)
		return nullptr;
	const ObjectRecord &r = _s.objects[obj - 1];
	const Tables::AttrDesc &d = Tables::kAttrs[attr - 1];
	if (!((d.typeMask >> (r.type - 1)) & 1))
		return nullptr;                                  // the attribute does not apply to this type
	bit = d.bit & 7;
	size_t off = 8 + (d.bit >> 3);
	if (off >= r.raw.size())
		return nullptr;
	return const_cast<byte *>(&r.raw[off]);
}

bool World::hasAttr(int obj, int attr) const {
	int bit = 0;
	byte *p = attrByte(obj, attr, bit);
	return p && ((*p >> bit) & 1);
}

void World::setAttr(int obj, int attr) {
	int bit = 0;
	if (byte *p = attrByte(obj, attr, bit))
		*p |= (byte)(1 << bit);
}

void World::clearAttr(int obj, int attr) {
	int bit = 0;
	if (byte *p = attrByte(obj, attr, bit))
		*p &= (byte)~(1 << bit);
}

// Where the default verb lives, by type (sub_1A7CC / sub_1A834): items, containers, props, characters.
static int defaultVerbOffset(int type) {
	switch (type) {
	case kItem: return 0x1D;
	case kContainer: return 0x24;
	case kProp: return 0x0C;
	case kCharacter: return 0x25;
	default: return -1;
	}
}

int World::defaultVerb(int obj) const {
	int off = valid(obj) ? defaultVerbOffset(type(obj)) : -1;
	return off < 0 ? 0 : _s.objects[obj - 1].raw[off];
}

void World::setDefaultVerb(int obj, int verb) {
	int off = valid(obj) ? defaultVerbOffset(type(obj)) : -1;
	if (off >= 0)
		_s.objects[obj - 1].raw[off] = (byte)verb;
}

static int pointsOffset(int type) {
	switch (type) {
	case kRoom: return 0x0C;
	case kItem: return 0x15;
	case kContainer: return 0x1C;
	default: return -1;
	}
}

int World::points(int obj) const {
	int off = valid(obj) ? pointsOffset(type(obj)) : -1;
	return off < 0 ? 0 : (int)_s.objects[obj - 1].u32(off);
}

void World::setPoints(int obj, int points) {
	int off = valid(obj) ? pointsOffset(type(obj)) : -1;
	if (off < 0)
		return;
	ObjectRecord &o = _s.objects[obj - 1];
	o.setU16(off, (uint16)(points & 0xFFFF));
	o.setU16(off + 2, (uint16)((uint32)points >> 16));
}

} // namespace Shannara
