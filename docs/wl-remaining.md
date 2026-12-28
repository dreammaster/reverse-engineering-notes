# What is still generated code in the Wasteland 1 engine

Status after the exploration loop, title screen, combat (fight replay verified) and the mouse were ported (524 of 817 functions of
WL.EXE are hand written; see `wl-port-status.md`). The native code still reaches the recompiled original through
`legacy::call(m, 0x....)` (code offset = IDA address - 0x10000) for the routines below. Everything not listed here is either reached
only from those routines or is not used at run time of a normal game.

## Platform (to be replaced by the ScummVM backend, no game logic)

| call | what it is |
|---|---|
| 0003, 0045 (`processTitlePic`, `displayTitlePic`), 8744/86B6/841F/83B1/85E6 (`loadSavegame`, map / picture / item data loads) | file access and picture decoding: open GAME1/GAME2/ALLPICS*/ALLHTDS*, seek, decrypt, huffman (`11B83`, `11C28`..`11CA4`), then the picture is blitted |
| 0009, 000C, 0015, 0021..002A, 0039, 001B (`j_start_*`, `j_writeColorCharacter`, `j_clearRect`) | jump stubs to the EGA drawing driver (`10000`..`11000`: glyphs, rectangles, cursor, pixels); `writeColorCharacter`, `clearRect` and the text glyph writers already have native versions in `ui.cpp` / `video.cpp` |
| 003F, 0042, 8860 | mouse cursor hide / draw (`10E02`, `10E45`), the mouse driver poll (replaced by `input.h` / `mouse.cpp`) |
| CBD3 | monster sprite slots in another segment (animation) |
| 8DB4, 8DBE | busy-wait delays (`delayFrames`): use the backend's delay |
| 1142B, B170 | screen refresh helper, the printer routine (`print`, 677 bytes) |

## Still generated

* `1B170`: the PRINT command (a physical printer through `int 17h`), with its helpers `1B415`-`1B4DC` and `16C6F`.
* `12C80` (`showView`): runs handlers that may unbalance the stack, so it stays recompiled.
* `1C590`: the last message before the program ends after game over.
* The DOS file calls (`11384`-`118C3`): open, seek, read, write and the disk prompts. What is read and written, the
  checksums, the encryption, saving and loading are in `files.cpp`.
* The buffered reads of the picture loader (`118D2`, `119A8`); the loading and Huffman decoding are in `pictures.cpp`.
* The mouse cursor (`10D4D`-`10E45`, `10EBE`, `10EFA`) and the mouse driver (`18860`-`18B60`). The picture, tile and
  scroll routines are in `draw.cpp`.
* Sound: `1CBD3` queues an effect (`1142B` calls it) for the speaker / Tandy driver.
* `18DB4` / `18DBE`: busy-wait delays.

## Stack resets (done)

The three places that did `mov sp, ds:CE10; jmp 16B31` (the title's START, `1A32C`, `1BB45`) no longer reset the stack: the exploration
is entered by `beginExploration` (mainloop.cpp), and a menu that leaves to the loop throws `RestartExploration` (`leaveRoster`,
`leaveHeadquarters`) which `beginExploration` catches to start the loop again. No generated code jumps to 16B31 any more. Still
recompiled because their callers are not ported: `1A5C3`, `1A515` (their stack
tricks are only the pops of a return address: harmless as long as the recompiled caller runs).

## How the pieces fit

* `mainloop.cpp`: `explorationLoop` (16B3C), title screen, game over, USE / digit / scroll-back commands, map redraw sequences.
* `combatmenu.cpp` / `combat.cpp`: orders, rounds, `runCombat` (11D39) and its phases; replayed whole against the oracle.
* `input.h`, `mouse.cpp`: SDL / ScummVM shaped events, the mouse hot spots; `platform/win32_wl.cpp` is the reference front end.
* Verification: `tools/portcheck.sh` (per function), `tools/fightcheck.sh` (whole fights, walking, commands, title), `difftest.py`
  (whole game screenshots), `tools/scramblecheck.sh` (junk register audit).
