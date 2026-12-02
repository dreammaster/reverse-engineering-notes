# What is still generated code in the Wasteland 1 engine

Status after the exploration loop, title screen, combat (fight replay verified) and the mouse were ported (467 of 817 functions of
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

## Small game logic helpers (each a few instructions, verified by the oracle harness once ported)

`163C1`/`11CD0` (start of a fight check), `163F6` (move step helper, 40), `164E0`, `16D14`, `17690`, `17852`, `17868`, `17920`,
`17A6B` (`clearBottomArea`, 66), `19DC0`, `1A26C`/`1A2B1`, `16EE8` (the "n>" marker of a roster row, 56), `1395B` (names of the
monsters in range, 62), `1271F`, `13265`, `18654`, `17E42`, `190A8`/`190B8` (location picture of the roster window),
`1C590`, `16C7C` (`gameButtons`), `174B7` (info window with mouse, 124), `12C80` (`showView`: runs handlers that may unbalance the
stack, so it stays recompiled), `162C7`, `16385` (`displayTitleText`).

## Stack resets (done)

The three places that did `mov sp, ds:CE10; jmp 16B31` (the title's START, `1A32C`, `1BB45`) no longer reset the stack: the exploration
is entered by `beginExploration` (mainloop.cpp), and a menu that leaves to the loop throws `RestartExploration` (`leaveRoster`,
`leaveHeadquarters`) which `beginExploration` catches to start the loop again. No generated code jumps to 16B31 any more. Still
recompiled because their callers are not ported: `1B8D4` (HQ level-up, ends in `leaveHeadquarters`), `1A5C3`, `1A515` (their stack
tricks are only the pops of a return address: harmless as long as the recompiled caller runs).

## How the pieces fit

* `mainloop.cpp`: `explorationLoop` (16B3C), title screen, game over, USE / digit / scroll-back commands, map redraw sequences.
* `combatmenu.cpp` / `combat.cpp`: orders, rounds, `runCombat` (11D39) and its phases; replayed whole against the oracle.
* `input.h`, `mouse.cpp`: SDL / ScummVM shaped events, the mouse hot spots; `platform/win32_wl.cpp` is the reference front end.
* Verification: `tools/portcheck.sh` (per function), `tools/fightcheck.sh` (whole fights, walking, commands, title), `difftest.py`
  (whole game screenshots), `tools/scramblecheck.sh` (junk register audit; one open failure, see `wl-engine.md`).
