/*
 * Room200 (the Shapeir market square, panorama 2000): the stall that is closed outside opening hours, ported from Room200.dll (see docs/formats.md).
 * Closed state = time of day before 06:30 or from 18:00; entering it closes the stall's walk regions and shows the closed-stall graphics (200097-200099);
 * leaving it reopens the regions 0x50/0x51 and hides the graphics.
 */
#ifndef QFG5_ROOM200_H
#define QFG5_ROOM200_H

#include "game.h"

class Room200Market {
public:
	Room200Market() : _closed(false), _created(false) {
		_gfx[0] = _gfx[1] = _gfx[2] = 0;
		_npc[0] = _npc[1] = _npc[2] = _npc[3] = 0;
		_spawned[0] = _spawned[1] = _spawned[2] = _spawned[3] = false;
	}
	void init(Game &game);     /* creates the graphics and applies the initial state */
	void update(Game &game);   /* call every frame: switches the state when the time of day crosses an opening hour */
	/* The room's market NPCs: present only inside opening hours (the originals also test one global flag bit each; those bits are not mapped yet, so `dismiss` stands in for them). */
	void dismiss(Game &game, int index);
	/* The room's shared NPC event handler (0x10006D50): the first time the player deals with NPC `index` (0..3 = objects 0x24-0x27) it sets that NPC's bit in QGGame+0xAC,
	   so the NPC is not spawned again on later visits; the NPC stays for the current visit. */
	void met(Game &game, int index);
	static uint32_t metBit(int index);
	bool closed() const {
		return _closed;
	}

private:
	void apply(Game &game, bool closed);
	bool _closed, _created;
	bool _spawned[4];
	int _gfx[3];
	int _npc[4];   /* actor handles for objects 0x24-0x27 */
};

#endif
