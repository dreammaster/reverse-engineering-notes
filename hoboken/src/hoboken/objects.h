/* The object model: rooms, items, weapons, scenery, characters, heroes, enemies and fixtures, and how they contain each other.
 *
 * The records (in a GameState) have a size and fields that depend on the type; see reversing/analysis/tables.md. A parent holds one singly linked list of children
 * per slot, and a child records its parent, the slot and the next child. Accessors follow the original's: a field the type does not have reads as 0 and is not set.
 */
#ifndef HOBOKEN_OBJECTS_H
#define HOBOKEN_OBJECTS_H

#include "hoboken/gamestate.h"

namespace Hoboken {

enum ObjectType {
	kNoObject = 0,
	kRoom = 1,
	kItem = 2,
	kWeapon = 3,
	kScenery = 4,
	kCharacter = 5,
	kHero = 6,
	kEnemy = 7,
	kFixture = 8
};

class ObjectModel {
public:
	explicit ObjectModel(GameState &state) : _state(state) {}

	int count() const;
	bool valid(int id) const { return id > 0 && id <= count(); }
	ObjectType type(int id) const;

	int location(int id) const;
	void setLocation(int id, int parent);
	int slot(int id) const;
	void setSlot(int id, int slot);
	int nextSibling(int id) const;
	void setNextSibling(int id, int next);
	int listCount(int id) const;
	int listHead(int parent, int slot) const;
	void setListHead(int parent, int slot, int head);
	/** Takes an object out of its list and puts it first in a list of the new parent (0 = nowhere). */
	void move(int id, int newParent, int newSlot);

	bool hasAttribute(int id, int attribute) const;
	void setAttribute(int id, int attribute);
	void clearAttribute(int id, int attribute);

	/** Rooms always answer 0x12. */
	int defaultVerb(int id) const;
	void setDefaultVerb(int id, int verb);
	int handlerIndex(int id) const;
	/** 1-based offsets into the name pool of OBJECT.DAT. */
	int nameOffset(int id) const { return word(id, 0); }
	int altNameOffset(int id) const { return word(id, 2); }

private:
	int word(int id, int offset) const;
	void setWord(int id, int offset, int value);
	/** The byte of an attribute and its mask, or nullptr if the object does not have it. */
	byte *attributeByte(int id, int attribute, byte &mask) const;

	GameState &_state;
};

} // namespace Hoboken

#endif
