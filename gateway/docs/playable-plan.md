# Plan: a playable C++ Gateway (and Gateway II)

Refocus (2026-11-30): the first goal is source that can *play* the games, even
if parts of the compiled game logic stay unidentified. Names and complete
identification come second; more implemented code should make the remaining
tables easier to understand.

## Status

* Done: scripted-input oracle (`oracle/`): the original runs under a patched
  DOSBox fed from a text file of commands, and its own `SCRIPT` transcript
  records the output as text. Verified with look / open drawer / take card /
  inventory / quit. See `oracle/README.md`.
* Done: Gateway II string file decoded (`HOMESTR.DAT`, section entries are
  6 bytes: u16 count + u32 size; Gateway uses 4 bytes: u16 count + u16 size).
  Same engine messages exist in both games under different ids, which lets
  functions and tables be matched across the games.
* Walkthroughs found: WalkthroughKing has prose walkthroughs for both games
  (`walkthroughking.com/text/gateway.aspx`, `.../gateway2.aspx`) and the hint
  book is on disk (`game/HINTBOOK.TXT`). They are prose, not command lists, so
  command scripts have to be written from them and checked against the
  oracle transcript. A random-command fuzz comparison (as done for Xanth) needs
  no walkthrough at all.

## Approach (same shape as the Xanth work)

1. Oracle: original game under DOSBox with scripted keys (done). Savegames
   (SAVE/RESTORE commands) can be driven from the key script, so a test can
   start from a milestone save instead of replaying from the start.
2. Hand-written engine core in `gateway/src` (C++11, platform code isolated, no
   game data or text in the repository): resource files (GATESTR.DAT string
   decoder, OBJECT.DAT, VOCAB.DAT, pictures, fonts), parser and vocabulary,
   text window and paging, SCRIPT transcript, save/restore with the original
   `SaveField` layout (so original saves load, and a milestone saved by the
   original can seed a test).
3. Game logic: 734 entities with compiled 8086 handlers. Reuse the Xanth
   pipeline idea: lift/decompile the handlers from the IDB listing to C++
   (structured decompiler), run them against an engine API, and compare against
   the oracle transcripts command by command. Unidentified data tables stay as
   raw arrays until their use shows up in decompiled code.
4. Text-only front end first (the game has a full-screen text mode on F4, so
   the transcript is the whole observable output); graphics later.
5. Gateway II: same engine, earlier version. Decode HOMEMAIN with
   `c:\dev\tools\rtlink_decode`, build an IDB, BinDiff against `gatemain.idb`
   and use identical message text to name shared functions and tables.

## Next steps

* Savegame format and the engine core (string decoder first, since every
  other layer prints through it).
* Convert the walkthrough prose into command scripts, one chapter at a time,
  recording oracle transcripts as golden files (kept outside the repository if
  they contain game text).
* Gateway II IDB and function matching.

## Decompiler feasibility (2026-11-30)

Xanth's structured decompiler (`xanth/reversing/scripts`, reads an IDA `.asm`, symbolic evaluation per basic block, if/else/switch/loop
recovery) works on Gateway's disassembly unchanged apart from the input path - `gateway/reversing/decomp_gateway.py` points it at
`gatemain.asm` (or `gateway2/homemain.asm`) without copying or modifying any Xanth file. `survey_decompile.py` tries every function:

| | functions | decompile | of them with gotos |
|---|---|---|---|
| Gateway (`gatemain.asm`) | 3434 | 2791 (81%) unmodified, **3069 (89%)** with the wrapper's patches | 434 |
| Gateway II (`homemain.asm`) | 2890 | 2049 (71%) unmodified, **2512 (87%)** with the wrapper's patches | 381 |

Example: `Score_add` comes out as readable C++ (`_score = _score + arg_0; ... TextWindow_add(MSG(0, 2051), arg_0)`), message ids already as
`MSG(section, index)`. Main failure causes in Gateway: reads of constants in code segments ("render cseg", 290; the game keeps strings in code
segments), `write to ah` (58), `carry after res` (43), use of `bp` (30), string instructions `movsw/lodsb` (23), `pushf`, `jcxz`, `in/out`.
In Gateway II, 483 functions fail with "pop from an empty stack" (not yet examined; probably the thunk stubs / their callers).
So the logic can be mass-produced as C++ source first, and the remaining ~20% fixed by teaching the decompiler these cases (generic 8086 gaps,
useful for Xanth too) or by hand.

Open design question for the engine: the decompiled code addresses the original data segments (`mem16(seg_D1102, ...)`, `DSEG(0x3CB1)`), so the
engine needs a flat model of those segments (the savegame tables already describe where the persistent state lives).

Patches applied by `reversing/gw_decomp_setup.py` by monkeypatching at run time (Xanth files untouched): (1) `push cs / call near ptr F` - the pushed
cs is the return segment of a far procedure called from its own segment, not an argument (fixed 290 "render cseg" failures); (2) `call F / pop cx`
- Gateway II's older compiler cleans one argument with a pop of a scratch register instead of `add sp, 2` (fixed 444 "pop from an empty stack").
Remaining causes are partial-register writes (`mov ah, al`, `and ah, 3`, `xchg al, ah`: ~60), `carry after res`, use of `bp` as a general register,
conditional jumps whose flags come from an earlier instruction, string instructions, `pushf`/`in`/`out` (hardware code, not needed for a port).

## How the game logic is organised (2026-11-30, from `Logic_call` / `sub_12497`, `ida_scripts/dump_logic_tables.py` -> `logic_entities.txt`)

* 734 entities (rooms, objects, NPCs ...), 1-based. Entity table (seg082): 6 bytes per entity, byte type 1..8 (counts: 110 / 241 / 24 / 8 / 63 / 15 / 46 / 227)
  and a far pointer to the entity's type-specific record (these records are what the savegame stores, 26 to 36 bytes each).
* The record holds a handler index `k` (1..696) at a type dependent offset (type 1: +0x10, 2: +0x22, 3: +0x0A, 4: +0x12, 5: +0x14, 6/8: +0x16, 7: +0x1E).
* `Logic_call(entity, action)` calls handler `k` from two far-pointer tables (seg084 for k <= 512, seg085 above) with the action number as the only
  argument; the handler is one compiled function per entity that switches on `action` (1 = before-prehandler of the first object, 2 = the room's
  own handler, 3/4 = direct object ..., 5/6 = indirect object ..., see `Parser_perform`). So the whole game is 696 handler functions plus helpers.
* `Parser_perform(verb, object1, object2)` runs the chain: previous-room prehandler -> room handler -> verb handler -> direct object prehandler and
  handler -> indirect object prehandler and handler -> default `Parser_callActionHandler`; each step returns non-zero when it handled the command.
* Decompiler coverage of the handlers: **686 of the 696 handler functions decompile** (310 of them with gotos); the 10 failures are `adc` on memory
  (carry chains, credit arithmetic) and one call-argument-count problem.

## Generated C++ and the host layer (2026-11-30)

`reversing/gen_cpp.py` turns every decompilable function (3091 of 3434 of Gateway's) into C++ in one translation unit (`functions.cpp`, 2.3 MB,
generated into a build directory, not committed) plus `symbols.inc` (2018 data symbols), `protos.inc`, `hostfns.inc` (317 functions that are not
generated) and `segments.inc`. `src/gateway/rt.h` is the runtime those files need:

* one flat image of the original program (the relocated decoded exe loaded at paragraph 0x1000 gives exactly the database's addresses, verified), so
  `mem16(seg, off)` is `image[seg * 16 + off]` and the savegame tables point into it;
* data symbols are `Var<T>` objects (an lvalue at a fixed image address, also usable as the offset in `mem16(seg, symbol)`), stack variables are
  `Loc<T>` in an emulated stack segment, pointers are integers (near = data segment offset, far = segment << 16 | offset, tagged = stack);
* every generated function has 12 `intptr_t` parameters with default 0 (callers and callees of the decompiler output disagree on argument counts);
* functions that are not generated (DOS, BIOS, hardware, C library, memory handles, windows) are `GW_HOSTFN` templates forwarding to `hostCall(name, args)`.

Status: with `g++ -std=c++11 -fsyntax-only` the whole unit has **26 errors** (down from 14,000 at the first try); they are decompiler oddities
(asm literals such as `802h_10C4h`, one missing label, a char*/intptr_t mismatch), not design problems.

The main loop (`main`, 949..2451 of gatemain.asm) is: startup (`gatemain_start`), `show_startup`, then loop { `InputWindow_getLine` -> `Parser_parseWord`
... -> `Parser_perform` -> `Logic_call` handlers -> `Queue_processTurn` }. `main` itself does not decompile (setjmp, `di` read before set), so the next steps are:

1. implement the host layer in C++: `TextWindow_add` / `get_message` (decode the message id with `Early::Messages` and print it, the `%`-formats are the
   original's), keyboard input from the command script, file loading (`VOCAB.DAT`, `OBJECT.DAT`, string file) into the image, memory handles, and
   no-ops for sound / video / mouse;
2. write `Engine::start()` (the part of `gatemain_start` that matters) and the game loop by hand around the generated parser and handlers;
3. restore a savegame into the image (`SaveGame` + the table addresses) to start from a milestone;
4. compare the transcript with the oracle command by command.

## Status of the startup run (2026-11-30, late)

`gw_run <gatemain_decoded.exe> start` (env: `GW_GAME` game folder, `GW_STRINGS` string file, `GW_KEYS` command script, `GW_MAXCALLS` host call limit) runs the
original's `gatemain_start` on the generated code: memory manager, graphics init (stubbed to succeed), file loads and the title screen text run; the
host layer has the C library's file functions (a FILE structure per open file at 0x10F000 so the generated getc/`__filbuf` path works), keyboard from the
script, printf/TextWindow_add formatting and DOS memory (one 128 KB heap at 0xE8000). Memory map of the image: original program 0x10000..0xD5D30, stack
0xE0000..0xE7FFF, heap 0xE8000..0x107FFF, argv 0x10810, message text cache 0x109000..0x10EFFF, FILE structures 0x10F000. Addresses above 1 MB are far
pointers with segment 0xFFFF (see `farPtrFromLinear`). Build output goes to `c:\dev\legend\temp\gwgen` (git-ignored and whitelisted for the virus scanner).
Debugging a hang: start the exe in the background and `gdb -p <pid> -batch -ex "thread 1" -ex "bt 14"` shows the generated function it is in.

## Status 2026-12-01: the game plays

`gw_run <gatemain_decoded.exe> run` with a key script plays the real game on the generated code: room descriptions, `look`, `open drawer`, `take all`
(with the score notification), `examine`, `inventory`, `score` (with the account balance), movement (`e`, `n`) all print the original's text. Build with
`python c:\dev\legend\temputobuild.py` (regenerate, build, auto-exclude functions whose C++ does not compile). What is left: compare transcripts with the
oracle (DOSBox) command by command, restore savegames into the image (start from milestones), the remaining host stubs (graphics/sound/`open_file`,
`__aFlshl`, `__dos_findfirst`), walkthrough command scripts (prose walkthroughs only: walkthroughking.com/text/gateway.aspx, `HINTBOOK.TXT`), and Gateway II.

## Sound (2026-12-05): AdLib music

`src/gateway/sound.cpp` emulates what the original's sound code runs against (`gw.bat` selects sound mode 9 = AdLib): the OPL2 chip behind ports 388h/389h
(registers, two operator FM synthesis, the status/timer bits that the detection routine `sub_1CD72` tests) and the timer interrupt that drives the MIDI
sequencer (the original's INT 8 handler at 0x1CCC4: a delay counter in PIT interrupts, at 0 it calls `sub_1E7D4`, which returns the delay to the next event;
`Sound_setTimerRate` programs the PIT reload value). The driver itself (`Opl2_*`, `sub_1CD72`, `sub_1CE20`, `Opl2_loadOperatorPatch` ...) runs interpreted
(`emuAllowed`), the generated sequencer (`Sound_*`, `Midi_*`, `sub_1E7D4`) calls it as in the original.
Output: with `gw_run play` a Win32 waveOut device (`-lwinmm`); `GW_SOUNDWAV=<file>` renders the same into a WAV file in virtual time (`GW_SOUNDUS` = microseconds
per host call, default 10) - the screen and transcript comparisons are unaffected; `GW_SOUND=1` turns the real-time device on in `run` mode, `GW_NOSOUND=1` off in
`play`; `GW_SOUNDDBG=1` prints port writes and sequencer steps. The earlier register-log prototype of host_io.cpp remains for `GW_SOUNDLOG` without the emulation.
Two decompiler faults found on the way (manual fixes in gen_cpp.py): `Sound_loadAndStartTrack` lost `mov al, byte ptr [x]` low byte masks (the seek offset of the
track header), `sub_1E694` (MIDI set tempo) lost the shifts of the three tempo bytes and called `sub_1E312` with the pushed `cs` as an extra argument, and
`sub_1E60C` filled a stack buffer through `[si]` with DS (the port's stack segment is separate).
Digitized effects (.RS, checked on all 31 files of the game): every file is exactly one chunk: `"STEVE"`, version 2, +6 the timer divisor (72 = 0x48), +7 the byte
count (word), 2 zero bytes and a fixed 21 byte preamble up to the 32 byte header; then the samples (1 .. divisor-4 = the pulse width loaded into the speaker's timer
channel, silence about 31..36), the last byte 0 ends. So it is unsigned PCM of about 6 bits at 1193182 / 72 = 16572 Hz - not the 8-11 kHz headerless raw data one finds
described for RealSound. For ScummVM: skip 32 bytes, stop at the 0, `(v - 34.5) * 255 / 67 + 128` as unsigned 8 bit at 16572 Hz (a raw audio stream). `src/tools/rs2wav.py`
converts a file (and prints the header fields with `--info`). `Stream_loadFile("zap.rs")` reads the file and `Stream_processChunk` (hand written, never generated) plays
it; the port's host version converts the counts the same way and mixes them into the output (`GW_FXTEST=<file.RS>` queues one file in a WAV run). The original only starts
an effect while no music track is active (`word_C8582` bit 0x40), so with the AdLib music they are rare.
Not done: the Sound Blaster / PC speaker hardware paths themselves (`Stream_selectHandler` stays a stub), the volume/mute keys check, listening tests (the WAV was checked by
spectrum/level only; the OPL2 envelope/KSL constants are approximations).

## Gateway II groundwork (2026-12-05)

* `gateway2/ida_scripts/symbols.tsv` / `segments.tsv` (from `dump_symbols.py`, run on a copy of homemain.idb in temp so the tracked idb stays untouched) are the inputs of
  `gen_cpp.py --asm ../../gateway2/homemain.asm --syms ../../gateway2/ida_scripts <out dir>`: 2650 functions, 1296 data symbols; `g++ -fsyntax-only` reports 16
  errors in a handful of functions (`p` undeclared in 12 places, a `Var` called like a function, `802h_10C4h`-style literals, `arg_0_`) which the exclusion list of
  `build_gen.sh` would drop.
* The decompiler wrapper now understands a direct address behind a segment override (`mov al, es:3AC8h`, the older compiler's code): `main` of Gateway II
  decompiles. Its first call `thunk_sub_601C8(argv, envp)` is the counterpart of `gatemain_start`; the data segment is `A510` (Gateway: `C7F2`) and the image is
  smaller (ends near 0xB0840).
* What the host layer still hard-codes for Gateway: `kDataSeg` (rt.h), the overlay data segment table of image.cpp (`kDataSegments`, found by hand per game), the
  addresses and function names in host.cpp (`sub_14111`, `Logics_getLogicHandlerBit`, `word_CBB0E`, the sound timer words ...) and gw_run.cpp (`gatemain_start`,
  `Parser_parseWord`, `seg_D125C`). Compiling host.cpp / gw_run.cpp against the Gateway II output gives 8 + 9 errors, all of that kind: the next step is to move these
  constants into a per-game header chosen by a define.

## Gateway II: first run into the game (2027-01-02)

Build: `GW_DEFS=-DGW_GAME2 build_gen.sh <dir> --asm <gateway2>/homemain.asm --syms <gateway2>/ida_scripts --exclude reversing/excluded_functions_g2.txt`.

How the original starts (what the port has to stand in for): `HOME.EXE` is loader and introduction in one. It shows the intro in 320x200 with 256 colours, sets video mode 12h
(640x480, 16 colours; `MODE=VGA` in LEGEND.INI) and runs `HOMEMAIN.EXE 0 258 9 2 816 -1 5 544 C:\ C:\` (found by putting a stub HOMEMAIN.EXE that writes its command line
into a copy of the game folder). HOMEMAIN itself never sets the video mode: bit 7 of its mode argument says it is already set.

Differences from Gateway that mattered:

* The compiler is older: arguments are removed with `pop bx` / `pop cx` (also shared between paths), and `mov sp, bp` may follow a call only after some register moves. Both
  are handled in `gw_decomp_setup.py` / `gw_patches.py`; without the second, `sprintf` lost its last arguments (Gateway had one such call too, in `sub_48657`).
* The C runtime is a different version. Several names BinDiff carried over are wrong (`_strcpy` is something else; `strcpy` is `sub_1A372`), so the runtime functions the
  host replaces are registered under their real Gateway II addresses (`host.cpp` / `host_io.cpp`, `#ifdef GW_GAME2`).
* The handle manager (seg036) works in 16-bit paragraphs and needs conventional memory; the host allocator replaces it, as for Gateway. The start-up memory check
  (`sub_5FF5C`) is dropped from the generated code.
* Everything that is neither generated nor hosted runs in the interpreter (Gateway II has no readable rewrites yet).
* `SS == DS` in the original, and interpreted code takes near pointers to locals for data segment offsets: the port's stack is at the top of the data segment.
* The hand-written assembly (video library, graphics library, picture decoder) has to be excluded from generation as whole address ranges; a generated function calls another
  generated function directly, so forcing the interpreter at run time is not enough.
* The flattening left the words that hold the overlays' data segments pointing at resident code or at empty segments (`kDataSegments` in `image.cpp`). The data of a module is
  often at the end of its code segment.
* Files are opened as `C:\NAME`; the host drops the folder.
* `HOME.EXE` also loads the 16 attribute registers with 0..15 (colour n is DAC entry n) before it runs the game; the BIOS default of mode 12h does not.
* The `fseek` that BinDiff named is the DOS seek wrapper (handle, origin, offset).
* Room descriptions and other handlers are reached only through tables and have no function in the disassembly: an indirect call to such an address runs in the interpreter.
* Decompiler faults that the older compiler's code brought out, fixed in `gw_decomp_setup.py` / `gen_cpp.py`: a zero test after an 8-bit `inc` compared with 0xFFFF (ROM font text
  was never drawn); a far pointer stored in a local one word at a time was lost; a far callback passed as an argument was called with its offset alone; the inlined `strlen` /
  `strcpy` / `strcat` on a far pointer argument read from the data segment; `x - y == 0xFFFF` was not a 16-bit comparison (the noun list came out empty).

## Extracting the data of the executable (2026-12-05)

`src/tools/gw_extract.cpp` (`gw_extract <gatemain_decoded.exe> <ida_scripts/segments.tsv> <folder> [--all]`) loads the decoded executable the way the port does (relocations and
the fixes of the flattening problems of image.cpp are applied) and writes every segment that is not code, plus the 14 code segments the generated functions read as data (string
constants and tables between instructions: the list `kCodeUsedAsData`, found by scanning the generated code for `SEG(seg...)`), as `<segment>.bin` with a manifest `segments.txt`
(`name paragraph size class file`): 112 files, 305094 bytes. A byte of a segment file at offset X is the byte at `SEG(name):X` of the generated code. Each game gets its own
tool (the segments and patches differ); a ScummVM `devtools/create_legend` would run it per game and zip the folders into `legend.dat`.

Test that the files suffice: `GW_DATAONLY=<folder>,<segments.tsv>` makes gw_run overwrite every code segment that is not in the folder and holds no interpreted routine (the
`emuTable` functions and the forced ranges: the graphics library, the picture decoder) with 0xCC before running. The first Gateway walkthrough walk (63 commands) and the whole
gfx4 screenshot walk (302 screens) are identical with 94 code segments wiped. What still reads code bytes is the interpreter: the graphics library, the picture decoder, the
sound drivers; they have to become C++ before ScummVM (the data of these routines, e.g. the palette and pattern tables inside them, then moves into the data files too).

## The interpreter is replaced by C++ (2026-12-08)

The hand written assembly of the original (the graphics library 0x2A4E0..0x2D100, the picture decoder, the EGA/VGA initialisation, the save/restore dialog, the CommNet
screen and the AdLib driver) no longer runs in the 8086 interpreter of `cpu86.cpp`. `reversing/asm2cpp.py` decodes the same machine code (from the loaded image,
`GW_IMAGEOUT=<file> gw_extract ...`) and writes `emu_trans.cpp`: one C++ function per routine, every instruction executed with the interpreter's own helpers
(`src/gateway/cpu86_ops.h`: registers, flags, memory access, string instructions, shifts, mul/div), so the effect is the same instruction for instruction. Calls go through
`callNear`/`callFar` (bridge to generated and host functions, else the translated routine; the interpreter remains as a fallback for code that was not translated),
the stack is the emulated one (routines that share frames with callees or tail jump with a live frame work unchanged), `ret` pops the return address and returns from the
C++ function. `reversing/emu_entries.txt` lists the entry points (the routines of the emulation table in the interpreted ranges plus the entries found by running with
`GW_EMUCOV=<file>`, which records every instruction and call target the interpreter executes). `src/tools/build_gen.sh` runs the whole chain; the generated file is not
committed (like functions.cpp). `GW_NOTRANS=1` runs everything in the interpreter again.

Check that the translation computes what the interpreter computes (`GW_EMUHASH=<file>` writes one line per call of an interpreted routine with registers, flags and a hash of
every memory and port write of the routines - the stack is left out, it holds uninitialised words of the generated code's unused arguments):
* gfx4 screenshot walk (302 screens): the traces of both modes are identical (20404 calls), all 302 screenshots are byte identical, the translated run executes no
  interpreted instruction at all (`GW_EMUCOV` shows no `I` line).
* World 4 walk (p7) with the AdLib emulation on: 110881 calls, the traces, the rendered WAV file and the transcript are identical, again without any interpreted instruction.
Not covered by these runs: routines that nothing called (other video modes of the graphics library - CGA, Hercules, EGA variants, reachable only through the mode tables -,
the PC speaker / Sound Blaster paths). They stay interpreted until entries for them are added (run with the mode forced, `GW_FORCEVIDEO`, and add the `E` lines).

What is left before ScummVM: the output is a register level transliteration, correct but not readable. Each routine can now be rewritten as proper C++ one at a time
(e.g. the picture decoder helpers, `Surface_draw` and the fills) with the translated routine as the oracle: run both on the same state and compare with the traces above.
The data that these routines carry in the code segments (palette and pattern tables) is read through the same memory and goes into the data files with them.

### Readable rewrites (started 2026-12-08)

`src/gateway/rewrite.cpp` holds the routines that were rewritten by hand as proper C++ (`kRewriteTable`: entry address, adapter, the registers that count as results,
the scratch memory the original uses as work area). An adapter is entered like a translated routine (arguments on the emulated stack, return address on top), reads
its arguments, calls the readable code and sets the results; `transLookup` prefers it over the translation. The readable code itself has no connection to the
emulated machine (`dcl.h`/`dcl.cpp`: sources and sinks as small interfaces), so an engine can use it as it is.

Comparison with the translation: `GW_NOREWRITE=1` runs the translated routine, the default runs the rewrite; the `GW_EMUHASH` traces then list only the declared
result registers and leave out the writes into the scratch range (`g_hashSkipLo/Len`), everything else - the data that the callbacks write, the return values, the
stack pointer - must be identical (`GW_REWRITELOG=1` shows that a rewrite runs).
* `PictureDecoder_decode` (0x2142A .. 0x218A7: the PKWARE DCL "implode" decoder with its table builders and bit reader, `dclExplode`): the gfx4 walk (36 pictures,
  23008 traced calls) gives identical traces, 302 identical screenshots, identical WAV and transcript.
* The front end of the graphics library (`screen.h`/`screen.cpp`: `Screen_fillRect` 0x2CDCE, `Screen_drawLine` 0x2C696, the pixel routine 0x2C1BC) works on a plain `ScreenState`
  struct and a `ScreenDriver` interface (line, pixel, fill patterns); `rewrite.cpp` implements the driver by calling the translated per-mode routines and keeps the state
  (DS:2CEE) in step with the emulated memory. The traces do not hash the state block write by write (the rewrite stores it in one go) but compare its bytes at the end of every
  call (`rewriteStateRange`). gfx4 walk (23008 calls, 302 screenshots, WAV, transcript) and the World 4 walk p7 (110881 calls, WAV, transcript) are identical.
  Left below it: Screen_dispatchSpanFill (clipping, driver choice, Bresenham line with the pattern bits) and the per-video-mode routines; they share the stack frame of
  dispatchSpanFill through tail jumps, so they go together, and a readable version cannot reproduce the original's EGA port write sequence - they will be compared by pixels.
* Screen_dispatchSpanFill (0x2C6D1: Cohen-Sutherland clipping, driver choice, the line made of single pixels with the rotating 16 bit pattern, and the fast line of the EGA
  modes, sub_2CB40, as a Bresenham on a `PlanarRaster`) is readable C++ in `screen.cpp` too. A video mode it does not know (other fast routines, or a graphics controller
  in an unusual state) is handed to the translated routine. Since the readable line cannot reproduce the original's port writes, the traces of this step use
  `GW_EMUHASHVIDEO=1` (video memory and the graphics controller registers are hashed after every call instead of every write) and `GW_EMULOGMASK=0x81` (only ax and sp
  of calls that are not rewritten: the original leaves bx/cx/dx behind that nobody uses). gfx4 walk (23211 calls, 302 screenshots, WAV, transcript) and p7 (110881 calls,
  WAV, transcript) are identical; `GW_REWRITELOG=1` shows which paths ran (planar lines, pixels through the translated driver, clipping, the fallback in p7).
  Left: the per-mode drivers themselves (pixel routines such as sub_2C28E, the CGA/Hercules/other fast routines, the surface/blit routines).
* The EGA pixel routines (sub_2C28E for the 640 x 350 modes, sub_2C341 for the 800 pixel wide one) are the same `PlanarRaster::pixel` (template `planarPlotRoutine`).
* `Surface_draw` (0x2AD0E; `blit.h`/`blit.cpp`): pictures on the EGA screen. `planSurfaceDraw` works out the clipping at the right and bottom edge, `blitPlanar` moves the
  four source rows of a scanline (or the one row of a one bit picture) bit-shifted into the planes with a `PlanarTarget::combine(offset, bitMask, planeMask, data, function)`.
  Other video modes and an unusual graphics controller state go to the translated routine. Picture data may cross the 1 MB limit (the offsets wrap around to the start of the
  memory, as the translated routine does): `rewrite.cpp` copies such a 64K window. `GW_SELFTEST=1` draws 400 random pictures (small, shifted, partial last byte, one bit,
  full screen) with the translated and the readable blit at the first call and reports differences (`GW_SELFTEST_DETAIL=1`: how many bytes and where).
  Other debug aids: `GW_EMUDUMPAT=<call number>` + `GW_EMUDUMPFILE` dump the video planes after that call; `GW_REWRITELOG=1` logs the parameters of every Surface_draw.
* The text window scroller sub_23162 (`scroll.h`/`scroll.cpp`: a rectangle moves up by some pixel rows and the freed rows are cleared; layouts CGA with two banks, EGA 80 or
  100 bytes per row through the latches, 320 pixels per row) works on a `ScrollTarget`; `GW_SELFTEST=1` scrolls 300 random rectangles of random video memory in every
  layout through both versions and compares video memory, controller registers and the hash of all writes. (In adapters read all arguments before the first `push`:
  `farArg` is relative to the current stack pointer; self tests call routines with `callRoutine(ea)`, not with a guessed segment:offset.)
* `Video_ClearScreen` (0x2AB1C): the EGA modes' clear (map mask, write mode 2, latch copy) is `hwPlanarFill` in hw.cpp (all planes of a page with a colour; the registers and
  latches end as the original leaves them); other modes and an unusual controller state use the translated routine.
* `Screen_setEGAPalette` (0x22AFC; `palette.h`/`palette.cpp`): the colour list (EGA bytes, three bytes per colour, or the grey ramp of a monochrome display) becomes DAC
  component writes or attribute register writes on a `PaletteHardware`; the walks only use "type 2, DAC", so `GW_SELFTEST=1` loads 300 random palettes (every type, with and
  without DAC, monochrome or not) through both versions and compares the hash of all port writes.
* The AdLib driver's register level (0x1CAF6 .. 0x1D492; `opl2.h`/`opl2.cpp`, `Opl2Driver` on an `Opl2Host` interface): register write with the chip's delay reads (6 + 35 status
  reads), detection, reset, rhythm mode, waveform select, master volume, depths, loading and programming of the 18 operator patches. The state stays in the emulated data
  segment (the generated sound code shares it), so the host reads and writes it directly. Two pitfalls: (1) in `GW_SOUNDWAV` mode the sound's virtual time counts host calls
  (`soundPoll` in `hostCall`), and the original's generated child routines (setNoteSelect, feedback, attack/decay, sustain/release, modulation flags, waveform, rhythm
  register) call `Opl2_writeRegister` as a host call, so the readable code writes through `Opl2Host::callWriteRegister` (a real `hostCall`) in exactly those places or the WAV
  drifts; (2) the call trace of nested rewrites differs in structure, so `GW_EMUHASHOUTER=1` lists only the outermost emulated call (`ab2.sh` sets it).
  `GW_SELFTEST=1` runs all 12 routines from random driver variables, patch tables and arguments (720 trials) and compares the hash of the chip's port traffic
  (`g_oplTraffic`: writes and the number of status reads) and the memory of the driver. `GW_REWRITESKIP=<hex ea list>` switches single rewrites off to find which one
  makes a difference.
* `Image_allocateSurface` (0x2BCA5) and `Memory_Release` (0x2BD18) are readable wrappers in `rewrite.cpp` (`callWithWords` calls the original's helpers - picture size, block
  allocation, record set-up, block free - and leaves the stack as it was): too large a picture or no memory gives -26, a record without the 0xCA00 signature -28, a freed
  record is wiped with 0xFF. gfx4 and p7 (99 and 77 calls) are identical.
* `init_graphics` (0x2262E): the readable version (`initGraphicsDisplay` in `rewrite.cpp`) asks the hardware (BIOS equipment data, EGA kind), checks the mode against the
  adapter and monitor limit tables, sets the BIOS mode and the driver, copies the mode's geometry from the five tables into the display variables and sets the clip window.
  `GW_SELFTEST=1` runs modes -1..5 through both versions and compares result, all memory (except the dead stack), video state and port hash; on the emulated machine only
  one adapter type exists, so the other adapter/monitor combinations are untested. gfx4 and p7 identical.
* `sub_170F6(mode)` (0x170F6, `MenuRefresh` in `rewrite.cpp`): the item list of a text menu window. Per window tables (DS:B1D4..B20A: entry size, text length, rows, first item,
  selected item, far pointer to the items, focus item, item count, flags) say what to show; the routine redraws what changed since the last call (DS:8832/8834/8836: window,
  first item, selected item): the previously selected item plainly, the selected item (highlighted in mode 1), or all rows when the window or first item changed, and then the
  dashed frame of the focus item (colour 0 erase, pattern 0xF0F0 in colour 15, pattern restored). An item's text is either the characters in the table (first word 0xFFFF) or a
  list of string numbers joined by a separator. The original's stack frame is kept (the mouse routine writes the window origin onto it). gfx4 (465 calls) and p7 (9 calls) are
  identical; `GW_REWRITELOG=1` shows the paths: the walks reach "all rows", "selection redraw (mode 0)" and "focus frame" only - the plain redraw of the old selection and the
  highlighted print (mode 1) are untested.
* The C library routines the asm code calls (`_strcpy`, `_strcat`, `_strcmp`, `_strlwr`, `_memset` with its huge-pointer segment crossing, the compiler's long shift helper) are
  readable C++ on a `FarPtr` (offsets wrap within the segment). `GW_SELFTEST=1` runs 600 random calls (wrapping offsets, a memset across a segment end) through both versions;
  gfx4 and p7 identical.
* Goal since 2026-12-10: the decoded executable must not be needed any more (build: the asm translation reads its code bytes; run time: the memory image). All translated
  routines get rewritten, the data segments come from `gw_extract` (-> legend.dat).
* The video helpers of init_graphics (video table entries, BIOS mode, display detection through int 10h and the 6845/VGA registers, picture address and size, retrace wait, VGA
  attribute palette) are readable C++; `GW_SELFTEST=1` runs 137 cases through both versions (registers, memory, video state, port writes). `GW_TRANSCOV=<file>` lists the translated
  routines that actually run (what still has to be rewritten for a given walk).
- Screen library tables and state: the routine tables of the video modes (clear, draw, read), the driver table, clip/line-style/move setters, the clipping test and the register-convention pixel address routines are readable C++ in `rewrite_screen.inc`; `GW_SELFTEST=1` compares 217 cases with the translated routines. Translated routines that really run are listed with `GW_TRANSCOV=<file>`.
- Picture surfaces: the picture record builder, Video_ClearScreen, Surface_draw2 (read back), the Surface_draw front end with the CGA and linear drivers, the picture-to-picture copy with a function, the line clipper and the 320 pixel wide plot are readable C++ in `rewrite_surface.inc` and `rewrite_drivers.inc`; `GW_SELFTEST=1` compares about 2300 cases with the translated routines (memory writes included).
- The two big overlay routines are readable C++ as well: `Commset_show` (the CommNet menu, credits, code entry, item lists) in `rewrite_commset.inc` and `prompt_for_filename` (the save/restore file prompt) in `rewrite_prompt.inc`.  They are verified by A/B runs of the walks that use them (call traces, screenshots, WAV, transcript identical).  Every routine of the original now has a readable version; what is left is to stop generating the translated copies and to load the data tables from `gw_extract` output instead of the decoded exe.
- Data-only test of the whole port (2026-12-12): `GW_DATAONLY=<gw_extract folder>,<segments.tsv> GW_DATAONLY_ALL=1` wipes every code segment that is not in the extract folder, the ones that held translated or interpreted routines included (`GW_DATAONLY_LIST=1` prints the candidates, `GW_DATAONLY_RANGE=lo,hi` wipes only some).  With 16 code segments kept as data (`kCodeUsedAsData` of `gw_extract.cpp`: seg030 and seg045 are new: the video tables of the screen library and the tables of the window library) the walks gw1, gwf1, gwm1, p3, p4, p5, p6, p7, w1, full and the screenshot walk gfx4 give identical call traces (including video hashes), WAV and transcripts.  The same walks also give identical results with a binary that has no translated routines at all (an empty `kTransTable`): `build_gen.sh` therefore no longer runs `asm2cpp.py` unless `GW_TRANS=1` is set (the translation stays as the reference for the A/B runs and `GW_SELFTEST`; Gateway II still uses the interpreter). The video modes the readable drawing code does not know (`drawWithTranslation` in rewrite.cpp) stop the port with a message instead of running a translation; the port reports a VGA card, so the game never selects them. `GW_LISTMISSING=1 gw_run ...` lists translated routines that have no readable version (none that are not generated functions). `gw_run <gw_extract folder> run` (and `loadImageFromFolder` in image.cpp) starts from the extracted data files alone (with `GW_GAME` naming the game files): the 11 walks and gfx4 are identical with a binary that has no translated routines, started from the folder, i.e. neither the decoded executable nor asm2cpp is needed any more. What is left for a ScummVM engine: pack the folder into `legend.dat` (create_legend), load it through ScummVM's file API, and the front end (SDL2/ScummVM graphics and sound in place of Win32).

## The introduction (2026-12-13)

`GATE.EXE` is a small launcher: it shows the title and the story pages of the introduction, then starts `GATEMAIN.EXE` with the video/sound settings as arguments. Both
programs hold the same library (pictures, fonts, palettes, screen), so the port runs the introduction on the library routines of the game image and writes out only what is
GATE.EXE's own (`src/tools/gw_intro.inc`, included by `gw_run.cpp`; the names of the originals are in the comments): `show_intro` (the script), `show_text_dialog` and
`sub_104BB` (the word wrap of the grey story boxes), `sub_102B8` (Esc / right button leaves, the first other key brings up the hint line), `delay`, `sub_103E2` (a picture
fades in from black), `show_legend_title`, `sub_11092` / `sub_110ED` (the lines of the title picture fade in). The story text and the hint line are not in the program: they are
read at run time from the strings in the data segment of the player's `GATE.EXE` (the hint line "Press <Esc> ..." followed by the 18 pages).

* `gw_run <extract folder> play`: the introduction first (`GW_NOINTRO=1` leaves it out), then the game from a freshly loaded image (what DOS does for the EXEC of
  GATEMAIN.EXE). `run` plays it with `GW_INTRO=1` (and without a save file, as the image is reloaded).
* `GW_INTRO_SHOTS=<folder>` saves the screen at the main steps (a picture drawn, a page, before its pause) as `introNNN.ppm`. Against the oracle's screenshots of the original
  intro (GATE.EXE run in DOSBox, one screenshot per key) all 18 pages are pixel-identical (colour differences of the DAC rounding only), and the game screen after Esc is identical to
  the one of a normal start.
* Music: `sub_18E06` of GATE.EXE is the same routine as the game's `Sound_loadAndStartTrack` (the sound variables sit 0x9E350 higher in GATEMAIN); `show_intro` sets the track word to 0x401 (music file 4, track 1),
  the volume 0x7F and calls it. `startMusic` does the same after `Sound_selectDevice` with the settings the game is started with; `Sound_stopTrack` ends it when the intro does.
  Rendered with `GW_SOUNDWAV` the intro produces audio and the game after Esc sounds like a normal start (not compared against the original's recording).
* The screen between the introduction and the game: GATE.EXE switches to its first video mode (640x200), resets the palette to black, fills white and displays picture 0x103,
  which is an empty slot of GATE_001.PIC (width and height 0). So the original shows nothing there - the screen stays black while GATEMAIN.EXE loads, and the next thing seen is the
  game's own `PartTitle_Show` ("PART 1 / GATEWAY PROSPECTOR", red on black; checked in the oracle, which shows it immediately after Esc). The port leaves the screen black after the
  fade out and goes on to the game, which draws the same splash.

* Found by playing (2026-12-13): after the introduction the game asked for more RAM ("This game needs another N bytes") because the host heap was not reset when the image was loaded
  again (`GW::resetHeap`, called after the reload). The start-up memory check itself (`sub_65927`) is gone: `gen_cpp.py` drops its call from `gatemain_start` (MANUAL_FIXES), the
  port always has the memory. The Help screen (HelpScreen_Show) printed garbage because the segment word at 0xD11AE named seg130 instead of seg132, which holds the table of
  help lines (`image.cpp`, kDataSegments); an extract folder made before this fix has to be written again with `gw_extract`.
* `play` has no limit on host calls (`GW_MAXCALLS=0`, set by `gw_run`): the limit of 5,000,000 calls guards the test runs, but a player waiting for a key (or a timed wait that polls `_ftime`)
  makes that many calls within minutes and the port stopped with "call limit reached".
* The mouse of the front end is reported in the 640x480 pixels of the window picture; the program asks for another range in some video modes (the ship console: INT 33h 8 sets 0..199 while 400 lines are shown), so `host_io.cpp` scales
  the positions, clicks and movements into the range the program set (and back for "set position"). The scripted mouse of the headless runs already worked in that range, which is why the walks did not show the problem.
* The launch cutscene of the ship console (the station exterior, then the ship leaving) stood still: the game's `_clock` subtracts a base (the words at 0xCB7B6..BB) that the C library's startup code
  leaves behind, and that code is not run here, so the clock started at the time since 1970 modulo 2^32, which the delay loops compare as a signed long (negative half of the time). The interactive
  `io_ftime` now keeps one consistent, never decreasing time and sets the base on its first call (headless runs with `GW_TIME` keep the virtual clock and are unchanged).
* Debugging the real window: `GW_TRACE_FN=1` with `GW_TRACE_FN_QUIET=1` (leaves out the polling functions), `GW_TRACE_FN_CLICKS=n` (starts after the n-th mouse press) and `GW_TRACE_FN_SKIP=n`.
