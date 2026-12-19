# Milestones

Each milestone ends with a check against the oracle (the recompiled game `../port/build/full_tool.exe` / `shannara_win.exe`, and the unicorn oracle
`reversing/scripts/retail_game.py`) and is committed separately.

| # | Milestone | Done when |
|---|---|---|
| 0 | Scaffold and data formats: CMake, `common/`, `legend/`; C++11 ports of SHANSTR, PIC, FNT, RGN, MUS (XMIDI), OBJECT.DAT, Q/FLC readers from `../port/src` | `ctest` decodes every string, picture, font, region, tune of the CD version and equals `port/tests/verify.py` |
| 1 | Tables and object model: the 744 objects (`retail_objects.tsv`), attributes, 800 game flags, 92 save regions, the 32,668-byte savegame, verb vocabulary (80 verbs), `print_obj` | object model and save round trip equal the oracle (the `world_fuzz` / `text_fuzz` ideas, against the readable code) |
| 2 | Graphics core: 640x480 8-bit screen, palette/fades, picture + XOR sprite compositing, fonts, text windows, cursors | a room (`compose_room.py` / native render) is pixel-identical to the oracle screenshot |
| 3 | Interface: main loop, verb+object menu, click regions, inventory, journal, party panel, dialogs, disk menu | scripted clicks give the oracle's screens and states |
| 4 | Game logic: 637 object handlers + 78 verb defaults + room overlays + events/timers as readable structured C++ (decompiler or by hand from `pseudo_c.py`) | `matrix_diff`-style scan (every verb x object, random states) identical to the oracle |
| 5 | Dialogs, cutscenes (Q/FLC video), timed events, endings | whole-game walkthrough runs with identical state at every step |
| 6 | Combat (`retail_combat.md`) | encounters scripted against the oracle give identical outcomes |
| 7 | Sound: XMIDI music (AdLib/OPL or General MIDI), digital effects, MP3 voices | each sound played at the right moment |
| 8 | SDL2 frontend, save/restore dialogs, completeness walkthrough | a full play-through with no divergence |

Open question for milestone 4: reuse `xanth/reversing/scripts/decomp*.py` (written for 16-bit MS C) or write a Watcom-32 variant on top of
`reversing/scripts/dump_insns.py` + `transpile_handlers.py`, whose per-function instruction model is already verified.

## Status

* Milestone 0 (2026-12-20): `legend/messages` (SHANSTR.DAT, wide block sizes), `legend/pic` (raw), `font`, `rgn` are the Xanth readers and decode every Shannara file; `shannara/datafiles` adds MUS (XMIDI) and OBJECT.DAT.
  `tests/test_formats` checks 7,719 strings, 761 object strings, 13 fonts, 12 region files, 78 XMIDI tunes, 29 PIC files (2,893 pictures). The decoded strings equal the verified C++17 reader's
  (`port/src/shanstr.cpp`) for all 7,719, except that the port keeps each string's trailing NUL. Not yet in C++11: the Q/FLC video readers (milestone 5), the LE loader (not needed by the engine).
* Milestone 1 (2026-12-20): `shannara/gamestate` (object records, the 92 saved regions, the 32,668-byte savegame; HELP.DAT loads and saves back byte for byte), `shannara/world` (containment tree, attributes, 800 flags),
  `shannara/text` (`print_obj`: articles, pronouns, verb conjugation), initial values in `shannara/tables/initial_state.cpp` generated from the user's SHANNARA.EXE by `tools/gen_tables.py` (structure only, no strings;
  the regions are kept as raw bytes at their original addresses until the logic gives them names). `tests/test_state` (ctest) and `tests/diff_port.cpp` (C++11 vs the verified C++17 reader, 3 x 20,000 random
  moves / attribute / flag / print_obj operations, state compared every 50 operations: 0 mismatches). Not done: the 80-verb vocabulary table and the room picture/music accessors are in the generated tables but have no API yet.
