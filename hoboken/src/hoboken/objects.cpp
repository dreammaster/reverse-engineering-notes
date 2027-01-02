#include "hoboken/objects.h"

#include "hoboken/tables/layout.inc"

namespace Hoboken {

// record offsets by type 0..8; -1 = the type has no such field
//                                none room item weap scen char hero enemy fixt
static const int kLocation[9] = {-1, -1, 8, 6, -1, 6, 8, -1, 6};
static const int kSlot[9]     = {-1, -1, 10, 8, -1, 8, 10, -1, 8};   // a byte
static const int kNext[9]     = {-1, -1, 12, 10, -1, 10, 12, -1, 10};
static const int kLists[9]    = {-1, 6, 14, -1, -1, 12, 14, -1, -1}; // the first list head
static const int kVerb[9]     = {-1, -1, 22, -1, 6, 18, -1, -1, 12};
static const int kHandler[9]  = {-1, 10, 26, -1, 10, 22, 52, 42, 16};

static const int kRoomVerb = 0x12;

int ObjectModel::count() const {
	return kObjectCount;
}

ObjectType ObjectModel::type(int id) const {
	return valid(id) ? (ObjectType)kObjectType[id] : kNoObject;
}

int ObjectModel::word(int id, int offset) const {
	const byte *r = _state.record(id);
	return r && offset >= 0 ? r[offset] | (r[offset + 1] << 8) : 0;
}

void ObjectModel::setWord(int id, int offset, int value) {
	byte *r = _state.record(id);
	if (r && offset >= 0) {
		r[offset] = (byte)value;
		r[offset + 1] = (byte)(value >> 8);
	}
}

int ObjectModel::location(int id) const {
	return word(id, kLocation[type(id)]);
}

void ObjectModel::setLocation(int id, int parent) {
	setWord(id, kLocation[type(id)], parent);
}

int ObjectModel::slot(int id) const {
	return kSlot[type(id)] >= 0 ? _state.record(id)[kSlot[type(id)]] : 0;
}

void ObjectModel::setSlot(int id, int slot) {
	if (kSlot[type(id)] >= 0)
		_state.record(id)[kSlot[type(id)]] = (byte)slot;
}

int ObjectModel::nextSibling(int id) const {
	return word(id, kNext[type(id)]);
}

void ObjectModel::setNextSibling(int id, int next) {
	setWord(id, kNext[type(id)], next);
}

int ObjectModel::listCount(int id) const {
	return valid(id) ? kTypeTable[type(id) - 1][0] : 0;
}

int ObjectModel::listHead(int parent, int slot) const {
	return slot >= 0 && slot < listCount(parent) ? word(parent, kLists[type(parent)] + 2 * slot) : 0;
}

void ObjectModel::setListHead(int parent, int slot, int head) {
	if (slot >= 0 && slot < listCount(parent))
		setWord(parent, kLists[type(parent)] + 2 * slot, head);
}

void ObjectModel::move(int id, int newParent, int newSlot) {
	int parent = location(id), at = slot(id);
	int head = listHead(parent, at);
	if (head == id) {
		setListHead(parent, at, nextSibling(id));
	} else {
		for (int prev = head; prev; prev = nextSibling(prev)) {
			if (nextSibling(prev) == id) {
				setNextSibling(prev, nextSibling(id));
				break;
			}
		}
	}
	setLocation(id, newParent);
	setSlot(id, newSlot);
	if (newParent) {
		int first = listHead(newParent, newSlot);
		setListHead(newParent, newSlot, id);
		setNextSibling(id, first);
	}
}

byte *ObjectModel::attributeByte(int id, int attribute, byte &mask) const {
	if (!valid(id) || attribute <= 0 || attribute > kAttributeCount || !(kAttributes[attribute][1] & (1 << (type(id) - 1))))
		return nullptr;
	int bit = kAttributes[attribute][0];
	mask = (byte)(1 << (bit & 7));
	return _state.record(id) + 4 + bit / 8;
}

bool ObjectModel::hasAttribute(int id, int attribute) const {
	byte mask = 0;
	const byte *b = attributeByte(id, attribute, mask);
	return b && (*b & mask);
}

void ObjectModel::setAttribute(int id, int attribute) {
	byte mask = 0;
	byte *b = attributeByte(id, attribute, mask);
	if (b)
		*b |= mask;
}

void ObjectModel::clearAttribute(int id, int attribute) {
	byte mask = 0;
	byte *b = attributeByte(id, attribute, mask);
	if (b)
		*b &= (byte)~mask;
}

int ObjectModel::defaultVerb(int id) const {
	return type(id) == kRoom ? kRoomVerb : word(id, kVerb[type(id)]);
}

void ObjectModel::setDefaultVerb(int id, int verb) {
	setWord(id, kVerb[type(id)], verb);
}

int ObjectModel::handlerIndex(int id) const {
	return word(id, kHandler[type(id)]);
}

} // namespace Hoboken
