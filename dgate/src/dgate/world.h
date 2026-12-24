/* The objects: what is where, and their fields and attributes (original: 0x13740 - 0x14E98, 0x17240 - 0x17380, 0x1E150 - 0x1E1C8).
 *
 * Objects have ids from 1; 0 means none. What an object holds is kept in up to three lists, the slots: 0 = in the room, in the hands, in it;
 * 1 = on it, worn. Fields that a type of object doesn't have read as 0 and ignore writing, the same for ids that don't exist. */
#ifndef DGATE_WORLD_H
#define DGATE_WORLD_H

#include "dgate/gamestate.h"

namespace DGate {

enum { kPlayer = 1 };

/** Attributes, 1-based as in the original. What is known about them: reversing/analysis/object_model.md. */
enum Attribute {
	kAttrMassNoun = 1,
	kAttrProperName = 2,
	kAttrPlural = 3,
	kAttrTakesAn = 4,
	kAttrMagicTarget = 5,        // unconfirmed
	kAttrOwn = 6,                // each object has its own use for it
	kAttrMentioned = 7,
	kAttrDone = 8,               // room visited, object taken before
	kAttrTakeOffered = 9,        // ... but it isn't portable yet
	kAttrAnimate = 10,
	kAttrSurface = 11,           // things can be put on or in it
	kAttrLight = 12,
	kAttrPortable = 13,
	kAttrTransparent = 14,
	kAttrOpen = 15,
	kAttrCanOpen = 16,
	kAttrVehicle = 17,           // unconfirmed
	kAttrContainer = 18,         // "in", not "on"
	kAttrLanding = 19,           // rooms; unconfirmed
	kAttrCannotOpen = 20,        // rooms
	kAttrFemale = 21,
	kAttrCanTalk = 22
};

/** Called for every object that World::walk comes to; returns true to stop. */
class ObjectVisitor {
public:
	virtual ~ObjectVisitor() {}
	/** depth: 0 for the object at the start. relation: how it is held, one of World::Relation or something else. */
	virtual bool visit(int obj, int depth, int relation) = 0;
};

class World {
public:
	enum Relation { kInRoom = 0, kCarried = 1, kHeldInRoom = 2, kHeldByCarried = 3 };
	enum Fit { kFits = 0, kNoSpace = 1, kInsideItself = 2 };

	explicit World(GameState &state) : _s(state) {}

	GameState &state() { return _s; }
	const GameState &state() const { return _s; }
	static bool valid(int obj) { return obj > 0 && obj <= Tables::kObjectCount; }
	int type(int obj) const { return valid(obj) ? _s.objects[obj - 1].type : 0; }

	// Fields
	int32 nameOffset(int obj) const { return get(kName, obj); }              // 1-based, in OBJECT.DAT
	int32 shortNameOffset(int obj) const { return get(kShortName, obj); }
	int location(int obj) const { return get(kLocation, obj); }
	void setLocation(int obj, int value) { set(kLocation, obj, value); }
	int slot(int obj) const { return get(kSlot, obj); }
	void setSlot(int obj, int value) { set(kSlot, obj, value); }
	int next(int obj) const { return get(kNext, obj); }
	void setNext(int obj, int value) { set(kNext, obj, value); }
	int first(int obj, int slot) const { return hasSlot(obj, slot) ? get(kFirst, obj, 2 * slot) : 0; }
	void setFirst(int obj, int slot, int value) {
		if (hasSlot(obj, slot))
			set(kFirst, obj, value, 2 * slot);
	}
	int32 size(int obj) const { return get(kSize, obj); }
	void setSize(int obj, int32 value) { set(kSize, obj, value); }
	int32 capacity(int obj, int slot) const { return get(kCapacity, obj, capacityOffset(obj, slot)); }
	void setCapacity(int obj, int slot, int32 value) { set(kCapacity, obj, value, capacityOffset(obj, slot)); }
	int32 points(int obj) const { return get(kPoints, obj); }                // for the first visit, or for taking it
	void setPoints(int obj, int32 value) { set(kPoints, obj, value); }
	int32 icon(int obj) const { return get(kIcon, obj); }                    // picture file << 8 | entry
	void setIcon(int obj, int32 value) { set(kIcon, obj, value); }
	int32 defaultVerb(int obj) const { return get(kDefaultVerb, obj); }
	void setDefaultVerb(int obj, int32 value) { set(kDefaultVerb, obj, value); }
	int32 handler(int obj) const { return get(kHandler, obj); }              // 1-based

	// Attributes
	bool hasAttr(int obj, int attr) const;
	void setAttr(int obj, int attr) { changeAttr(obj, attr, true); }
	void clearAttr(int obj, int attr) { changeAttr(obj, attr, false); }

	// What is where
	/** Takes obj out of where it is and puts it at the start of a list; parent 0 = nowhere. */
	void move(int obj, int parent, int slot = 0);
	bool isIn(int obj, int parent) const { return location(obj) == parent; }
	/** slot < 0 = any */
	bool isIn(int obj, int parent, int slot) const { return (slot < 0 || this->slot(obj) == slot) && location(obj) == parent; }
	/** Is obj in ancestor, directly or not? */
	bool isInside(int obj, int ancestor) const;
	Fit checkFit(int obj, int holder, int slot) const;
	bool contentsVisible(int obj, int slot) const;
	bool contentsReachable(int obj, int slot) const;
	/** Visits obj and everything in it, parents first; with visibleOnly not what is in closed things. */
	void walk(int obj, bool visibleOnly, ObjectVisitor &visitor, int actor = kPlayer) const;

	// The verbs offered for an object: a list in SavedVars::verbMenuPool that ends with 0
	std::vector<int> verbMenu(int obj) const;
	void removeVerb(int obj, int verb);
	/** False if the list has no free place left. */
	bool addVerb(int obj, int verb);
	void clearVerbs(int obj);

private:
	enum Field { kName, kShortName, kLocation, kSlot, kNext, kFirst, kSize, kCapacity, kPoints, kIcon, kDefaultVerb, kVerbMenu, kHandler, kFieldCount };

	int fieldOffset(Field field, int obj, int more) const;
	int32 get(Field field, int obj, int more = 0) const;
	void set(Field field, int obj, int32 value, int more = 0);
	bool hasSlot(int obj, int slot) const { return valid(obj) && slot >= 0 && slot < Tables::kSlotCounts[type(obj) - 1]; }
	int capacityOffset(int obj, int slot) const { return type(obj) == kCharacter ? 4 * slot : 0; }
	bool attrPlace(int obj, int attr, int &offset, byte &mask) const;
	void changeAttr(int obj, int attr, bool on);
	/** Index in the pool; -1 without a list. */
	int menuStart(int obj) const { return get(kVerbMenu, obj) - 1; }
	int32 poolValue(int index) const;

	GameState &_s;
};

} // namespace DGate

#endif
