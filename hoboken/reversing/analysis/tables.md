# The game's tables

All addresses are linear, as in `slh.idb`. The dumpers in `reversing/scripts` read `slh_decoded.exe` directly and write the TSV files
named below; `dump_objects.py` needs `game/OBJECT.DAT` for the names.

## Objects (`objects.tsv`)

744 objects (count word at 0x9E666). The object table has 6 bytes per id at `seg + 0xEE`: `{u8 type, u8, far ptr record}`; the segment
is in the variable at 0xA5CC6. A second table (0xA5CCA, 3 bytes per type) gives the number of child lists and the record size.

| Type | Kind | Count | Record size | Child lists |
|---|---|---|---|---|
| 1 | room | 141 | 16 | 1 |
| 2 | item | 244 | 28 | 2 |
| 3 | weapon | 137 | 14 | 0 |
| 4 | room scenery (doors, signs) | 41 | 12 | 0 |
| 5 | character | 31 | 24 | 3 |
| 6 | hero (party member) | 14 | 54 | 3 |
| 7 | enemy | 41 | 44 | 0 |
| 8 | fixture | 95 | 18 | 0 |

The kind names are mine, from what each type holds.

### Record fields

Found by running each accessor on a record of each type (`probe_accessors.py`, result in `accessors.tsv`). Offsets, `-` = no such field.

| Field | room | item | weapon | scenery | char | hero | enemy | fixture |
|---|---|---|---|---|---|---|---|---|
| name, alternative name (offsets into OBJECT.DAT) | 0, 2 | 0, 2 | 0, 2 | 0, 2 | 0, 2 | 0, 2 | 0, 2 | 0, 2 |
| attribute bits | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4 |
| location (parent object) | - | 8 | 6 | - | 6 | 8 | - | 6 |
| which list of the parent (byte) | - | 10 | 8 | - | 8 | 10 | - | 8 |
| next in that list | - | 12 | 10 | - | 10 | 12 | - | 10 |
| first of child list(s) | 6 | 14, 16 | - | - | 12, 14, 16 | 14, 16, 18 | - | - |
| default verb | always 0x12 | 22 | - | 6 | 18 | - | - | 12 |
| handler index | 10 | 26 | - | 10 | 22 | 52 | 42 | 16 |
| exit count (byte), first exit | 12, 14 | - | - | - | - | - | - | - |

The remaining fields (mostly the combat statistics of heroes and enemies) have accessors listed in `accessors.tsv`, but their meaning is
not known yet. `dump_objects.py` checks that the child lists and the location fields agree: they do for every object.

Names of 26 objects are chosen at run time by a function (table used by 0x14DB4) that overrides the record.

## Attributes (`attributes.tsv`)

55 attributes. The descriptors are at `seg(0xA5CC8) + 0x14`, 4 bytes per id: `{u8 bit, u8 0, u16 type mask}`, type N being mask bit
N-1. The bit is counted from record offset 4. Their meanings are not known yet.

## Object handlers (`handlers.tsv`)

495 far pointers to overlay call stubs (table segment in 0xA5D1E, indices from 1). Every index belongs to at least one object; 563
objects have one. `call_object_handler(object, phase)` returns non-zero when it has dealt with the command. The functions are named
`objh_NNN`.

`run_command(verb, direct, indirect)` asks in this order and stops at the first non-zero answer, as in Xanth:
current room (phase 1), the object in 0xA0618 if it is not the actor (1), the actor's location if that is not the current room (1),
the actor (2), a check of three special verbs, the indirect object's location (3) and itself (4), the direct object's location (5) and
itself (6), then the verb's default handler.

## Verbs (`verbs.tsv`, `verb_handlers.tsv`)

- 77 verb words at 0x3DE40, 8 bytes each: `{word, second word, number of objects, verb id}` ("Put" ... "on" takes 2).
- 83 default handlers from 0x3E0A8, 6 bytes each: `{verb id, far pointer}`. The ids without a word are internal. Functions are named
  `verb_<word>`, or keep a matcher name.

## Exits (`exits.tsv`, `exit_functions.tsv`)

254 exits in 138 rooms. An exit is `{u8 direction, u8 kind, u16 arg}`; exit `i` of the game is at `seg(exit table) + 0x1744 + 4*(i-1)`.
Directions are Xanth's: 1 north clockwise to 8 northwest, 9 up, 10 down (all 118 two-way exits lead back the opposite way).

- kind 1 (127 exits): `arg` is the target room.
- kind 4 (127 exits): exit function `arg` decides. 84 far pointers at 0x3700C, named `exit_fn_NN`. It returns the target room, 0 when it
  has dealt with the move itself, or a value above the object count for "You can't go that way". It is also asked with phase values
  other than 0xF (0x52FAE passes the caller's through) to find out where the exit leads.

No exit uses Xanth's door kind (2), and the movement routine (0x52FAE) refuses it.

## Checks against the name matcher

The tables show that the matcher's guesses from Xanth can be wrong: thirteen object handlers had been named `event_fn_NN` or `cmdClose`
(overwritten by `apply_tables.py`), and `object_set_default_verb?` was really "get next sibling" (`names_manual.tsv`). Treat the other
`?` names with the same caution.
