# Wasteland 1 (WL.EXE) — data formats and engine notes

Sources: `wasteland1/Wasteland.idb` (WL.EXE unpacked, 706 functions, hand-written 8086 assembly with register calling
conventions, one 52 KB code segment `sg01a2` at 0x10000), the Wasteland Suite sources in `wasteland1/docs/wasteland_suite`
(format reference), and the DOS data files (`wasteland1/game`, from the GOG `rom/data`). C++ readers are in
`engine/src/wasteland1` (library `wl`, tool `wlrun`).

## Files

| File | Content |
|---|---|
| `GAME1` / `GAME2` | disk 1 / 2: 20 + 22 map blocks, one savegame block, 3 / 1 shop item lists. Blocks start with `msq0`/`msq1`. |
| `ALLHTDS1/2` | tilesets (4 + 5): Huffman compressed 16x16 4bpp tiles, 8-byte header `u32 size, "msq", disk`. |
| `ALLPICS1/2` | 33 / 33 portrait animations: base frame (96 px wide) + animation block, both Huffman compressed. |
| `COLORF.FNT`, `CURS`, `IC0_9.WLF`, `MASKS.WLF`, `TITLE.PIC`, `END.CPA`, `WLA.BIN`, `TRANSTBL`, `INFO` | font, cursors, icons, sprite masks, title picture, ending animation, executable tables, misc. |

## Codecs

* **Bit reader**: MSB first for Huffman data; the string coder reads 5-bit codes LSB first.
* **Huffman tree** (serialised in front of the data): bit 0 = inner node (left subtree, one separator bit, right subtree),
  bit 1 = leaf followed by 8 payload bits. The data follows immediately; the next MSQ header begins at the next byte.
* **Rotating XOR** (map/savegame blocks): the first two bytes are `e1,e2`; key = `e1 ^ e2`; each byte is `b ^ key`,
  `key = (key + 0x1F) & 0xFF`; checksum `sum(-b)` compared with `e1 | e2<<8`.
* **Vertical XOR** (pictures, tiles): after Huffman decoding every row is XORed with the row above (width/2 bytes per row).
* **MSQ blocks in GAME1/2**: scan for `msq` + disk digit; the obfuscated part covers the bytes up to `stringsOffset`
  (word at `size*size*3/2` of the plain data), the remainder (strings, Huffman tile map) is stored plain.

## Map block (after de-obfuscation)

```
size*size/2   action classes (nibbles, high nibble = even x)
size*size     action ids
0x2C          central directory: stringsOffset, monsterNamesOffset, monsterDataOffset, 16 action-class table offsets
              (classes 1..15), nibble6Offset (128 u16 special action ids), npcOffset, 0
1             map size
10            info: unknown0, unknown1, encounterFrequency, tileset, lastMonster, maxEncounters, backgroundTile,
              timeFactor(u16), unknown9
37            battle string ids
...           action tables (offset table per class, then action bytes), NPC records (0x100 each), monster names (NUL
              terminated) and monster data (8 bytes: xp u16, skill, randomDamage, groupSize<<4|ac, fixedDmg<<4|weapon, type, picture),
              strings (60 byte char table + offset table + 5-bit LSB-first codes, 4 strings per group)
tile map      u32 size, u32 unknown, Huffman tree + size*size tile ids (stored plain after the obfuscated part)
```

Tile ids >= 10 index the map's tileset (`tileset - firstTilesetOfDisk`), 16x16 4bpp. The colours are the 16 EGA colours.

## Savegame block (4614 bytes)

0x800 bytes = `Saved`: 4 parties x 14 (`members[8]`, x, y, map, prevX, prevY, prevMap), 64 unknown, viewport x/y (party x = vx+9,
y = vy+4), 3 unknown, current member count, current party, current map, total members, total groups, ..., minute, hour, serial,
then 7 characters of 0x100 bytes (name[14], ST, IQ, LK, SP, AG, DX, CH, money[3], sex, nationality, AC, maxCon, con, weapon,
skillPoints, experience[3], level, armor, lastCon, afflictions, npc flag, refusal flags, join string, willingness, rank[25], ...,
skills at 0x80 (30 pairs id/level), items at 0xBD (30 pairs id/quantity)).

## Video modes

This copy's `WL.EXE` has one graphics mode, EGA 320x200x16 (BIOS mode 0Dh). `setVideoMode` (1004E) sets mode 0Dh, or text
mode 3 on exit; those are its only two `int 10h` calls, and the blitters write only to segment A000. There is no CGA,
Tandy or VGA path to re-implement.

## WL.EXE code map (work in progress)

* 0x10000–0x11000 low level: EGA planar blitters, title picture, mouse cursor, `setVideoMode`.
* 0x11000–0x11C00 `start`, file access (`openFile`, `mainFileRead`, ...), `allPicsRead`, Huffman tree builder/decoder (0x11B83, 0x11C28).
* 0x11C00–0x16000 game logic (party handling, combat round at 0x12D84, action interpreter, ...).
* 0x161C0–0x1C000 title/roster/character screens, text output, input, mouse, timers.

## Static recompilation of WL.EXE

The whole game logic is hand written 8086 assembly with register arguments, so instead of re-deriving every routine by
hand the engine translates it mechanically and verifies the result against the oracle:

* `engine/src/wasteland1/tools/wlimage.cpp` unpacks WL.EXE (EXEPACK) and overlays WLA.BIN at 1000:0 (the program does the same when it
  starts). `-DWL_EXE=<path to WL.EXE>` makes CMake do this; alternatively `ida_scripts/export_image.py` exports the image.
* `engine/src/wasteland1/tools/recomp/recomp.py <image> entries.txt out.cpp [--interp ...] [--check]` decodes the 8086 instructions
  from every function start in `entries.txt` (817 IDA functions plus indirect targets such as 9E24/9EAE) and emits one C++
  function `f_XXXX(Machine&, Regs&)` per entry: registers are variables, flags are booleans, `call` pushes the return
  address on the emulated stack, local jumps are `goto`. Indirect calls/jumps go through the generated `dispatch` switch;
  an indirect target that is not a function start falls back to the 8086 interpreter (`x86::Cpu`) and is reported.
  The routines that rewrite their own code (06C9, 4330, 4388, 43A8, 43D0) are never translated; they always run on the
  interpreter, which calls back into the generated functions for everything else.
* `engine/src/wasteland1/recomp_rt.cpp` is the machine around it: DOS file calls (`open/read/write/create/seek` on the game
  directory, case insensitive), BIOS keyboard and video calls, the EGA ports, the PIT counter used for speed measurement,
  and the timer interrupt (delivered at backward branches, either every N branches for deterministic tests or at 18.2 Hz
  of wall clock time for play).
* `wlrc <image> <gamedir> key/keys/wait/shot/save/diff ...` runs the recompiled game headless; `wlplay <image|WL.EXE>
  <gamedir>` is the Win32 front-end (3x window, BIOS key codes).
* Verification: `wlrctest` runs every function on both the interpreter and the generated code from the same saved states
  (random register inputs) and compares registers, flags, 1 MB of memory and the EGA planes: about 690 of 817 functions
  per state compare equal; the rest wait for keys, loop forever on random input, or call through null function pointers
  (artefacts of the random inputs, explained one by one). `src/wasteland1/tools/recomp/difftest.py` plays a key script on both and
  compares screenshots. The title screen and the map are pixel identical; only timer driven sprite animation differs.
* `--check` wraps every function with a stack balance check (`stackCheck`), which found the one emitter bug that matters
  here: a function whose entry is not its lowest instruction must start with `goto entry`.

Known gaps: PC speaker sound (ports 42h/43h/61h are ignored), mouse (int 33h reports no driver), absolute disk calls
(int 25h/26h fail, the game then uses its file based path).

## Hand-ported functions

Generated functions are replaced one by one with hand written C++ (`engine/src/wasteland1/*.cpp`) through
`engine/src/wasteland1/tools/recomp/ports.txt`; the recompiler then calls the `PORT(...)` adapters in
`engine/src/wasteland1/ports/` instead of emitting the function. Ported code reaches routines that are not ported yet
through `legacy::call` (`legacy.h`). `tools/portstatus.py` prints the progress (about 320 of 817 functions: combat, party and movement logic, map actions, text decoding; see docs/wl-port-status.md) and the
next candidates whose callees are all ported.

A ported function is accepted when every check below passes:

* `tools/portcheck.sh [--seeds N]` runs `wlrctest --ported`: the original 8086 code (oracle) and the port start from the
  captured states in `tmp_out` with random register inputs and must agree on the registers and flags the callers use,
  on the data segment and on the EGA planes. Registers and flags the original leaves undefined are the `junk=` list of
  its `ports.txt` line, scratch variables of the original are `scratch=` ds ranges; `UPDATE=1` refreshes the junk lists.
  `tools/recomp/domains.txt` limits the random inputs of a function to valid values (`addr ax-mod bx-mod dx-mod`).
  `WATCH=<ds offset>` reports which oracle instruction writes a byte, `VDUMP=1` lists differing video bytes, and
  `WLPOKE=<ds offset>=<byte>,...` patches both machines after loading the state so that rare paths (dying characters,
  party orders, ...) can be exercised.
  Routines that wait for keys need `--keys "0d*100000"` (hex key `*` count): the text printer polls the keyboard for
  speed keys and throws the queued keys away, so only an enormous queue is still there when the wait starts.
* `wlrctest` never writes to the game files: both sides record their `int 21h` writes, and the two records have to be
  equal (`filediff`).
* `tools/decomp/flagcheck.py` finds callers that read a flag right after a call to a ported function.
* `tools/scramblecheck.sh` plays the game with `WL_SCRAMBLE` set, which overwrites the junk registers of every port with
  garbage, and compares the result with a normal run; a difference means some caller depends on a "junk" register.

Pitfalls found so far: IDA function boundaries hide fall-through chains (for example 129D5 -> 129DC -> 129E9 and
15C19 -> 15C27), so a port has to continue into the code that follows; waiting for a key in the oracle and the port
consumes a different number of random numbers, so tests that wait diverge in later random draws (declared as scratch).

## Input events and the mouse

`engine/src/wasteland1/input.h` defines the engine's event model, shaped like ScummVM's `Common::Event` / `EventManager` (and
SDL's queue): a front end posts `Event`s (`KeyDown`, `MouseMove`, `MouseDown/Up`, `Tick`, `Quit`; keys carry a ScummVM-style
keycode, ascii and modifiers; mouse positions are game pixels 0..319 x 0..199) and `Input::pump()` dispatches them:
key presses become BIOS key words in `Machine::keys` (read by int 16h and `checkKeypress`), mouse events update the state
that the int 33h emulation (`recomp_rt.cpp`) returns, `Quit` sets a flag the front end turns into an exit. The Win32 front end
(`platform/win32_wl.cpp`) is the reference producer; an SDL or ScummVM `OSystem` front end only has to translate its events.

The mouse is off unless `Input::mouseEnabled` is set (the oracle has none, so tests are unaffected); the front end also has to
make the int 33h vector non-zero (both low bytes) so the start-up code finds a driver. `mouse.cpp` ports the original poll
(`18860`/`18928`): the position and buttons come from `Input`, the hot spot table at ds:CAEB maps a click to a handler of the
original code (cursor shape, button rows, roster rows, map movement), and that handler's key code is returned from `checkKeypress`.
`WL_MOUSE_LEGACY=1` runs the recompiled original poll instead, for comparisons. Headless: `WL_MOUSE=1 wlrc ... move X Y | click X Y`.
Status: clicks on the title button, bottom buttons and the map were identical to the original poll in 7 screenshots; the main loop
(`16B3C`) is now native: `mainloop.cpp` (`explorationLoop`, with the USE command 13A80/13AAF, digit keys 12760, and the message scroll-back 179B7/17A35/17A4D). The loop drives the timer itself through `rc::backedge` (it has no generated back edges), calls the not yet ported helpers (63C4, 63CA, 656D, CBD3, CB30, C570 game over, B170 print) through `legacy::call`, and was checked by whole-game `difftest.py` runs against the oracle.

Debugging aid: `WL_SCRAMBLE_RANGE=lo-hi` (hex code offsets) restricts the junk scrambling of `scramblecheck.sh` to ports in a range.
An earlier difference from scrambling the ports in 6000-7FFF together (junk lists wider than the original's behaviour,
callers passing dx through) no longer reproduces: all three scripts were clean on 2026-12-26.

## Fight replay harness

`tools/fightcheck.sh` replays whole fights (`runCombat`, 11D39) on the oracle and the native code and compares memory, screen and
registers at the end. The entry state is produced by wlemu (key script up to the breakpoint at 11D39, saved as tmp_out/s_fight.bin);
`wlrctest` is run with `WLTICKPOLL=1` so both sides get the same deterministic clock (every keyboard poll advances ds:D150 and the BIOS
tick) and with long key queues (`011b*100000` ends the fight by cancelling every order menu). Related switches of `wlrctest`:
`WLPOLLS=<n>` stops both sides at the n-th keyboard poll and compares there (bisect a divergence with it), `WLSHOT=<prefix>` writes
the oracle and native screens, `VDUMP=1` lists every differing byte, `HITDBG=1` prints the hit calculation. The harness found two
real bugs: the generator stir of every key poll used the wrong `al` (it is the low byte of ds:7DF5, not the portrait tick) and
hitMonster had the "ignores armor" flag inverted (weapon types 8 and 9 ignore armor). Replayed so far: attack, evade, mixed and
two-round scripts (bit identical); the item / reload / skill menus do not finish within the step budget yet.

Replays of the exploration loop and the title screen use the same switches (`--only 6B3C` / `--only 61C0` on the saved map and title
states with `WLPOLLS=<n>`, long key queues and `WLTICKPOLL=1`); `fightcheck.sh` runs them as well: walking on four map states for
20000 polls, the USE/ENC/ORDER/VIEW/RADIO commands and character screens, START on the title screen, and the fight scripts (attack,
evade, mixed, two rounds bit identical; reload, use, weapon, run and skill menus compared at the 2500th poll). In poll-limited runs
"DIFF (seed ...)" without memdiff/vramdiff means equal: only sp differs because the native side stops inside the keyboard poll.

## Views and the end of the game

`showView` (`12C80`, `showview.cpp`) dispatches through the table at `ds:A4E0`: five entries for views with bit 7 set
(doctor, general store, skill school, roster, end of the game), then the map actions, picked by table 10h of the location.
The end of the game (`1B4F0`, `ending.cpp`) marks every character, removes the rangers standing on maps 10h-14h, shows
`END.CPA` with its animation and the closing texts, and puts the remaining party outside.

A picture and the tile set share the work buffer at `2AE2:`, so tiles are converted only when a new set is loaded.

## Sound

`sound.cpp` is the driver in segment `3920h`: nine effects (table at `:0192`), four voices of `2Eh` bytes, each running a
small program of notes, jumps and envelope changes. `soundTick` runs once per timer interrupt (divisor `24E3h`, about
126 Hz) and returns the PC speaker divisor and gate. `build/.../soundcheck image gamedir state` plays every effect on the
original and on the port and compares them after every interrupt. For ScummVM: call `soundTick` from a 126 Hz timer.

## Printing and the end of the program

PRINT (`P` on the map, `1B170`, `print.cpp`) prints one 33 line page for each member of the roster: attributes, condition,
money, equipment, items and skills. While it runs, the text writer (`ds:B265`) points at `printCharacter` (`1B43C`,
`text.cpp`), so the usual string and number routines print. It hands each byte to `Machine::onPrint`, which the front end
appends to `printout.txt` in the current directory; returning false is a printer fault. ESC stops it.

After game over, `farewell` (`1C590`) writes the last message, waits for a key and ends the program (`rc::ExitProgram`).

`wlrctest` compares the printed bytes (`WLLOG=prefix` saves both sides). The printer fault path is not tested: the
oracle's printer is always ready.
