# Objects, handlers, verbs and exits

How Death Gate stores its world and gets to the code of an object. Addresses are of the SVGA executable (`Dgate.idb`); the VGA one has
the same tables with the same contents at slightly lower addresses (`symbols_DgateVGA.tsv`).

The tables are extracted by `scripts/dump_tables.py`, which also checks them: every containment list holds exactly the objects that name its
owner as their location, the rooms' exits use up the exit table without gaps, and both executables give the same 487 objects.

| File | Content |
|---|---|
| `objects.tsv` | all objects with their initial state |
| `object_handlers.tsv` | the 470 handlers, their objects, and the text blocks they print from (code in shared function endings is not counted) |
| `verbs.tsv` | verbs and default actions |
| `exits.tsv`, `rooms.tsv` | connections; picture and music of the rooms |
| `timed_events.tsv` | the 40 timed events |
| `save_regions.tsv` | the variables that go into a savegame |
| `manual_symbols.tsv` | names of functions and variables found by reading the code; edit this one |
| `symbols_*.tsv` | everything together, generated; `scripts/apply_symbols.py` puts it into the databases |

A trailing `?` marks a name that isn't confirmed. "(unconfirmed)" below means the same.

## Object records

`object_count` 0x1AD0E = 487. `object_table` 0x1A38B has 5 bytes per object: `{u8 type; u32 record}`. Object ids start at 1.
All fields are reached through accessor functions (0x13740-0x141D2) that switch on the type. Offsets of the fields:

| Field | 1 room | 2 item | 3 container | 4 scenery | 5 character |
|---|---|---|---|---|---|
| record size | 29 | 42 | 48 | 24 | 49 |
| u32 name, 1-based offset in `OBJECT.DAT` | 00 | 00 | 00 | 00 | 00 |
| u32 second name (`object_get_desc`) | 04 | 04 | 04 | 04 | 04 |
| attribute bits | 08 | 08 | 08 | 08 | 08 |
| u16 location | | 0B | 0B | | 0A |
| u8 slot: which of the parent's lists | | 0D | 0D | | 0C |
| u16 next object in the same list | | 0E | 0E | | 0D |
| u16 first child, per slot | 0A | 10 | 10, 12 | 0A | 0F, 11, 13 |
| u32 size | | 12 | 14 | | 15 |
| u32 capacity, per slot | | | 18 | | 19, 1D |
| u32 points for first visit / taking | 0C | 16 | 1C | | |
| u32 icon, picture `file << 8 \| entry` | 14 | 1A | 20 | | 21 |
| u32 default verb | | 1E | 24 | 0C | 25 |
| u32 verb menu, 1-based index in the pool 0x84ADC | | 22 | 28 | 10 | 29 |
| u32 handler, 1-based | 10 | 26 | 2C | 14 | 2D |
| u8 number of exits, u32 first exit (1-based) | 18, 19 | | | | |

`object_type_info` 0x1A30F gives `{lists, record size, u8}` per type. The names of the types are ours. All 196 icons are 48x48 pictures in
`DGATE001.PIC`; those of rooms are for the map. Slot 1 of a character is what it wears; the player's hands are slot 0.

14 objects have a name that is computed (`computed_names` 0x85368, `{u16 object; u32 function}`), called with 10h for the name, 11h for the
second name and 12h/13h when contents are listed.

## Attributes

`attribute_defs` 0x1A31D: 22 x `{u8 bit; u32 type mask}`. Ids are 1-based; the bits are in the record from offset 8. 19 and 20 share their
bits with 9 and 10, but exist only for rooms.

| Id | Meaning | Evidence |
|---|---|---|
| 1 | mass noun: "some", but "it" | `print_obj` |
| 2 | proper name, no article | `print_obj` |
| 3 | plural: "some", "they" | `print_obj` |
| 4 | takes "an" | `print_obj` |
| 5 | can be the target of magic; "Use Magic on" is offered (unconfirmed) | menu code 0x18179 |
| 6 | free for the object's own use, by far the most used one (249 tests) | handlers |
| 7 | has been mentioned to the player | set by `print_obj` and by taking |
| 8 | room visited / object taken before; its points are given | `go_to_room`, Take |
| 9 | "Take" is offered but the object isn't portable yet | menu code; `move_to_player` clears it and sets 13 |
| 10 | animate, can feel hunger | default action of the hunger spell |
| 11 | things can be put on or in it | Put; `object_contents_visible` |
| 12 | gives light | `update_room_light`; only rooms have it at the start |
| 13 | portable | Take |
| 14 | contents visible when closed | `object_contents_visible` |
| 15 | open | Open, Close |
| 16 | can be opened and closed | Open, Close |
| 17 | moves along with the player inside, a vehicle (unconfirmed) | `go_to_room`; no object has it at the start |
| 18 | container ("in" instead of "on") | Put, Look at |
| 19 | rooms: a landing the ship can go to (unconfirmed) | set and cleared on the landings by 0x5058A |
| 20 | rooms: can't be opened, "isn't closed" | Open |
| 21 | female | `print_obj` |
| 22 | can be talked to | default verb "Talk to" in the menu code; Close refuses |

## Verbs

`verb_table` 0x179A9, 84 x 13 bytes: `{char *name; char *preposition; u8 objects; u32 id}`. `verb_defaults` 0x17DED, 86 x `{u32 verb; function}`.
Each spell is a verb of its own (31-46). The menu of an object is its default verb, its list in the pool, and verbs the menu code 0x18179 adds from
the attributes. The lists change during the game (`verb_menu_add`, `verb_menu_remove`) and are part of the savegame.

## Running a command

`process_command` takes the player's input and calls `run_command(verb, direct object, indirect object)`, as handlers do too. Each step gets
the chance to handle the command by returning non-zero:

| Step | Called | Phase |
|---|---|---|
| 1 | current room; `player_obj` if it isn't the actor; what the actor is in, if not the room | 1 |
| 2 | the actor | 2 |
| 3 | `run_verb_prehandler`, for a few verbs | |
| 4 | what the indirect object is in, then the indirect object | 3, 4 |
| 5 | what the direct object is in, then the direct object | 5, 6 |
| 6 | the default action of the verb | |

This is the order of Xanth and Shannara. Afterwards `process_command` calls the player and the room with phase 7 and lets time pass.

`call_object_handler(object, phase)` goes through `object_handlers` 0x853BC, 470 functions. The verb and the objects are in `current_verb`,
`current_dobj` and `current_iobj`. The other phases, given to the current room unless noted:

| Phase | When |
|---|---|
| 08 | Look |
| 09, 0A | room text on entering: first visit, later visits |
| 0B, 0C | the same with 0x8415A set to 2 or 0 instead of 1, a setting not looked at yet |
| 0D, 0E | entered the room: before and after the text |
| 0F | about to leave the room; non-zero cancels |
| 16 | the room picture is being drawn |
| 17 | the view has been redrawn |
| 18 | the view goes away: full-screen scene, puzzle or loading |
| 19 | the view is back: game started or restored |
| 1A | to `follower_obj`, has followed the player into the room |
| 1B | a turn passes |
| 1D, 1E | to the first and second object while a menu is built: is this command offered? |

No object handler reacts to 01, 02, 03, 05, 07, 1A, 1D or 1E. What the handlers do is in `handler_digest.txt`, see `handler_digest.md`.

## Exits

`exit_table` 0x1AD12, 172 x `{u8 direction; u8 kind; u32 value}`. Directions: 1 north and on clockwise to 8 northwest, 9 up, 10 down.

| Kind | Count | Value |
|---|---|---|
| 1 | 103 | room |
| 3 | 1 | message |
| 4 | 68 | function in `exit_handlers` 0x85280 (57), returns the room, or 0 to stay |

Exit functions are called with mode 0Fh when the player goes there, and with mode 1 by the map, which only wants to know the room.

## Rooms

- `room_pics` 0x16FFC, 84 x `{u16 room; u32 picture}`; `get_room_pic_id` replaces some depending on the state of the game.
- `room_music` 0x84800, 83 x `{u16 room; s16 tune; u32 argument}`. With a negative tune the argument is a function that chooses it.

## Timed events

`event_set(id, turns)` queues one of the 40 functions in `timed_events` 0x846E0. `events` 0x9BF98 holds up to 16 `{u8 id; s16 turns left}`.

## Savegame

`serialize_state?` 0x1C2F0 writes a 0x20 byte header, all object records (18,096 bytes), the 221 regions of `save_regions` 0x16910
(5,080 bytes), and the event count and queue.

## Reading the listing

Watcom loads a signed word by reading the dword that ends with it and shifting. So

    mov eax, dword ptr word_84154
    sar eax, 10h

is `current_room` at 0x84156, and `dword ptr current_iobj` followed by the shift is `current_dobj`, the word after it.

## Conversations

`play_scene?(id, picture)` runs a conversation. Ids below 0x8000 are pieces of text, those from 0x8000 on are menus of lines to choose from.
What each line does, and when it is offered, is tabulated in `dialog_digest.txt`; `dialog_digest.md` says how a conversation runs. SVGA addresses:

| Table | Entries | Content |
|---|---|---|
| 0x8C6AF `dialog_texts` | 1,147 x 8 | piece of text: u32 string id, u32 next piece or menu |
| 0x90DA2 `dialog_menus` | 160 x 9 | menu: u8 number of lines, u32 first line, u32 number of its function, 0 = none |
| 0x8EE22 `dialog_lines` | 919 x 8 | line to choose: u32 string id, u32 next |
| 0x90ADE `dialog_functions` | 136 x 4 | functions of the menus (`dlgfn_NNN`, counted from 1), called with (menu id, line); they set variables and switch lines on and off |
| 0x8A1E4 `dialog_strings` | 2,017 x 4 | string id to message id, or to a text in the program |
| 0x8C16C `dialog_text_functions` | 49 x 4 | for string ids from 0x8000 on: functions that return the message id (`dlgtext_NN`, counted from 0) |
| 0x91719 `dialog_line_voices` | 919 x 6 | u16 menu, u16 line, u16 voice line; not in the order of the menus |

What is still available is in the savegame: `dialog_node_flags`, `dialog_menu_flags` and `dialog_item_flags`, a byte per entry, changed with
`dialog_set_flag(menu, line, on)`.
