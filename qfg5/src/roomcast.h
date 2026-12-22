/*
 * The characters a room places when it is entered for the first time (tables read from the room DLLs by tools/room_cast.py).
 */
#ifndef QFG5_ROOMCAST_H
#define QFG5_ROOMCAST_H

#include <stdint.h>
#include <vector>

/// The key of a message line; tree 0 = none.
struct RoomLine {
	int tree, noun, verb, cond;
};

/// One entry of a conversation menu; its label is the text of line (menu tree, noun, verb, cond).
struct RoomChoice {
	int noun, verb, cond;
	RoomLine say;   ///< what is said when it is picked
	int next;       ///< the menu that follows (qgRoomMenu), -1 none
};

/// A conversation menu (tables read by tools/room_menus.py): `count` choices from `first` of the choice table.
struct RoomMenu {
	int tree, first, count;
};

struct RoomCharacter {
	int room;     ///< DLL number (qgRoomDllNumber)
	int model;    ///< character id = model number; its animations are model * 100 + n
	int entry;    ///< entry point of the region data: position and facing
	int noun;     ///< noun of the name in message tree 199, 0 if the room gives none
	int posture;  ///< block of the resting sequence (net message 6)
	int state;    ///< sequence the room starts (PostCmd1B), -1 none
	int block;    ///< its block
	uint32_t wait, active;   ///< fidget timer (net message 7), 0 none
	RoomLine look, talk;     ///< what a click says first
	int menu;                ///< the menu talking opens (qgRoomMenu), -1 none
};

std::vector<const RoomCharacter *> qgRoomCast(int room);
/// Menu `index`, NULL if there is none; its choices are qgRoomChoice(menu->first .. first + count - 1).
const RoomMenu *qgRoomMenu(int index);
const RoomChoice &qgRoomChoice(int index);

#endif
