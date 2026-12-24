# The handler digest

What the game's own code does, extracted from the listing by `scripts/digest_handlers.py` (about 45 seconds):

| File | Content |
|---|---|
| `handler_digest.txt` | per function, by phase and verb: conditions, actions, results |
| `handler_features.tsv` | one line per function: phases, verbs, messages, voice lines, variables and attributes tested and set, functions called |
| `variables.tsv` | 367 variables: who sets them to what, who tests them, whether they are in the savegame, and which functions outside the digest use them |

Covered are the 470 object handlers, the default actions of the verbs, 57 exits, 40 timed events, the computed names and room music, and 50 other
functions of the game layer that these call and that print text or change variables.

## How to read it

    == objh_004    ; object handler, called with the phase; 5:digger
    phase 06
      verb 4:Open, 5:Close
        if byte_93DDD == 0:
          wprintf(msg(12:174))
          -> 1
        else:
          -> 0

- Phases and what a result other than 0 means are described in `object_model.md`. Only phases and verbs for which something happens are listed. In phase
  04 the object is the indirect object, in 06 the direct one.
- `->` is the result. `msg(12:174)` is entry 174 of block 12 in `DGATESTR.DAT`, `speak(N)` a voice line, `pic(F:E)` entry E of picture file F.
- Objects and verbs are shown as `id:name`, attributes as `attrN`.
- A result used later is written out where it is used: `wprintf(msg(12:9), print_obj(1, current_dobj))`. A line that starts with `->` or is a condition
  doesn't call the function a second time if the same call stands directly before it.
- `old X` is the value X had before the last change.
- `&name` is an address, `?` something the evaluation couldn't follow, `loop` the repetition of a loop.
- Both ways of a condition are written out until they do the same again, so long functions repeat themselves (`objh_359`).
- `(too many paths ...)`: only the list of actions, unordered. This applies to 12 of the 50 other functions, the big puzzle and conversation screens, and to no
  handler.

## How it is made, and how far to trust it

`asm_eval.py` runs each function with every phase and verb known and everything else unknown, and follows both ways of a condition it can't decide.

- **Complete**: 99.9% of the instructions are reached, and all that print a message. The rest are 48 instructions, mostly for "verb 0" and similar.
- **Correct**: `verify_digest.py` runs the handlers, verb defaults, exits and events in a CPU emulator with random values for the variables and attributes they test,
  and compares calls, arguments, variables written and results with the digest. 36,734 cases agree, none differ, 68 couldn't be compared.
- **Not checked by this**: functions that are called are only noted, not run, so an effect of a called function on a later condition isn't covered. Neither are the
  computed names, the room music and the 50 other functions. The names of functions are as reliable as they are in the database.
- `variables_tested` includes values that are only copied. Variables reached through an index are missing from `variables.tsv`.

Run it again after naming things in `manual_symbols.tsv`, and `verify_digest.py` after changing the evaluator.

## First findings

- Object handlers use the phases 04, 06, 08-0B, 0D-0F, 16-19 and 1B (one object, 1B). None uses 01, 02, 03, 05, 07, 1A, 1D or 1E, although the game calls them.
- 202 of the variables are in the savegame; nearly all are single bytes, one per story or puzzle state. All are named, from what the handlers
  do with them, the messages next to them and the conversation lines that set them. `scored_*` are flags for points that are given only once.
- Five saved variables (`saved_unused_*`) aren't used by any code. A few others are only set: `prince_staff_asked`, `prince_staff_reason_asked`,
  `animal_fed_hive_whole`.
- The catacombs (room 482) are a maze of 10 x 10 cells, `maze_map`; bits 1, 2, 4, 8 of a cell are the ways west, east, south and north.
- `playing_as_dog` (0x961CD) is the one tested by most functions, 50. In that part of the game many handlers have a second set of answers.
- `learn_spell` takes the id of the spell's verb; `spells_known` has a byte for each of the 17 spells (31-47).
- `dialog_set_flag(dialogue, item, on)`: conversations keep their state per line; ids from 0x8000 on. See `dialog_digest.md`.
