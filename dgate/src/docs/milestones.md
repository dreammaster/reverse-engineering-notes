# Milestones

The list with the conditions for "done" is in `../../docs/engine_plan.md`. This file says what has been done and how it was checked.

| # | | |
|---|---|---|
| 0 | Set up: project, file readers, original under control in DOSBox | **done** 2026-12-25 |
| 1 | State and tables | **done** 2026-12-25 |
| 2 | Rules without a screen | **done** 2026-12-25 |
| 3 | Conversations without a screen | **done** 2026-12-25 |
| 4 | Main screen | **done** 2026-12-30 |
| 5 | Conversations and dialogs on screen | **done** 2026-12-30 |
| 6 | Special screens | **done** 2026-12-30 |
| 7 | Videos, sound, music, voices | **done** 2026-12-30 |
| 8 | The whole game | **done** 2027-01-02 |
| 9 | VGA version | **done** 2027-01-02 |

## 0: Set up

- `test_formats` reads every file of both versions: text, names, fonts, regions, all 6,256 pictures, 153 tunes, the voice file's directory and a sample of its sounds,
  21 + 14 FLIC animations, and the chunks of the 19 SVGA videos. The frames of the latter aren't decoded, that is milestone 7.
- `test_references` ties the tables to the files: all 84 room pictures have the size of the picture window, all 196 icons exist, a region file has one entry per picture
  plus one for the end, and all 5,529 messages and 1,218 voice lines that handlers and conversations name exist. 7 of the 953 regions have an id that is no object
  (not looked into).
- All 5,450 messages are the same as from the Python reader that made the tables.
- **The original runs from scripts in DOSBox**, both versions (`../../oracle/README.md`). Two runs of the same script gave the same seven screenshots and, but for 34 bytes
  of DOS's own data, the same 16 MB of memory.
- The picture of room 472 as we decode it is the one the original shows: apart from the pictures drawn over it (Xar, the seal, a lamp), the pointer and single pixels in colours
  that belong to the interface, all pixels have the same colour. It lies at 102, 9 on the screen.
- `RESTART.DAT`, which the original writes when it starts, is a savegame of the predicted size, 23,260 bytes. The 32 bytes of its header are zero.

Good to know for the next ones:

- The voice file holds 2,584 sounds (the last offset is the end of the file), 179 of them empty, close to five hours in all.
- `LEGEND.INI` is looked for in the current folder, then in `C:\DGATE`. The game wants to be started from the folder with its data (`object.dat` has no path).
- The VGA version has a few pictures in SVGA size (`DGATE066.PIC`, the same file in both, and `DGATE077.PIC` entry 44).

## 1: State and tables

The game state, the objects, their names in sentences, random numbers and savegames.

- **Against the original's functions** (`tests/compare_state.py`): the same random commands go to the engine and to the program in the CPU emulator, and every result has to be the same;
  after each series also the whole state, as the original writes it for undo. 300 series with 143,319 commands: no difference. Covered: all fields and attributes, moving, "is it
  inside", "does it fit", visible and reachable contents, the walk through everything an object holds, verb menus, names, `print_obj` in all forms, `wprintf`, `add_score`, random
  numbers, pending events, loading and saving. 70% of the series start from a savegame with random attributes and variables.
- **Savegames of the running game** (`../../oracle`): two savegames and `RESTART.DAT` come back byte for byte, and `RESTART.DAT` is the engine's state at the start. The other way
  round, the engine changed a savegame (objects moved, score, a verb removed, a title) and the original restored it: its variables and objects were the same as in the file.
- Both versions of the program start with the same state, so there is one set of tables. The generator stops if that isn't so. Savegames are interchangeable: the same script gives the same
  files in both, byte for byte.

Good to know:

- The names of 14 objects depend on the state. Their texts are read from `DGATE.EXE`, which has to be version 1.2.0. They have the same addresses in the VGA version.
- Mistakes of the original that the engine repeats, because they could show in a text: verbs that end in -ry and -ly lose both letters ("caries"), a verb that ends in "go", "do", "have" ...
  is printed twice if five letters or more come before that word, and `%8s` pads with a space too many. No text of the game was found that has one of these.
- Not repeated, because the original only prints or reads remains of its memory there: `%-8s`, a format that ends in a percent sign, walking through something that is neither a room nor
  the player (the relation of the first level isn't set), adding a verb to an object without a verb menu.
- The player is always object 1; `actor`, `player_obj` and `player_body?` never change.
- The tables of exits, rooms and verbs come with the code that uses them, in milestone 2.

## 2: Rules without a screen

Commands, rooms, exits, light, time and all functions of objects, exits, timed events and default verbs. What they ask of screen and sound goes through one interface,
`dgate/logic/stage.h`; until there is a screen, a test version writes it down. The special screens are calls to it as well.

650 functions came out of `tools/gen_logic.py`; 31 places with loops and tables, and everything around them (carrying out a command, going to a room, contents, the party), are written by
hand. From now on the files are edited by hand.

**Against the original** (`tests/compare_rules.py`): the same command from the same state in the engine and in the program in the CPU emulator. Compared are the texts, everything asked of
screen and sound with its arguments and in its order, commands posted for later, the result, all objects, saved variables, events and the variables of the rooms. No difference in:

| | Commands |
|---|---|
| every verb with every object, from the start and from two random states | 3 x 42,369 |
| random states, 34 in the last run | 72,184 |
| aimed: for each function, the situations that the conditions in its source ask about, 3 seeds in the last run | 3 x 24,430 |

The aimed series exist because random states alone left a third of the lines untouched, with the mistakes that were in there. Together about 96% of the lines of `dgate/logic` are run
(gcov); some of the rest can't be reached in the original either.

Not compared: the input loop of `process_command` (saving for undo, the pointer, the command line), and what the original doesn't survive, see below.

Good to know:

- The original forgets an argument and crashes when something is put against the closed shutter (object 139). The engine passes it.
- Transferring a rune from the globe (413) to the steering stone (470) sends the command back and forth between the two for ever in the original. The engine stops after 50.
- The direction of the last exit is remembered, and rooms look at it when the player leaves, however that happens.
- The function that takes somebody out of the party copies one place too many, so the fifth place holds a piece of the next variable. It isn't compared.
- `skip_time_once`, `byte_84048`, `byte_8415A` and `byte_846C8` never change in a way that matters; they were left out.
- `start_room?` in the disassembly is what gives light in the room; the engine calls it `lightSource`.

## 3: Conversations without a screen

`logic/conversation.cpp` is the part of `play_scene?` that isn't drawing: which lines are offered, which one is selected at first, the voice, the text, what follows. What is said is
data (`logic/dialogs.cpp`, generated: message numbers, addresses in the program, voices), what the lines do is in `logic/menus.cpp`, 136 short functions, generated once and edited by hand
since. Of the 49 functions that choose a text, 37 always choose the same and became data; the other 12 are `chooseText`.

**Against the original** (`compare_rules.py ... talk`): `play_scene?` itself runs in the emulator, with keys pressed for the player. Its functions for drawing do nothing. Compared are the
lines offered, the line selected at first, the texts, the voices, waiting for a key, everything else as in milestone 2. A run has about 5,300 conversations of at most 25 choices:

- each of the 919 lines at least three times: alone in its menu, and in situations that its function asks about
- from each of the 1,147 texts
- 48 series of 25 from the start of the game, as they are started by the rules, without going back in between

Seeds 0 to 3: no difference. All lines of the three files are run, except checks for numbers out of range. Commands of the rules that start a conversation go through it as well now; the
comparisons of milestone 2 still show no difference.

Not compared: how the picture moves while somebody speaks or the game waits, and choosing with the mouse. Both come with the screen (milestone 5).

Good to know:

- Only 16 lines fit into the original's list. The menus 0x8049 (24 lines) and 0x806D (20) could go beyond it, but only did with switches set at random; the engine has no limit.
- If no line of a menu is left, the original takes one that isn't there. The engine ends the conversation. In the series this happened in 0x8088 and 0x809C, and only
  because their conversations were started again; the game starts them once.
- After a choice, the line after it is selected if the same menu comes back.
- `rand_` also decides how the picture moves, depending on the time. So random numbers can't be the same as in the original once there is a screen, unless the script presses keys at
  the same time.

## 4: Main screen

`play` (scripted, without a window, with a clock of its own) and `dgate_win` (Windows) run the same `Game`. Everything drawn goes through `Screen`, everything from outside through `Host`.
Positions, fonts and picture numbers are in `layout.cpp`; which pictures lie over a room, and when, is in `logic/overlays.cpp`, generated by `tools/gen_overlays.py` and edited since.

**Against the original** (`oracle/rooms.py`): both programs load the same savegame, get the same mouse and keys, and their screenshots are compared pixel by pixel. No difference in:

- all 85 rooms, as at the start of the game and three times with half of the attributes, places and flags that the pictures depend on set at random
- the map, in all rooms, with every room visited
- the names at 24 places of each picture (2,040 screenshots)
- the inventory with 5 to 40 things and one or two people: drawing, scrolling, pointing, clicking
- ten random clicks in each room, left and right, on verbs, things and places, alone (85 rooms) and in a party of three (29 rooms), as far as they stay on this screen. In 13 and 5
  rooms they open the magic screen (milestone 6), in two of the 85 a conversation, in one the end of the game (milestone 5)

The ctest test `screens` repeats 14 of these rooms and compares with checksums.

Not compared: animations (they depend on the time and on random numbers; these runs have them switched off), fades between rooms, parties of four or five. Of the keys only F3 was
compared. The keys for version, date and free memory do nothing yet.

Good to know:

- Without a thing under the pointer the verb of the last line stays lit; a picture without any areas is no thing, so there a click does nothing.
- A click that ends a long text does nothing else. A key does what it always does.
- The right button chooses a verb from the list for itself, and from then on uses it at once.
- Pictures of rooms are stored 200 lines high and stretched by 12/5.

## 5: Conversations and dialogs

`talkscreen.cpp`: the person, what they say, the player's lines, pictures that move while nobody speaks. `dialogs.cpp`: boxes with buttons, options, sound, score, help, the tutorial, undo,
the end of the game. `savescreen.cpp`: the list of savegames. A restart, restore or undo is only noted as a request; `Game::run` does it when all loops have ended.

**Against the original**, pixel by pixel:

- `rooms.py --talk`: all 113 conversations with a person that the rules start, each for ten clicks. No difference, except three that go on to
  the magic screen (milestone 6) and 567, see below
- `rooms.py --menus`: the 14 lines of `oracle/menus.txt`: main menu, sound options, quit, score, help pages, saving, overwriting, deleting, a list of 19 savegames with arrows, slider and
  keys, restoring, undo, restart, undo of a restart, and the box at the end of the game with each of its choices
- "Restore?" at the start, with a savegame there
- `exchange.py`: savegames made by the engine after some turns in six rooms; the original restores and saves them, the engine restores that. The same bytes each time, but for the title
- the ten random clicks in 85 rooms of milestone 4 again: besides those with the magic screen only 198 and 339 differ, where somebody
  moves by chance during a conversation

The ctest test `screens` now has the menus and six conversations too.

Not compared: how people move while they wait (time and random numbers), the sound options with a sound card, and the tutorial, which was only looked at in the engine: it runs to its end,
but its part about magic needs the magic screen.

Different on purpose: Cancel never saves (in the original it does when a title was typed), and undo stays possible after saving. When
lines are longer than a row and the mouse jumps up by more than a line, the original leaves the old line selected, and a click takes that one; conversation 567 shows it.

## 6: Special screens

Each is a class in `src/dgate/screens`, on top of `SpecialScreen`, with a `Screen` of 320 x 200 of its own; the map uses the main one.

| Screen | File | Compared with |
| --- | --- | --- |
| Magic: runes that fly, the list of spells, identify, undo, reset, help, casting; the animation of each spell | `magic.cpp` | `magic.txt` |
| Books and papers: turning pages, pictures, index, the film in the covers | `book.cpp`, `legend/textwindow.cpp` | `books.txt` |
| The clock; the pipe to be put together; the board in the cave; the focus | `clock.cpp`, `pipe.cpp`, `board.cpp`, `focus.cpp` | `puzzles.txt`, `places.txt` |
| The valve (in the room's picture) | `roomview.cpp` | `puzzles.txt` |
| The map with the places to land, all flights between them, and what is found on it | `landing.cpp` | `places.txt` |
| The ship leaves for another realm: a picture and a film | `flight.cpp` | `places.txt` |

**Against the original**: `rooms.py --menus FILE` with these files of `oracle`. The puzzles are solved in both, and undone, reset, left and helped with.
No difference in 5 scripts for magic, 10 for books, 11 for puzzles and 16 for the map and the ship, but for the picture before the ship's film
(taken for another frame of the film at first; its first 16 colors were wrong, corrected in milestone 7). Once more, also without differences:
the 14 dialogs, savegames exchanged with the original, and random clicks in ten rooms with special screens. All but the oldest are in the ctest test `screens`, too.

Not compared: which frame of a film or an animation is shown at a given moment, and the arrival in a new realm, which comes after a video (milestone 7).

Found by this:

- After Rune Transfer the player has to choose a second object. The engine ran the unfinished command at once.
- Fixing with tools had its two objects the wrong way round in the pipe puzzle.
- FLI files have colors of 0-63 in chunks of type 11 and 0-255 in type 4, not the other way round.
- The pointer moves in steps of a small screen's pixels, and stays where that leaves it when the screen closes.

Good to know: when a small screen opens, the original's pointer keeps the numbers it had on the large screen, so it jumps, also when the screen closes,
unless the mouse was moved; the engine's doesn't. The scripts move it to be able to compare.

## 7: Videos, sound, music, voices

| What | File | Compared with the original |
| --- | --- | --- |
| Version 3 of the Q videos | `datafiles.cpp` | every frame of all 18 videos equals what the original's decoder makes of it in the emulator (`compare_video.py`) |
| Intro, flights to other realms, ending, credits | `screens/video.cpp` | intro: 75 screenshots over 189 seconds; the others in `films.txt` |
| Films of the story, with their sounds | `screens/cutscene.cpp` | `films.txt` |
| What goes on while the player does nothing: the clock's strokes, reading in the nursery | `logic/regular.cpp` | clock in `films.txt` |
| Mixer, XMIDI | `frontend/audio.cpp`, `legend/xmidi.cpp` | ctest `audio`; not compared by ear or by samples |
| Voices: after commands, in texts, in conversations with moving mouths | `mainscreen.cpp`, `talkscreen.cpp` | four scripts with `run.py --sound` |

**Against the original**, `rooms.py --menus films.txt`: arrival in the four realms, the ending, the clock and the films of the story. The same pictures wherever something is at rest.
Also again: the 14 dialogs, magic, books, puzzles, places, savegames exchanged with the original, and random clicks in ten rooms, without differences.

With a sound card in the original: a conversation begins, a line of the player and its answer, a spoken answer to a command. The voices
end within the same quarter or half second, the time between two screenshots, and texts and pointer are the same then; mouths move by chance.

The sounds and tunes of the intro start at the times in the program's lists.

Found by this:

- The picture before the ship's film has 16 colors of its own that were left out.
- `clockStrikes` and the functions of the nursery that run by themselves had been missing, so the statue never went back after the clock had struck.
- While somebody speaks in a conversation there is no pointer; while a line is spoken after a command it is the busy one.
- A command that takes a while made the engine forget that the mouse had been moved meanwhile.

Not compared: the sound itself, the volume of the fades, and the music's instruments. In DOSBox single lines of the credits fade about 14 % faster than here,
because its screen runs at 70 Hz there; the engine counts 60 a second.

## 8: The whole game

`tests/walk.py` plays `tests/walk.txt`, 528 commands from the start to the end with the full score of 1,500, in the engine's rules and in the original's program side by side.
After every command the texts, everything asked of screen and sound, and the state are the same; unlike the comparisons of milestone 2 the state goes on from command to
command. `tests/explore.py` helps to write such walks. The ctest tests `walk` and `walk_vga` run it; the second with the engine on the VGA version's files.

Found by this: the place in the party list behind a full party.

The walk is of the rules: what a puzzle screen does to the state is put in from outside, and the screens themselves are checked in milestones 6 and 9.

## 9: VGA version

The same code with another `Layout`. The program's texts and tables lie at other addresses, which `programtext.cpp` translates: the data has two gaps, four tables
among the code are listed one by one. Screens of their own are 320 x 200 in both versions, but in the VGA version the pointer isn't halved on them. The videos are FLI
files that fill the screen, 100 ms a frame, or 71 ms; there are no voices.

**Against the original** (`oracle/rooms.py ... --vga`), pixel by pixel:

- all 85 rooms, at the start of the game, once at random, with the names under the pointer and random clicks
- the dialogs (`menus.txt`), magic, books, puzzles, places and films
- all 113 conversations, each for ten clicks
- the intro, looked at in screenshots of both programs

No difference, except: conversations 38 and 567 (the mouse jumps up by more than a line, as in milestone 5), 851 (the reply is picked at random), 1103 and 1115 (16
pixels where the original's pointer had been), and one shot of the films in the middle of an animation, the fight at the storeroom.

Found by this: where two of the clock's signs touch, the one added last is hit (the SVGA version's coordinates are doubled, so its scripts never clicked there).

Not compared: the sound, and the same things as in the SVGA version. In DOSBox the parts of the intro with 100 ms a frame run about a tenth slower than the program's
own numbers say, which the engine follows.

