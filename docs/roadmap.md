# Roadmap

Long-running plan for the Wasteland / Fountain of Dreams reverse-engineering
effort. Keep this current across sessions.

## Phases

| # | Phase | State (2026-12-24) |
|---|---|---|
| 1 | Fountain of Dreams (FoD) analysis | Functions named; data formats decoded |
| 2 | FoD stand-alone C++ engine | Covers the main game; a few gaps |
| 3 | Wasteland 1 analysis | Done as needed for the port; IDB mostly unnamed |
| 4 | Wasteland 1 stand-alone C++ engine | Playable; 539 of 817 functions hand-ported |
| 5 | Combined engine feasibility review | Done |
| 6 | ScummVM engine (*Paul, separate thread*) | No conversion of the new engines in the repo yet |

## 1. Fountain of Dreams analysis

`FOD.EXE` (party creation / main menu) and `KEH.EXE` (main game), analysed via
the headless IDA pipeline. See [overview.md](overview.md),
[fod-menu.md](fod-menu.md), [keh-engine.md](keh-engine.md) and
[file-formats.md](file-formats.md).

- [x] Headless pipeline (`ida_scripts/run_ida_script.ps1`,
      `batch_run_and_export.py`), `identify.py`, `rank_unnamed_functions.py`.
- [x] `FOD.EXE`: all 130 functions named; `Disk1` field names.
- [x] `KEH.EXE`: all functions named; mis-split functions merged; game structs
      defined and applied to about 900 operands.
- [x] Script VM opcodes checked against the disassembly (second pass: stats,
      compare, IF, skill checks, damage, hazards, monster ops).
- [x] `?ANI` format (animated portraits; see [keh-engine.md](keh-engine.md)).

Most `KEH.EXE` names came from a single read of the disassembly, so treat them
as probably right until confirmed.

## 2. FoD stand-alone C++ engine

`engine/src/fod`; details in [engine-status.md](engine-status.md).

- [x] Data loaders, save state, world, script VM (76 opcodes), combat, party,
      shops, party creation, main screens, portraits, endings, sound effects,
      Win32 front-end and headless test tool.
- [x] Combat screen and command menu (checked against KEH; see [engine-status.md](engine-status.md) for what was not).
- [x] Blast weapons (plastic explosives checked against KEH).
- [x] Combat rules, experience and level-ups match KEH in lockstep over random fights (`fod/tools/lockstep.py`).
- [x] Party creator screens and new-game record (checked against FOD.EXE).
- [x] CGA, Tandy and EGA video modes (the main game has no CGA original; see
      [engine-status.md](engine-status.md#video-modes)).
- [x] Conversation screen layout (name under the portrait, party status window).
- [x] Shop and service screens (checked against KEH; only the wrapping of long messages unchecked).
- [ ] Screen-by-screen comparison with the original using `fodemu`: started;
      the VGA start screen, first steps, first conversation, shops, combat menus, character sheet, party creator, member
      and item lists, level-up, quit menu and the message window match.

## 3. Wasteland 1 analysis

`wasteland1/Wasteland.idb`; findings in [wl-engine.md](wl-engine.md). Analysis
is driven by the `wlemu` 8086 emulator, used as a reference for the port, rather
than by naming the whole IDB first: 628 of 817 symbols in
`ida_scripts/wl_syms.txt` are still `sub_`/`nullsub`, many of which have names
in the C++ port.

`Wasteland Launcher.idb`: no analysis notes in the repo.

## 4. Wasteland 1 stand-alone C++ engine

`engine/src/wasteland1`. `WL.EXE` is statically recompiled, and the generated
code is being replaced by hand-written ports, so the original `WL.EXE` is still
needed to play. See [wl-port-status.md](wl-port-status.md) (per function) and
[wl-remaining.md](wl-remaining.md) (what is still generated).

- [x] Playable front-end (`wlplay`), headless runner and oracle test tools.
- [x] 535 of 817 functions hand-ported (41,115 of 50,603 code bytes), including
      the exploration loop, title screen, combat, mouse and headquarters promotions.
- [x] Stack resets replaced by `RestartExploration`.
- [x] Video modes: this copy of `WL.EXE` has EGA only (see [wl-engine.md](wl-engine.md#video-modes)).
- [x] HQ level-up (`1B8D4`) and the small game helpers (`helpers.cpp`).
- [x] Game logic ported, including the PRINT command and the end of the
      program; see [wl-remaining.md](wl-remaining.md).
- [ ] Platform code (graphics driver, files, picture loading, timers) still
      generated; to be replaced by the ScummVM backend.
- [x] `scramblecheck.sh` shows no differences.

## 5. Combined engine

See [combined-engine.md](combined-engine.md) (October 2026 snapshot).
Recommendation: one engine module with two game back-ends, sharing only the
platform/helper layer, not game state or logic.

## 6. ScummVM

ScummVM cannot ship code machine-translated from the original executable, so the
Wasteland recompiler is a development scaffold: the game logic has to be
hand-ported first. A prior abandoned attempt lives in `scummvm/`, a useful
reference for data loaders (`fod/data/*`), image decoder and view structure.
