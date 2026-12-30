# The world and its pictures

## What a new game builds

`QGWorldMgr_BuildWorld` (0x4D8830) is one long function, run when a new game starts (and before an import). It fills the world manager, which
keeps one list of objects for each room number, with:

* 163 pictures (`QG2DObject`),
* 72 characters, named from message trees, and 19 items lying in rooms,
* 41 objects holding a number (see below),
* the stock of the other owners: `AddItem(id, count, owner)` with owners 2 to 10, apart from what the hero carries (owner 0).

Saves hold the whole world. A room finds an object with `WorldLookup(room, id)` (QGGame slot +0).

`tools/worlddata.py` runs the function under the unicorn emulator with its constructors replaced by recorders and writes `src/world_data.inc`:
the pictures, the characters, the items lying in rooms, the numbers and the stock. One item of the stock depends on a word of the player object (18AF1 or 18AFB, owner 2); the table has the first.

## Characters

72 characters belong to the world: townsfolk, spectators, invaders, the creatures of the sea floor. Each has an id, a model, the number of the
entry point it stands at (`QGCharacter` slot +0x34 of its second vtable stores it where a position goes, and the position is taken from the
navigation data when the room is entered) and a name from a message tree. A room never makes these; it looks them up and gives them their lines.

The port makes them on entering the room, before the room's code runs. One that is killed stays dead (saved from state version 10 on), and a
creature's body lies where it fell until it is searched (version 14; [combat.md](combat.md), "Bodies after leaving"). That is the port's reading
of a persistent world; it has not been checked against the running original.

## Items lying in rooms

`QGWorldMgr_NewActor` (0x4D8040) puts an item down: room, id, item id, entry point, count. The builder makes 19: a magic helm, an amphora, a
black lotus, a feather, piles of drachmas and some more. The model of an item has its number less 0x18A24 (HDNW.SPK types 13 and 12), and it
rests on the last frame of its animation. Ids may repeat: the ten piles of drachmas in one chest share one.

A click on one reaches the room's `OnEvent` with no noun; the message carries the object's id at +0x18, and the hand is event 5. The room's script
does the walking, stooping and talking and ends by removing the object (script step 0x44). Removing is what gives the item away: the original's
server passes message 0x0B to the clients, and the one that asked adds the item, with its count, to its pack. No room adds it itself.

Script step 0x43 puts an item down at an entry point of the current room. The port keeps what has been put down, and what of the world's own
objects is gone, in its saved games (state version 11). A room that destroys an object (slot +0x0) takes it away without giving it to anyone.

## Numbers

The builder also makes 41 objects (type 5, vtable 0x510E80) that are only a number, at +0x1C: counters and choices a room wants to remember.
Rooms find them by id (`FindObject`, mostly), read the field, and write it either directly or through slot +0x34, which sends the change to the
server. The port makes them with their first values on a new game, keeps them while rooms come and go, and saves them (state version 12).

## Pictures

A picture is a sprite of one view of a room: a door, a shutter, a portcullis, a fallen thing. It has an id, a graphic number, a mask of the views
it stands in, a frame and a heading. The graphic of view `v` is CDN.SPK type 2 resource `room * 1000 + v * 100 + graphic`; its sub-frames are
the picture's states.

It stands on one sub-frame until a room moves it:

| call | command | effect |
|---|---|---|
| slot +0x3C (frame) | 0 | be on the frame |
| slot +0x38 (frame, sound, delay) | 1 | play up or down to the frame, and play the sound after the delay |

Frame -1 is the last sub-frame, 0x7FFF hides the picture. Script step 0x27 posts the same commands (the second when it has a sound) and waits for
the picture to arrive.

Rooms get a picture either way: `WorldLookup(room, id)` and `FindObject(id)`.

The port keeps the frames that differ from the world's first ones (saved from state version 9 on) and the moves under way (`src/roompictures.cpp`).

## Script steps of this group

| type | what it does |
|---|---|
| 0x0C, 0x13 | set a character's attitude: the kind it is decided by (docs/combat.md) |
| 0x1B, 0x1C | take a character's model (+0x20) out of the scene, and put it back |
| 0x25 | show a graphic, playing it once forward (flags 0x21) or backward (0x28), and wait |
| 0x27 | move a picture and wait |
| 0x34 | start another script and wait for it to end |
| 0x39 | wait until the integer at an address compares with a value (==, !=, >, >=, <, <=) |
| 0x43 | put an item down at an entry point |
| 0x44 | remove an object from the world; an item goes to the hero |
| 0x5D | set word +0x84 of the conversation window |

Step 0x10 posts command 0x1C, *stand*: a walk or looping animation under way is over, and the character rests (`Game::standActor`).

Step 0x05 walks a character up to another, the hero if none is named (command 0x101, which follows its target; the port walks once, to where
the target then is, and stops with the two bodies touching).

Step 0x11 posts a command to a character: the one in +0x70 if that is 0x100 or more, with six words of data, else the one in +0x58 with +0x50 its
datum. Scripts make it through slots +0x9C (a command alone), +0xA0 (command and data) and +0xA4 (command and datum; for the commands that walk
to a position, those with bit 1 in the table at 0x508340 - 0x104, 0x108, 0x109 and 0x117 - the datum is an entry point). Commands below 0x1F go
to `QGAnimCtl_Execute`, and have a sequence of their own in the table at 0x556D80:

| command | what it does |
|---|---|
| 1, 2, 0x12, 0x16 | play sequence 1, 2, 22 (fall dead), 12 |
| 3, 4 | stop turning; turn at datum / 10000 radians a ms (room 390 spins the hero's view) |
| 0x1B | play the sequence in the datum's low word, the block in its high (what step 0x00 posts) |
| 0x1C | stand |

Step 0x22 fades a character's model out of view (+0x58 set, `QGModel` slot +0x44: from the see-throughness given up to 1) or into it (slot
+0x48: from 1 down to it), over +0x50 ms; scripts make it through slots +0x1A0 and +0x19C, the see-throughness a double in +0x68.

Left out, having nothing to show: 0x09 (+0x70 of the character, the region it walks in, set to -1; or with -2 found again by slot +0xDC), 0x0D (the
animation's priority, +0x280), 0x3C (the original does nothing either: the step only takes its time), and of the commands of 0x11 the loading
ahead of an animation (0x18, 0x19) or a sound (0x30), the model's slot +0x28 (0x1D, 0x1E), particles (0x23, which no room posts by a constant)
and the waits of the walk commands (0x11D and others).
