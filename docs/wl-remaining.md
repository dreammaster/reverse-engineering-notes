# What is left in the Wasteland 1 engine

Nothing of the game is machine translated any more: the engine in `engine/src/wasteland1` is hand written C++ and builds
without any generated code. The original `WL.EXE` is still needed to play, for its text and tables (the C++ code works on the
original data segment).

## The layers

* Game logic: party, combat, map actions, exploration, screens and menus. `mainloop.cpp` holds the exploration loop and the
  title screen, `combat.cpp` / `combatmenu.cpp` the fights.
* `handlers.cpp`: the routines the original reaches through tables in its data (map action classes, button and key
  handlers, list rows). An address that is not in the table throws.
* `system.cpp`: start-up (load the program image and the data files). `host.cpp`: game files, the 126 Hz timer interrupt,
  sound, delays; waits call `idle(m)`. `diskio.cpp`, `cursor.cpp`: the file layer and the mouse cursor.
* `platform/win32_wl.cpp`: the reference front end. A ScummVM back end replaces it and most of `host.cpp`.

## Not done or not verified

* Nobody has played the game through by hand.
* The end of the game was only tested by forcing its conditions.
* Playing from floppy disks (the original's raw sector reads) was dropped; the game runs from its files.
* Per function comparisons skip routines that wait for keys; `tools/fightcheck.sh` drives many of them with key scripts,
  not all paths.

## Verification

`tools/portcheck.sh` (per function), `tools/fightcheck.sh` (fights, walking, commands, screens), `tools/recomp/difftest.py`
(whole game screenshots), `soundcheck`. See [wl-engine.md](wl-engine.md).
