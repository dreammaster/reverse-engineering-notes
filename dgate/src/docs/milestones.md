# Milestones

The list with the conditions for "done" is in `../../docs/engine_plan.md`. This file says what has been done and how it was checked.

| # | | |
|---|---|---|
| 0 | Set up: project, file readers, original under control in DOSBox | **done** 2026-12-25 |
| 1 | State and tables | |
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
