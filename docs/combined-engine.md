# One engine for Fountain of Dreams and Wasteland 1? — assessment

State of the two code bases (October 2026 snapshot of this repository; the Wasteland rows updated January 2027):

| | Fountain of Dreams (`engine/src/fod`, library `fod`) | Wasteland 1 (`engine/src/wasteland1`) |
|---|---|---|
| Original program | KEH.EXE, compiled C, data driven | WL.EXE, hand written 8086 assembly, register calling convention |
| Game logic | bytecode script VM (76 opcodes), combat, shops, party: ported to readable C++ | map actions, combat, UI: ported by hand to C++ working on the original data segment, verified against the original |
| Data formats | LZSS archives (table of contents), TILES, `?MAP` chunks, PICT/ANI pictures | MSQ blocks, rotating XOR + Huffman, vertical XOR pictures, 5 bit text, `GAME1/2` map blocks |
| Video | 320x200, EGA 16 colours, back buffer | EGA mode 0Dh planar, write mode/latch pipeline, `ALLHTDS` tiles, mono + colour fonts |
| Sound / input | PC speaker effects, keyboard | PC speaker (timer 2), BIOS keyboard, F-key macros |
| Size | ~5100 lines, complete game loop | hand written C++, complete game loop |

## What is really shared

* **Platform needs**: a 320x200 16 colour framebuffer with the EGA palette, a keyboard queue in BIOS key codes (the FoD
  front-end already maps to its own codes), an 18.2 Hz timer, case-insensitive access to the game directory, a speaker
  tone generator. `platform/win32_main.cpp` (FoD) and `platform/win32_wl.cpp` (WL) duplicate roughly 150 lines of window and
  paint code; in ScummVM all of that is the `OSystem` backend.
* **Fonts and window frames**: both games are Interplay/Michael Cranford descendants and draw 8x8 text cells inside
  bordered windows; `wl::Ui` and `fod::Screen` do the same job against different assets.
* **Rules lineage**: skill/attribute checks, dice (WL `rollDice` 2d6 explosive vs FoD KEH `rngByte` style generators),
  party/inventory layouts are similar in spirit but not byte compatible.

## What is not shared

The game logic. FoD is interpreted bytecode (the scripts live in the data files); WL's logic is code in the executable
(the "action class" handlers, combat round at 0x12D84, ...). There is no common script format, no common map format and no
common save format. A single "interpreter" for both is not possible without rewriting one game's logic in the other's
framework, which would change behaviour.

## Recommendation

1. **One engine module, two game back-ends** (what a ScummVM `wasteland` engine can reasonably look like):
   * `engine/src/shared`: framebuffer + palette, input queue, timer, speaker, file system, text/window helpers.
   * `engine/src/fod`: the current `fod` library (already free of platform code behind the `Platform` interface).
   * `engine/src/wasteland1`: the Wasteland back-end.
   * detection entries for both games (file sets: FoD `KEH.EXE`/`FOD.EXE` + data; WL `WL.EXE`, `GAME1`, `GAME2`, ...).
2. **Wasteland back-end**: the port in `engine/src/wasteland1` is complete and hand written. The ScummVM back end
   replaces `platform/win32_wl.cpp` and the timer, file and speaker parts of `host.cpp`; `wlemu` and `wlrctest` remain the
   reference for behaviour.
3. **Do not merge the two games' state and logic layers.** Share only the platform/helper layer; give each game its own
   `Engine::run` loop. This keeps the verified FoD engine untouched.

## Risks

* Legal: the committed IDA exports are derived from copyrighted programs and must stay out of any upstream submission, as
  must the program image (`wl_image.bin`, not in git).
* Wasteland 1 behaviour depends on timer ticks and on the number of keyboard polls (the RNG is stirred on each poll); a
  hand written port has to reproduce the poll structure or accept non-identical random sequences.
* The `wl` hand written code relies on byte-exact data segment offsets (`globals.h`); a clean rewrite will replace those
  with real structures while keeping the oracle comparisons at the boundaries.
