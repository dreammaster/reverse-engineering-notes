/* The object world every handler works on: the containment tree (location / slot / next sibling / child-list heads) and the attribute bits of the objects.
 * Port of the engine's own helpers (object_get_location ... object_move, object_has_attr); ids are 1-based, 0 = none. */
#ifndef SHANNARA_WORLD_H
#define SHANNARA_WORLD_H

#include "shannara/gamestate.h"

namespace Shannara {

class World {
public:
	explicit World(GameState &state) : _s(state) {}

	GameState &state() { return _s; }
	int objectCount() const { return (int)_s.objects.size(); }
	bool valid(int obj) const { return obj > 0 && obj <= objectCount(); }
	const ObjectRecord &object(int obj) const { return _s.objects[obj - 1]; }
	int type(int obj) const { return valid(obj) ? _s.objects[obj - 1].type : 0; }

	// accessors return 0 / do nothing for the types that lack the field
	int location(int obj) const;
	void setLocation(int obj, int loc);
	int slot(int obj) const;
	void setSlot(int obj, int slot);
	int nextSibling(int obj) const;
	void setNextSibling(int obj, int next);
	int listHead(int parent, int slot) const;
	void setListHead(int parent, int slot, int child);
	/** True if `ancestor` is anywhere up the location chain of obj. */
	bool isWithin(int obj, int ancestor) const;
	/** Unlinks obj from its parent's child list and pushes it on the head of newParent's list `slot` (newParent 0 only unlinks). */
	void move(int obj, int newParent, int slot);

	bool hasAttr(int obj, int attr) const;
	/** The verb a click on the object runs (object_get_default_verb?): a byte of the record at an offset that depends on the type; 0 for rooms and bad ids. */
	int defaultVerb(int obj) const;
	/** The score value still to be earned by the object (object_get_points? / object_set_points?): a dword of rooms, items and containers. */
	int points(int obj) const;
	void setPoints(int obj, int points);
	void setDefaultVerb(int obj, int verb);
	void setAttr(int obj, int attr);
	void clearAttr(int obj, int attr);

private:
	byte *attrByte(int obj, int attr, int &bit) const;

	GameState &_s;
};

} // namespace Shannara

#endif
