# Milestones

The list with the conditions for "done" is in `../../docs/engine_plan.md`. This file says what has been done and how it was checked.

| # | | |
|---|---|---|
| 0 | Set up: project, file readers, original under control in DOSBox | **done** 2026-12-25 |
| 1 | State and tables | **done** 2026-12-25 |
| 2 | Rules without a screen | |
| 3 | Conversations without a screen | |
| 4 | Main screen | |
| 5 | Conversations and dialogs on screen | |
| 6 | Special screens | |
| 7 | Videos, sound, music, voices | |
| 8 | The whole game | |
| 9 | VGA version | |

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
