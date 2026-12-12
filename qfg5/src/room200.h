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
	Room200Market() : _closed(false), _created(false), _bubble(false), _gifts(0) {
		_gfx[0] = _gfx[1] = _gfx[2] = 0;
		_npc[0] = _npc[1] = _npc[2] = _npc[3] = 0;
		_spawned[0] = _spawned[1] = _spawned[2] = _spawned[3] = false;
	}
	void init(Game &game);     /* creates the graphics and applies the initial state */
	void update(Game &game);   /* call every frame: switches the state when the time of day crosses an opening hour */
	/* The room's market NPCs: present only inside opening hours (the originals also test one global flag bit each; those bits are not mapped yet, so `dismiss` stands in for them). */
	void dismiss(Game &game, int index);
	/* The room's shared NPC event handler (0x10006D50) is the "character killed" callback: it sends the NPC command 0x1A (die), sets that NPC's bit in QGGame+0xAC
	   (so it is never spawned again this session) and Says the kill line (killLine). `index` 0..3 = objects 0x24-0x27. The actor is replaced by flying body-part fragments (Game::killActor). */
	struct SayKey {
		int tree, noun, verb, cond;   // message tree id, noun/verb/cond of the QGM key (sequence 1)
	};
	static SayKey killLine(int index);
	void killed(Game &game, int index);   // see above
	static uint32_t killedBit(int index);
	/* The musician's event handler (callback 0x10005CD0). `event` 9 = look, 13 = touch/talk, 14 = verb event with `verb` (the item or action used on her). Says noun 25 with the
	   event's verb and plays her sequences (state 25) through PostCmd1B steps. Verbs 9 and 0x2F (the gifts she thanks with a song) and every verb not handled otherwise (refusal, verb 0x10) are
	   ported; verb 0x61 (the money handling with the hero's inventory and rolls) is not. Returns false if the event is not handled here. */
	bool musicianEvent(Game &game, int event, int verb);
	bool closed() const {
		return _closed;
	}

private:
	void apply(Game &game, bool closed);
	bool _closed, _created;
	bool _bubble;          /* the note bubble above the musician (room +0x11C): created by the first gift */
	int _gifts;            /* gifts so far (QGGame+0x66C) */
	bool _spawned[4];
	int _gfx[3];
	int _npc[4];   /* actor handles for objects 0x24-0x27 */
};

#endif
