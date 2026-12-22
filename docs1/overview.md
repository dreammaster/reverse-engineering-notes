# Yendorian Tales Book I, Chapter 1 — overview / session log

Append-only: correct a stale entry with a new dated note, not a silent rewrite.

## 2026-10-22 — IDA databases created for every executable

### The game directory

`yendor1/game/` is a full install of the shareware Chapter 1 (EGA and SVGA
video drivers present). Unlike Chapters 2/3, which are a single large `SW.EXE`,
Chapter 1 is a set of **20 separate programs**: a small `SW.EXE` launcher and
`PROG0.EXE` … `PROG18.EXE` (plus `INSTALL.EXE` and two video drivers — 23
inputs in all), which are presumably chained/exec'd by `SW.EXE`
(not yet traced — that is the first thing to establish). Data files:
`WORLD.DAT`, `TOWN.DAT`, `MINE.DAT` (256 KB each), `FILE00`–`FILE06`
`.16`/`.PAL` (16-colour graphics + palettes), `CURRGAME/` and `SAVEGAME.A/`
(`AREA.DAT`, `NPC.DAT`, `PARTY.DAT`, and `BATPIC.DAT` in CURRGAME), and the
video drivers `VID16.DRV` / `VIDP16.DRV`. `YENDOR1.TXT` and `REGISTER.TXT` are
the shareware readme / order form.

### Databases

One IDA database per executable, named by the lower-cased stem and kept
directly under `yendor1/` (`sw.idb`, `prog4.idb`, …). Every input except
`VIDP16.DRV` is a 16-bit MS-DOS MZ executable and was loaded with IDA 8.3's
default DOS EXE loader. Function counts are `proc` lines in the freshly
generated listing — nothing has been named or analysed yet, so treat them as
rough.

| Program | Size (bytes) | Funcs | Notes |
|---|---:|---:|---|
| `SW.EXE` | 15,217 | 43 | main startup executable |
| `INSTALL.EXE` | 12,953 | 56 | installer |
| `PROG0.EXE` | 6,120 | 12 | |
| `PROG1.EXE` | 13,676 | 50 | |
| `PROG2.EXE` | 14,598 | 53 | |
| `PROG3.EXE` | 11,128 | 37 | |
| `PROG4.EXE` | 99,387 | 300 | largest program |
| `PROG5.EXE` | 35,685 | 88 | |
| `PROG6.EXE` | 12,480 | 47 | |
| `PROG7.EXE` | 25,423 | 57 | |
| `PROG8.EXE` | 54,287 | 102 | |
| `PROG9.EXE` | 53,627 | 106 | |
| `PROG10.EXE` | 90,624 | 204 | |
| `PROG11.EXE` | 54,181 | 109 | |
| `PROG12.EXE` | 55,030 | 44 | few functions for its size — mostly data? |
| `PROG13.EXE` | 58,490 | 44 | ditto (12–14 look like siblings) |
| `PROG14.EXE` | 64,136 | 44 | ditto |
| `PROG15.EXE` | 45,639 | 106 | |
| `PROG16.EXE` | 12,972 | 58 | |
| `PROG17.EXE` | 12,208 | 43 | |
| `PROG18.EXE` | 15,814 | 56 | |
| `VID16.DRV` | 6,695 | 15 | video driver; MZ format |
| `VIDP16.DRV` | 817 | 1 | flat code blob, see below |

`SW.EXE`'s own database: entry `1000:0` (`start`), md5
`a5faa33223e3db48efd0866b0cf3b18d`, 21 segments (IDA splits an MZ file into
one segment per relocation target), 43 functions, 1 named (`start`).

**`VIDP16.DRV` is not an MZ file.** It begins `E9 C5 02` (`jmp 02C8h`) with no
header at all; IDA's default loader guesses "MS-DOS SYS-file (device driver)"
and annotates it with bogus Strategy/Interrupt routine labels. It is loaded
with the Binary loader instead (16-bit x86, base 0), and
`ida_scripts/seed_vidp16.py` marks the entry code at offset 0.

### Pipeline (`yendor1/ida_scripts/`)

Derived from the `yendor2`/`yendor3` pipeline, with the database name made a
parameter since there are 23 inputs. Run from inside `ida_scripts/` with the
PowerShell tool (IDA 8.3 at `C:\Program Files\IDA Pro 8.3\idat.exe`):

- `create_idb.ps1 <EXE>` / `-All` [`-Force`] — builds the database from
  `game\<EXE>` in one `idat.exe` pass (`-c -o`), then exports `<name>.asm` and
  `<name>.idc`. Refuses to overwrite an existing `.idb` without `-Force`, since
  a database with renames in it is the real work product. Non-MZ inputs get the
  Binary loader automatically.
- `run_ida_script.ps1 <name> <script.py> [-NoExport]` — runs a script headlessly
  against `yendor1\<name>.idb`, then re-exports. `-NoExport` is **not** a dry
  run (same caveat as the other games).
- `batch_run_and_export.py` — the driver; logs to the (gitignored)
  `batch_run_and_export.log`.
- `identify.py` — read-only report; `export_only.py` — no-op target used for the
  initial build; `seed_vidp16.py` — see above.

Nothing in `yendor1/game/` is modified: the databases are written under
`yendor1/`, and `yendor1/game/` is gitignored along with `*.idb`.

### Next

1. Disassemble `SW.EXE` properly (43 functions): establish how it launches the
   `PROGn.EXE` programs (DOS `exec`/overlay, command-line, shared memory?).
2. Identify what each `PROGn.EXE` is (title, town, mine, combat, …) from its
   strings, then name functions per program.
3. Decode the data files (`WORLD.DAT`/`TOWN.DAT`/`MINE.DAT`, `.16`/`.PAL`,
   `CURRGAME` records).

## 2026-10-22/23 — analysis, video layer and emulator

- **Analysis (see `video-api.md`, `program-graph.md`, `file-formats.md`, `strategy.md`):** the `INT 62h` driver ABI is
  documented and every call site in all programs is labelled; the program graph and the parameter-block/handle
  inheritance protocol are recorded; ~1,100 of 1,700 functions are copies of one shared runtime (names propagated with
  `shared_names.json`).
- **`src1/` C++ code:** `Yendor1::Shared`, `Data` (tiles, palettes) and `Vid` (a software EGA transliteration of the driver),
  plus an SDL2 host and tools (`tilesheet`, `vidshot`, `tilebrowser`).
- **`yemu` (src1/tools/yemu):** an 8086 + planar EGA + DOS/BIOS/mouse emulator that runs the original executables on a
  scratch copy of the game directory. The real `VID16.DRV` and `VIDP16.DRV` run inside it as TSRs, so its screen captures are
  what the original produces. `SW.EXE` boots through `PROG0`, the startup message, `PROG1` (logo, title) and `PROG2`.
  Needed DOS details: names are cut to 8.3 (`PARTY.DAT$` opens `PARTY.DAT`), the whole 128-byte command tail is copied to the
  child's PSP, children inherit the first 20 handles, `INT 21h/67h` raises the handle limit, TSR exit keeps memory.
  Usage: `yemu <gameDir> SW.EXE --fonts <dir> --script steps.txt --out <dir>` (script: `wait`, `key`, `ext`, `text`, `move`,
  `moveto`, `click`, `shot`, `quit`; 1 virtual second = 3M instructions). Run it from PowerShell (Git bash cannot find
  the MinGW DLLs and exits 127). Fonts: the BIOS ROM fonts are not game files; `src1/tools/fon2raw.py` makes stand-ins.
- **Verification of `Vid`:** `yemu --compare` runs `Yendor1::Vid::Video` in lockstep with the real driver: at every `INT 62h` the
  emulated state is copied into `Video`, the call is made on both, and EGA planes, displayed page, the context block, image
  buffers and the cursor store are diffed. Over a run through the startup message, the intro, the title screen and the
  prologue (~232,000 calls, 22 functions: pixels, rects, text, image get/put, tile copies, page flips, wipes, mouse
  show/hide/refresh/bounds/position) there are **zero** differences. Not yet exercised by any run: the scroll calls (`0Eh`–`11h`),
  `13h` keyed copy, lines (`05h` only 270 calls, all matched) at other slopes, the `15h`/`17h`/`20h`/`21h` wipes.

## 2026-10-23 — PROG1 and the Sw shell reimplemented and verified

`src/prog1` (the intro/credits program) and `src1/sw` (the shell up to its PROG3/PROG4 dispatch loops) are C++ transliterations
of the disassembly, with shared furniture in `src1/shared` (`Runtime`: file records, input polling, strings, tile draw;
`Ui`: book frame, icon bar and its click handling, the pixel dissolve). Texts are read from the original executables at run
time (`data/ExeImage`), not copied into source.

**How each is verified (the workflow to repeat for every further program):**
1. `yemu <game> SW.EXE --fonts src1/fonts --script steps.txt --dump <ref> --log62 <ref>/trace.txt` runs the original and writes, per
   program start/end, a snapshot (`NN_PROG_start.ydmp`: parameter block, driver context, cursor store, EGA planes) and one trace
   line per `INT 62h` call with the context fields it reads and a hash of any image drawn. Scripts need absolute `moveto`, `click`,
   `key`, `wait`, `shot`. Variants of the game directory (e.g. `PARTY.DAT` byte 25h = 1 or 2) reach other program modes.
2. A test (`tests/test_prog1.cpp`, `tests/test_sw.cpp`) starts the C++ code from the start snapshot (or, for the shell, from a fresh
   machine) and compares every driver call with the trace (`tests/TraceCompare.h`: AL and the drawing colour are masked where the call
   does not read them; the random-order dissolve is compared as an unordered set; trailing mouse refreshes caused by scripted
   movement are ignored) and the final EGA planes with the end/next-start snapshot. Tests skip when the env variables
   (`YENDOR1_REF_DIR`, `YENDOR1_REF2_DIR`, `YENDOR1_REFS1_DIR`, `YENDOR1_REFS2_DIR`) or the game files are absent.

**Results:** PROG1 modes 0/1/2/3 match the original over 223,682 / 223,089 / 595 / 115 calls (modes 0, 1, 3 also compare final video
memory byte for byte); the shell from a fresh machine up to the first program not yet ported matches over 224,845 (new game, to
PROG2), 224,252 (state 1, to PROG3) and 1,277 (state 2, to PROG3) calls, with identical video memory at the hand-over.

**Notes found on the way:** the game's random generator (shared_9c11a6) has short cycles (15, 17, 34, 360, 389, 1023 values), so an
unlucky time seed traps the dissolve for a while. **Correction (PROG2):** the original is not stuck for ever -- the retry counter in
`shared_1f8a83` (`ds:1C76h`, starting at FDA6h) wraps after 602 failed draws and the code next to it (`mov cs:word_134CC, 0`) clears the
generator's seed (that word *is* the seed, DS:1C5Ch), so the next draw is seeded from the DOS clock again. The port does the same
(`Shared::BookUi::random`, `System::dosClock()`). `PROG0` is treated as a no-op
success for now. Unverified (no reference run yet): the shell's end path (`showEndScreen`, PROG16/17/18 hand-overs), the PROG3/PROG4
dispatch loops (they follow the documented exit-code table), and PROG1's click-on-icon path (only the key path was exercised).

## 2026-10-23 -- PROG2 (the prologue) reimplemented and verified

`src1/prog2` is a transliteration of PROG2.EXE: five book pages with story text and animated pictures. Texts (64-byte lines at DS:0A41h,
0CC1h, 0F41h, 11C1h, 1441h) and the animation table (DS:1641h: six chains of 18-byte entries -- tile, x, y, columns, rows, delay,
counter, next, random range; the delays are loop counts multiplied by 10 on a 386-class CPU) are read from PROG2.EXE at run time
(data segment at image offset 1870h). Pages 1 and 2 leave on a timeout (20 s / 5 s on the BIOS clock) with a page curl (8 groups of 16
frames, `curlFrame`) or a pixel dissolve of 64x64-pixel cells (`pixelDissolve`, 4096 passes of 12 pixels); pages 3-5 animate until the
"More" icon is clicked (or its key, `M`, is pressed). Esc skips the whole prologue when SW passes parm_03 = 1. `shared_21818f` (the
wait-for-input routine) is now ported in full as `BookUi::input(keyMask, clickMask, flags)`; sound cues (`shared_728316`) and the
party-record preload (`shared_d2992b`) have no visible effect and are omitted.

**Verification** (`tests/test_prog2.cpp`, reference run `YENDOR1_REF2_DIR`): all 110,415 driver calls match and the final video memory is
identical. What had to be recovered from the trace because it comes from the outside world: the generator's seed (7943, found by
searching all 16-bit seeds against the first 40 dissolve passes), its state at the start of page 3 (8817, found by simulating the
animation counters against the order of draw events), and when each page's wait ended (the test delivers the click once the port has
made as many driver calls as the original had when its click arrived). The dissolve's pixel *order* depends on clock readings at each
reseed (see the correction above) and was only recovered for the first one, so only the set of pixels and not the coordinates left in
the context by the last pixel are compared. The Esc-skip path (parm_03 = 1) is not covered by a reference run.

## 2026-10-23 -- PROG3 (the book menu) reimplemented and verified

`src1/prog3`: the table of contents with its nine entries (Create, View, Remove, Assemble party members, Open book, Bookmarker, About
the Authors, Introduction, Close). Up/Down/Enter or a click choose an entry (hit boxes at DS:11EBh); the exit code is the entry
number (7 About, 8 Introduction, 9 Close -- or 1 when the game has not started yet, parm_0D != 2 --, 5 starts the game).
Entries 1-4 and 6 start PROG5 / PROG6 through the new `Shared::Launcher` interface (the child gets its own copy of the parameter block;
`Sw::Launcher` is now a typedef of it). The conditions come from record 0 of CURRGAME\PARTY.DAT: word 0 is a record count (0Ah = no
characters, more than 1Bh = no more new ones), word 26h non-zero = a party has been assembled; otherwise a boxed one-line message
("There are no players to view", ...) is shown until a key or click. "Close the book" opens the shared "are you certain" panel
(`BookUi::openConfirmPanel/closeInfoPanel`, shared_1d0ebe: it saves the bottom-right strip with vidGetImage and restores it with
vidPutImageHdr). `BookUi::drawBox` is shared_23f116. `Runtime::workDir()` tells programs where CURRGAME lives.

**Verification** (`tests/test_prog3.cpp`, script `tests/refs/prog3_menu.txt`): all 1,012 driver calls and the final video memory match for a
run that exercises the Open book / View / Remove / Assemble messages (keyboard and mouse), the Close confirmation (cancelled with Esc)
and Introduction. New test tooling: `tests/ScriptedInput.h` (an `InputScript` that plays keys and mouse moves/clicks one step per poll,
recorder, video diff, context printing); yemu now writes `# end <program>` markers to the trace and `TraceCompare::sliceAfterEnd`
reads what a parent does after a child returned. Not covered by a reference run: the child launches (entries 1-4, 6; this game has
no characters, so only Create would start PROG5), the first-launch variant (parm_03 = 0 uses the right-to-left wipe, which the
menu shown by the new-game run in `ref2` exercises only up to its first click), and exits 5 and 9.

## 2026-10-23 -- PROG6 (the Bookmarker) reimplemented and verified

`src1/prog6`: the save/restore popup (3 entries from the book menu, 4 or 5 in a running game depending on parm_03/parm_05/parm_12), with
the shared confirmation panel, Esc icon, mouse and keyboard selection (a click on an entry selects *and* activates it). Saving and
restoring are done by PROG0 (modes 2 and 3, parm_10 = byte 21h of PARTY.DAT record 0) through `Shared::Launcher`. `BookUi::drawFrame`
(shared_0bb58f) is now shared with PROG3. Not ported yet: `drawPartyStrip`, the shared character renderer PROG6 calls after a restore for
each party member (it will come with PROG5); the restore path is therefore only verified up to the PROG0 hand-over.

Verification (`tests/test_prog6.cpp`, script `tests/refs/prog6_bookmarker.txt`): two runs match call for call and in video memory (280 calls:
navigation, RESTORE?/SAVE? confirmations cancelled by key and by the Esc icon, Esc exit; 206 calls: Enter, confirm, hand-over to PROG0).

## 2026-10-23 -- PROG0 (the saved-game copier) reimplemented and verified

PROG0 never draws with the video driver (DOS text screen + files), so `src1/prog0` is verified by the files it leaves behind. It copies
CURRGAME\{PARTY,NPC,AREA}.DAT to or from SAVEGAME.<x>\ : the number of PARTY records is the first word of record 0, there are always 446
NPC records, and the number of 128-byte AREA records is the word at offset 4 of NPC record 0 (so a save whose area count is below the
file's leaves the rest of AREA.DAT as it was). Mode 1 (SW.EXE, game not begun) lists the saved games and asks for a number when there is
more than one (text via the new `System::textOut`/`readLine`, default no-ops; the DOS directory order is approximated by probing letters),
exit codes 21h (nothing saved), 20h (no party chosen), 1/3 (CURRGAME file will not open), 9/0Ah/0Bh (saved game's file will not open), FEh.
The inherited DOS handles of modes 2/3 (parm_5C, 76, 78) have no counterpart: the port opens the files itself. Note for the shell: with
PROG0 real, every start of an unfinished game overwrites CURRGAME with the saved game, as the original does (`test_sw` now supplies a
SAVEGAME.A patched like CURRGAME).

`tests/test_prog0.cpp`: the three modes produce byte-identical files to the original's (yemu runs of the original on a game directory whose
current and saved games differ; the scripts are in `tests/refs/`), and the error codes 9 and FEh. **Housekeeping:** `src1/tests/test_sw_work/`
(copies of original game data written by test_sw) had been committed by mistake; it is now untracked and ignored (`.gitignore`), but it
remains in the history of commits before this one.

## 2026-10-23 -- PROG5 (the character screens) reimplemented and verified

`src1/prog5` ports the four modes the book menu starts: Create (parm_0E = 1), View (2), Remove (3), Assemble party (4), as the original
does them: the program works on a 64 KB data segment loaded from PROG5.EXE (`Shared::DataSegment`; the initial tables -- class ranges, item
table, sprite tile tables, texts -- are read from the file at run time), with the whole PARTY.DAT (10 records of 100 bytes, characters from
record 10 on, record 0's first word = record count) held at DS:05F7h and the character being worked on at DS:09DFh. Names of the offsets
are in `prog5/Prog5Layout.h`. Pieces worth knowing:

* **The character renderer** (`drawPartyStrip` and its helpers) composes a character from body, head, shield and weapon tiles of the
  character's picture file off-screen, then copies the 5x4 tiles to CURRGAME\BATPIC.DAT -- tile "file" 7 of the tile cache is that file
  (`Runtime::readBatpic/writeBatpic`; `drawTile(7, n)` draws record n). tileOp's six operations are: 1 draw (load if not cached), 2 load,
  3 release, 4 get a pointer, 5 invalidate.
* **Party assembly** keeps six slots (words at DS:061Dh); a character's `flags` byte has 01h = in the party, 40h = portrait needs rendering,
  80h = has had the starting supplies (50 of item 1 and a few class items are added to the party stock at DS:06BFh, indexed by item number).
* Attributes are rolled uniformly between per-class minimum and maximum (tables at DS:160Bh); the shared RNG is the one in `BookUi`.
* Money is four BCD bytes at DS:09FCh with the original's quirky decimal correction (`Prog5::money`, flags emulated).
* Stock, status and the "in the party" checks mean View lets the player change weapon/armour/shield of party members (Left/Right through
  the items they can use, Enter keeps).
* `byte_1481F` is three things at once in the original -- the last input result, a file error flag and the screens' cancelled flag; the port
  keeps one `_status` the same way.

**Verification** (`tests/test_prog5.cpp`, scripts in `tests/refs/prog5_*.txt`): five runs match the original call for call, in video memory and in
the party files left behind (including BATPIC.DAT): create 926 calls, assemble 476, view 1,806, remove 1,504, remove-assigned 211. The
attribute rolls of the create run needed the generator's state: 6157, found by searching all 16-bit states for the two rolls shown on the screens.

**Not ported:** the variants started from the game (parm_02 = 1 or 2: choosing a member, the party rearranging UI with its page-flip
animation, `sub_10F8D`'s notice that a dead leader cannot lead) -- PROG5 returns FCh for them; they come with PROG4. `drawPartyStrip` of
PROG6 (used after a restore) is another copy of the same renderer with its own data offsets; it still needs to be connected to the port in
`Prog6`.

## 2026-10-23 -- the large programs are translated mechanically (asm2cpp)

PROG4 (14k lines of assembly), PROG10 and the shop/conversation/cutscene programs are too large to transliterate by hand with the
confidence the hand ports have, so `src1/tools/asm2cpp.py` translates the IDA export (`yendor1/progN.asm` + `.idc` + the exe) into C++
(`src1/gen/ProgNGen.{h,cpp}`, regenerate everything with `tools/gen_all.sh`). The output is deliberately a literal rendition of the 8086
code, not readable game logic: one member function per routine, C++ labels and `goto`, the register file, the flags (`alu::` helpers set
exactly the flags the original sets), the stack and `seg:off` addressing all kept, running on `Shared::Machine16`. Machine16 provides:

* the 64 KB data segment (loaded from the exe like `DataSegment`), the parameter block the parent would give (command tail / `parm_XX`
  fields, magic word, inherited file handles numbered by their parm offset), the video context block as ES (mapped onto the live
  `Vid::Context`, so the ES: fields and the driver always agree), the code segment as read-only bytes where needed;
* the INT 62h driver calls (straight into `Vid::Video`, the image pointer ES:16h:18h bridged onto Machine16's memory), the tile store the
  driver leaves for the programs (ES:0 slots, ES:2 the slot table, 200 slots with 512-byte buffers in the program's memory, so the
  programs' own `tileOp`/`tileLookup`/`tileLoad` run translated, composed tiles included), the palette mailbox natively, and the DOS/BIOS services the programs use (file I/O, EXEC through `Shared::Launcher`, time, keyboard
  and mouse polling through `Shared::System`);
* `ProgramExit` for INT 21h/4Ch; `unsupported()` for lines the translator could not handle (it reports and stops the program).

`runGenerated<Gen::ProgNGen>()` (shared/GeneratedProgram.h) is what the shell's launcher calls for the programs without a hand port.

Three things the IDA export needed before the translation was complete: (1) *code reached only through jump tables* has no label in the
export; `ida_scripts/label_orphans.py` names every instruction that is not reached by falling through (`loc_XXXXX`), and the translator
builds each `jmp reg` into a switch over all labels of the same segment whose offset occurs as a word in the data segment image or as
an `offset` operand; (2) functions IDA ended early ("endp ; sp-analysis failed") leave their remaining code outside any function; the
translator appends it to the preceding routine; (3) a few blocks are still undecoded bytes (`db`) in PROG18 -- they are skipped with a
warning and needed `make_code` in IDA before PROG18 could be verified (done 2026-11-30, see the end of this file).

**Verification** is by the same call traces: `tests/test_prog4.cpp` runs the generated PROG4 from the start snapshot of a yemu run and
compares every driver call with the original's. Make the references reproducible with `yemu --clock 4660` (INT 21h/2Ch then returns DX =
0x1234 always, so the RNG seeds are the same in the port, which the test's `dosClock()` answers). `yemu --logpc <hex image offset>`
(optionally `--tracewin N`) logs the registers and NPC record at every execution of an address into the trace, and was how the missing
jump-table targets were found (compare label sequences of the original and the port with the generated code compiled with a `TR()` macro
after each label). The idle tavern scene (490 calls including the NPCs' random walks) now matches exactly.

Things the first PROG4 scenarios taught (all fixed in the translator/runtime): a `proc far` called with a plain far call pushes two words
(cs and ip), the translated `retf` pops four bytes, so the caller must push both unless it did `push cs` itself (a frame-based routine
like `formatNumber` printed wrong digits); the tile cache must be the original's, because the program fills slots itself with pictures
it composed (tile "file" 0Fh); PROG5 started from the game (parm_02 = 1/2) and PROG6 run through the generated code until they are
ported. `keys` (5,864 of 5,884 calls) and `walk`, `idle` match call for call through PROG4, 11, 5, 6, 8 and 7; the last 20 calls of `keys`
differ (an NPC takes a step in the original that does not in the port; the NPC records and random seeds were equal at every visit
before it, so something outside them differs -- not yet found).


## 2026-10-23 -- verifying the other translated programs: running them in place of PROG4

Playing the original to every program is slow, so `test_game` also runs a game directory in which `PROG4.EXE` is replaced by another
program (`YENDOR1_SWAP=n`; the reference run is made with yemu on that directory, `tests/refs/make_game_ref.ps1`): SW.EXE starts it where
it would start PROG4, with SW's parameter block. The programs run with whatever input a script gives them, which is enough to compare the
port with the original call for call. Results (scripts `swap_convo.txt`, `swap_generic.txt`): PROG12, 13, 14 (conversation, typed words),
PROG9, PROG16 (the Great Hall cutscene with its dissolve), PROG17, PROG18 (casino rules screens) match completely; the three-character
`keys` run through PROG4 and its children matches 7,842 of 7,842 calls from the start of SW.EXE. PROG10 and PROG15 started this way
diverge, and not because of the translation: with parameters PROG4 never gives them they take paths the original itself only survives by
accident (PROG10's setup loop `retn`s into whatever is on the stack, PROG15 reads uninitialised data); they need a real route to their
doors (PROG15: a shop entrance in a town; PROG10: PROG4's exit code 3) and are the next thing to cover.

What the replay needs to be exact (all in `tests/ReplaySystem.h` and the translated runtime): keys are given at the poll the original read
them (see above), the BIOS tick values the original read (INT 1Ah) are replayed from a sparse tape per program (`T` lines in
`trace.txt.events`), and a translated program that loops without calling the system (the original loops forever too when given
parameters it was not written for) is stopped by the platform through a watchdog at every jump back (`Machine16::loopTick`).
`Shared::System` got `pollKeyFor`, `ticksFor`, `programStarted/Ended` for this; real systems answer them with `pollKey()`/`ticks()`.
The shell now runs PROG6 through its translation as well (the hand port lacks the party strip a restored game redraws).


## 2026-10-29 -- the playable game on the SDL backend (`sdl_yendor1`)

`src1/tools/sdl_yendor1.cpp` runs the shell and every program on the SDL2 backend: `src1/build/tools/sdl_yendor1 yendor1/game src1/fonts [saveDir] [scale]`
(the party files live in `saveDir`, made from CURRGAME and SAVEGAME.A on the first run). Hand ports run where they exist, the translations in `gen/`
for the rest. The mouse buttons answer INT 33h AX=3 (`System::mouseButtons`). Translator fixes made on the way: orphan code at the start of a segment,
and PROG17's `call far ptr`. `test_game` gained `YENDOR1_STUB4=n` (the reference run used a PROG4.EXE that only exits with code n), which is how PROG10 /
16 / 17 / 18 are reached through the shell. Not every program has been played against the original yet; PROG4 and its children, the conversations, the
casino and the cutscenes have.

## 2026-11-28 -- mouse input in the replay

The references only recorded keys, so a run with mouse input (PROG4's clicks on the map, the icons and the NPCs) diverged at the first click. `yemu` now
writes `M <program> <driver calls> <polls> <P|D|U> <button> <x> <y>` lines to `trace.txt.events` (pointer position, button down, button up, in the
original's own coordinates) and the test's `Replay` plays them back at the poll the original read them: a translated program polls the buttons with
INT 33h AX=3 (`System::mouseButtonsFor`, counted from its last driver call like the keys), the others see them at their next poll. Verified with the new
script `tests/refs/prog4_mouse.txt` (clicks on the map, left and right, in the tavern): 3,103 of 3,103 calls from the start of SW.EXE match; without the
change the same run diverges at call 2,314.


## 2026-11-29 -- PROG10 (the fight engine) reached through PROG4 and verified

**The route.** PROG10 is the combat engine, not a mine: PROG4 exits with code 3 when the party steps into a monster (`loc_1077C`: the monster's id goes to ES:914h) or an encounter fires; SW then runs PROG10. In the tavern game the way is: out of the tavern by the west door, south through the town gate to the world map (area type 0 at (57, 52)), down to the ants at (58, 59). `tests/refs/prog10_ants.txt` is that run (the keys are timing-based, so the script is only reproducible with `--clock 4660`; `yemu` now has a `peek <label> <paragraph> <offset> <length>` script command that prints bytes of the running program's data segment, which is how the party's area / x / y (DS:C43h..C45h of PROG4, paragraph D60h) were read while exploring). The first ant fight is reproduced call for call (5,372 of 5,377 driver calls, through PROG4's end, PROG10's set-up, the battlefield draw, the ants' turns and two arrow keys; the last five calls are an animation frame the port does not reach before the replay's idle limit -- not investigated).

**What was wrong (both fixed).** (1) The video context block ES: above the driver's own fields (offset 40h on) was a per-program array in `Machine16`, so what PROG4 hands to PROG10 in it (the encounter id ES:914h/916h, the flags, the marker pointers) was lost and PROG10 started a different fight; it now lives in `Runtime::ctxShared` and outlives every program, as the original's block does (offsets below 40h, the driver's tile-store pointers, stay per program). (2) `call reg` through a table of handlers (PROG10's key table at DS:62BFh holds addresses *inside* a large routine) found no entry: `asm2cpp.py` now makes every label whose offset is a word of the data segment an entry point of its routine and lists it in `callIndirect`. All translated programs were regenerated; the earlier references (idle, walk, keys, PROG12-14, 16-18) were rebuilt and still match call for call, as does the new mouse script.

**Debugging aids added.** `YENDOR1_DOSLOG=1` makes both `yemu` and `Machine16` print every DOS read (file position and length, plus `dos start <prog>` markers from yemu): the sequences of two runs can be compared to see where they stop doing the same thing (the tile reads differ legitimately -- the original's tile cache outlives programs, the port's does not). `YEMU_MEMOFF` / `YEMU_MEMLEN` dump a data-segment range at every `--logpc` hit. FNV hashes of the 512-byte tiles of FILE0n.16 identify what a differing `vidPutImage` drew.

**Note on running the tests.** `test_game` (and the others) must be run from `src1/tests` -- `ctest` does -- because the fonts are read from `../fonts`; run from `build/tests` nothing is drawn as text. A PROG9 run that "diverged at call 3,484" for that reason (the strip the Bookmarker popup saves had no text in it) matches 3,492 of 3,492 with the fonts; the comparison now refuses to run without them. PROG15 was reached later: see "PROG15 reached and verified" below.


### PROG15: what is known about reaching it (2026-11-29, not reached yet)

PROG15 is started by `sub_15052` of PROG4 (parm_0C = 1 or 2) and by `sub_11119` of PROG10 (parm_0C = 0, 1 or 2); in both the caller has just matched an object id against a table of 14 entries of 1Fh bytes at ES:6A6h (the objects of the area that can be picked: a chest, treasure on the ground) and put the entry's address in ES:6A4h. In PROG4 that is the end of a *target selection* (`sub_1BA34`): PROG11 (the U command, "use item") is left with exit code 5 for the lock pick set, the cursor becomes a cross-hair, and a click on a cell of type 0Fh whose id is in the table starts PROG15. A click on the tavern's chest from the cell next to it (the closet south of the west bedroom: out of the west door, (31, 53) into the bedroom, round the bed to (32, 57), through the plank door to (32, 59), chest at (33, 59)) ended the cross-hair without PROG15, so the table is probably only filled once the chest has been found some other way (the Rest / search code `sub_14DED` fills the entries at 10Bh, 10Ch ... for what it finds). In PROG10 the three handlers (seg000:6F60, 703A, 7140) are the same pattern for the objects of the battle field, so the loot of a won fight is the other route; fights are long to script by time (the ant fight needs dozens of clicks and the script cannot see whose turn it is), so a won fight has not been recorded yet. `peek pos D60 C43 3` (PROG4: area type, x, y) and `shot` steps in a script are the way to explore; `yemu --max 20000000000` is needed for scripts longer than 130 virtual seconds.


### The helper driver's countdown (2026-11-29)

The last five calls of the ants run were the idle animation of the fight screen: PROG10's wait for input sets ES:684h and, when it has counted down to 0, plays `sub_17423` (a short sprite animation). Nothing in the programs decrements it: it is the timer handler of **VIDP16.DRV** (the blob that also takes the palette commands from ES:676h; its tail is `cmp es:[684h],0 / jz / dec es:[684h]`), and it does so on about every fifth BIOS tick (3.6 a second, measured by peeking at ES:684h of the running original with `peek <label> 7FFF 684 1`; paragraph 7FFF means the context block). `Machine16::timerPoll` now applies it at the input polls: `System::timerTicksFor` answers from `ticks()` (every fifth) for real systems, and the replay plays the `I <program> <calls> <polls>` lines that `yemu` writes to the events file whenever ES:684h was seen to drop by one. With it the ants run matches **5,377 of 5,377** calls and all the other references still match. `yemu --logpc` lines now carry `es684=`.


### Scripting a fight (2026-11-29)

`yemu` scripts can now wait for the original to reach a place: `waitpc <hex image offset> [limit seconds]` holds the rest of the script until the running program executes that address, and what follows is timed from then (the keys and clicks it sends are still logged with the driver-call and poll counts at which the program read them, so the replay of such a run does not depend on how the script was synchronised). `waitpc 2E7B` is the start of a party member's turn in PROG10 (`sub_12E7B`). What the fight screen takes: the arrow keys move the member whose turn it is one step (the first three turns of the ant fight are three Down presses, after which two ants are next to the party), the icons at y = 326 are, from the left, retreat (x = 70: leaves the fight screen), look (112), the sword and shield (152: attack; click an adjacent monster after it), cast (194: starts PROG8), bow (235) and the book (277); the letters of the icons (A, B, C, D, L, M, P, T, U, V) are also keys. An ant needs far more than the six hits tried (each takes 2 points), so winning the fight to reach PROG15's loot screen takes dozens of turns and has not been recorded; the scripts used (`fight.ps1`-style, one `waitpc 2E7B` per turn) are easy to extend turn by turn, looking at the `shot` taken at each turn.


### The M (mine) command and the buried chests -- a dead end for reaching PROG15 (2026-11-29)

`M` in PROG4 is the Mine command (`sub_17236`): it works on the cell the party faces (the key to the cell record: the 4-byte cell at `WORLD.DAT` / `TOWN.DAT` / `MINE.DAT` (1,024 bytes a row of 256 cells); byte 0: type in the low nibble (2 = ground, 3 = wall or object, 5 = portal) and 80h = blocked, byte 1 flags (04h blocked scenery), bytes 2-3 the picture id with the high bits flags; the party's `byte_1E243/44/45` = area type 0 world / 1 town / 2 mine, x, y). A type 3 cell with id 206h / 207h is an ore face (15% a point of the party's mining skill to break it), id 26Dh a buried chest: the cell's coordinates are looked up in a table at DS:7212h (25-byte entries: area type, a negative chest id, x, y, then the contents), "You found a buried chest." copies the entry to ES:6A6h and a click on it starts PROG15 (mode 1). None of the three map files contains a cell with id 206h, 207h or 26Dh (the table's coordinates -- (26, 13), (84, 18), (92, 186), (243, 181) ... in the world, more in the mine -- are plain ground, id 33h, in `WORLD.DAT`), so those cells must be written into the working map by something else (the mine area's set-up from MINE.DAT's ids 1FAh-1FFh is the likely place) and M on the surface finds nothing. The table of 14 entries at ES:6A6h is cleared and refilled whenever the screen is rebuilt, and `sub_1BA90` (a click on the map) matches a clicked object of type 0Fh and the entry's id (+1Dh) before starting PROG15 in mode 0, so the objects of the PROG15 screens are the shop counters and containers of the places entered through the doors of the town table; not found yet which door that is.

`yemu` gained `goto <x> <y> [keys [area]]` (walks PROG4's party to a cell with the arrow keys, one a second, reading its position from DS:C43h; it sidesteps when blocked) -- it needs the world's blocked cells (`byte0 & 80h`) to route around the town gate at (57, 50), which it does not know.


### The mine entrances, and starting the game in the mine (2026-11-29)

**The portals.** The world table (PROG4, DS:0871h, 16-byte entries) lists the entrances: world x, y, a negative id, then the target area type, the arrival x, y and facing (17h up, 21h right, 0Dh left, 03h down) -- all 36 entries lead to area type 2, the mines (`MINE.DAT`; the town, area 1, has its own table at DS:1095h whose entries are the doors of the buildings and the town gate). The ones nearest the town gate (world (57, 50), arrival in the world at (57, 52)): (61, 10) -> mine (32, 30), (18, 14) -> mine (23, 24), (109, 17) -> (13, 62), (133, 27) -> (48, 49); the rest are 100 cells and more away. The way there on foot is long and the world's monsters (a pack of seven spiders at (66, 46), the ants at (58, 59)) start a fight (PROG10) whenever the party comes near.

**Starting in the mine.** The party's place is in CURRGAME\PARTY.DAT record 0: byte 22h = area type, 23h = x, 24h = y (25h is the party state SW tests: 2 = game begun) and word 36h = the facing; PROG4 reads them at its start. Setting 22h = 2, 23h = 32, 24h = 30 and 36h = 17h puts the party at the first mine entrance with its torch lit (the mine is dark: only the cells next to the party are drawn). `tests/refs/prog4_mine.txt` (moves, two mining attempts, the look command) from such a game directory matches the port's 2,296 of 2,296 driver calls, so the dark-area drawing and the mine's cells run as in the original.

**The ore.** In `MINE.DAT` the ore faces are the type 3 cells with id 1FEh / 1FFh (1,356 and 1,436 of them: byte 1 = 08h); PROG4 adds 8 when it loads them, which is why the Mine command tests 206h / 207h. M with nothing ahead answers "nothing. mine and find:". The buried chest id 26Dh is 265h in the file, and only `TOWN.DAT` has it (four cells, (38, 70), (23, 74), (187, 165), (127, 191)), none of them in the table of chests (whose single town entry is (230, 168), a plain floor cell) -- so a buried chest was not found this way either.

`yemu goto` now plans with a breadth-first search over what it has learnt (a move that did not move the party is remembered as blocked) and takes a rectangle to keep out of; `YEMU_GOTOLOG=1` prints its steps.


### sdl_yendor1 against DOSBox: the palette, and what differs (2026-11-29)

`sdl_yendor1` can be scripted (`YENDOR1_SCRIPT=<file>`, with `SDL_VIDEODRIVER=dummy` it runs headless): steps `wait <s>`, `key <hex ascii>`, `ext <hex scan>`, `moveto x y`, `click l|r`, `shot <png path>`, `quit` -- the same vocabulary as the `yemu` and DOSBox scripts, so one script drives all three programs and the screenshots can be compared.

The first comparison showed wrong colours in the port: the palette helper's commands were not carried out (`Runtime::sendPaletteCommand` only cleared the mailbox). What VIDP16 does with the mailbox at ES:676h: commands 1-4 copy one of the four 17-byte records kept at ES:85h / 96h / A7h / B8h (16 EGA register values and the overscan byte) to ES:74h and set all palette registers from it (INT 10h AX=1002h); 5 blanks the screen; 7, 9, 0Ah and 0Bh run a fade state machine. The four records are the first four records of `FILE00.PAL` (17 bytes each, 323 bytes in the file; `FILEV0.PAL` is the VGA 256-colour palette, not needed for the EGA port). The port now loads them on first use and applies 1-4 at once, 5 and 0Ah as black and 7 (back in) as the record last chosen; the fades take no time. Only these commands are issued by the translated programs (5, 0Ah, 7, 1, 3, 4), so the unused 9 and 0Bh are treated like 7.

With that, `sdl_yendor1` renders the menu (including the box round "Open book (Play)", which had been drawn in the background colour) identical to `yemu`, and the tavern after a few steps within 1.4% of it (the NPCs have moved differently: the idle animation depends on the timing). Against DOSBox 0.74 (`machine=vgaonly`) the screens are the same apart from two things that are the host's, not the game's: DOSBox's EGA palette uses 173 where the port uses 170 for the 2/3 levels (every colour is off by that much, so a pixel-exact comparison needs a tolerance of 4 per channel), and a few single pixels in the letters of the menu text, because the text of the original is drawn with the BIOS ROM's 8x14 font and DOSBox's ROM differs from the one in `fonts/` in some glyphs.


### PROG15 reached and verified; two port fixes it needed (2026-11-29)

**The route.** The buried chests are real: `sub_1872A` (the map set-up PROG4 runs for the view window around the party) walks the chest table at DS:7212h and, for every entry inside the window whose flag (`shared_e75c8c`, the event bits) is still clear, writes the cell's id 26Dh (a type 3 object) over the plain ground the map files have there -- which is why none of the three maps contains such a cell. So the way is to stand next to a table coordinate (the world's first entry is (26, 13): start at (26, 14) facing up, `tests/refs/make_start_state.ps1 -Area 0 -X 26 -Y 14`), press **M** ("You found a buried chest."; it copies the table entry to ES:6A6h), then **U** (PROG11: the item list; the second line is the lock pick set), Enter, and click the chest: the cursor is a cross-hair and the click on a cell of type 0Fh whose id is in the ES:6A6h table starts PROG15 (parm_0C = 1, lock picking: the odds come from the character's class and skill, `sub_105A7`). On success PROG15 shows the chest's contents (gold, iron ore, mining tools, torches), Enter takes the line (a quantity box, left/right arrows change it, Enter confirms), the ALL button and Esc leave. `tests/refs/prog15_chest.txt` takes the gold and part of the ore and matches 3,312 of 3,312 driver calls.

**What was wrong.** (1) PROG4 hands PROG15 a far pointer into its own data in the command tail (parm_08:parm_0A = DS:3CD3, 15D2h words: the map cells around the party) and PROG15 copies from it at its start. A translated child saw its own data segment under that segment value, so it copied zeros; `Machine16::execChild` now makes the tail's segment a distinct value (`kSegParentData`) that maps to the parent's data segment (`Params::parentData`). (2) The driver's tile store (ES:0..7, the slot table, the 200 picture buffers) was created again by every translated program, but in the original it belongs to the resident driver and outlives them: PROG15 draws the chest's two picture tiles (file 0Fh, indexes 1 and 2) that PROG4 composed in the cache, and finds no file to load them from -- `tileLoad` gives up for files 8 and above, so with a fresh store nothing was drawn. The store now lives in `Runtime` (`tileStoreBlocks`, `tileStoreCtx`) and a `Machine16` takes it when it starts and hands it back when it ends or starts a child. All earlier references (keys, walk, idle, mouse, ants, mine, PROG9, 12-14, 16-18) still match call for call.

**Corrections to the notes above.** The cross-hair click on the tavern's chest most likely did not start PROG15 because that chest (33, 59) has no entry in the table at DS:7212h (the only town entry is (230, 168)); this was not tested. M finds nothing at a table coordinate whose event flag is already set.


### PROG18's undecoded routine, and the other casino games (2026-11-30)

The one block of `db` bytes in PROG18 (after `shared_1f8a83`, 58 instructions at 1189Eh) is now code: `ida_scripts/decode_data_in_code.py` turns data inside code segments into instructions and starts a function there (run it, then `label_orphans.py`). The export it produced also replaced every `align 2` by `db 0`, which the translator cannot read, so only the new routine was copied into the committed `prog18.asm`. The routine, `sub_1189E`, is called only through a register (entries 13Eh and 149h): it tiles a rectangle of the background picture in a loop of 20h-pixel steps. None of the runs so far calls it -- the casino's maroon background is drawn by other code in EGA mode -- so it is probably another video mode's background, and it stays unverified. `asm2cpp.py` learned `aad` (the stray `aad 0` after it is dead data decoded as code); PROG18 now translates without warnings.

`tests/refs/swap18_games.txt` plays six rounds of High-Low and six of Even-Odd (menu entries 2 and 3) after the Twenty-One of `swap_generic.txt`; PROG18 run in place of PROG4 matches 6,096 of 6,096 driver calls.


### The playable build and the mouse (2026-11-30)

Running the PROG15 chest route on `sdl_yendor1` (headless, `YENDOR1_SCRIPT=<script>` with `SDL_VIDEODRIVER=dummy`; the party files come from `<saveDir>/CURRGAME`, which is created from the game directory only if it does not exist yet -- delete it to change the start place) found three faults that the call-for-call replays cannot see, because the replay supplies its own input system:

1. The SDL host never recorded the real mouse buttons: `SdlSystem::mouseButtons()` only knew the scripted state. The translated programs read the *held* buttons through INT 33h/3, so no click would have reached PROG4's map or icon handling (the hand-ported programs use the driver's click flags, which did work). The host now keeps the held state (`SDL_MOUSEBUTTONDOWN/UP`); a press that is released before anyone has polled it is still reported once, as the mouse driver's press counters would.
2. PROG4's click handler waits in a loop `int 33h / test bl, 1 / jnz` for the button to go up, and `Machine16::int33` did not pump the platform, so neither the release of a script nor a window event could ever arrive: the game froze on the first click on the map. `int33` now pumps like INT 21h/06h does (and stops the program when the platform wants to quit).
3. `ScriptPlayer` released a click's button only when the script reached the end of a step without returning, so the release came after the next `wait`; a `quit` step also was not latched (the parent program carried on after the child was stopped). Both fixed. A press injected by a script is now a separate mouse event after the move, as with a real mouse.

With these, the chest route from `refs/prog15_chest.txt` (click on the chest, take gold and ore) plays through on the playable build. `YENDOR1_VIDLOG=1` makes the translated programs print every driver call they make (`vid AH AL x1 y1`) to stderr, for comparing a live run with a reference trace.

An idle PROG4 (the tavern, waiting for a key) used 56% of a core on the playable build: the translated programs poll the keyboard in a tight loop. A poll that finds no key now calls `System::idle()` (1 ms on the SDL host; nothing in the tests), which brings the idle load to about 3%.

`sdl_yendor1` now plays the PC speaker: `System::speaker(hz)` drives a 22 kHz square wave (silence for 0), which the original produced through the timer chip's channel 2 and port 61h. Not heard in a real session yet (the runs so far were headless with SDL's dummy audio driver).


### Monster records (2026-11-30, partial)

PROG10 builds a fight's monsters from `CURRGAME\NPC.DAT`: the formation table at DS:8770h (32 bytes per encounter id, four slots of count / type) names a type, and record 350 + type (32 bytes) is read to DS:3ACBh and copied into the 60-byte instance array at DS:3B07h. For the ants the record is number 351 (`02 28 00 80 00 00 0F 00 01 08 55 00 08 00 04 00 01 32 00 02 41 05 ...`; bytes 1-3 are overwritten with a position). Edits of the scratch game's NPC.DAT and what they showed in the ant fight: byte 17 (32h) set to 1 makes the party's hits count ("The ant loses 3 points" instead of nothing), so it is a defence-like value; bytes 6, 8, 12, 14, 16, 19, 20 and 21 changed nothing visible (so none of them is the hit-point word, whose reduction to 1 would have killed an ant after three hits); byte 10 (55h) cannot be changed without changing the world -- any other value there makes the ant a different, harmless sprite in PROG4's world and no fight starts -- so it is the NPC's picture or behaviour, not the hit points. The hit points are therefore in the bytes not tried yet (1-5, 9, 11, 13, 15, 18, 22-31) or are computed from level fields. Winning the fight to reach PROG15's loot mode is still open.

**The hit points are among bytes 22-26 (2026-11-30).** Setting bytes 22-31 of NPC.DAT record 351 (zero in the file) to 1 makes the ants die from the first hits in the scratch game, and bisecting shows the cause is in 22-26 (27-31 change nothing). A won fight leaves a chest on the world map where the last ant stood; the lock pick set opens a PROG15 (mode 1) on it. `tests/refs/prog10_win.txt` runs that whole sequence -- the fight, its victory and loot drop, PROG11's item list and PROG15 -- and matches the port on 5,635 of 5,635 driver calls, so PROG10's winning end and the return to PROG4 are verified too. (PROG15's modes 0 and 2 -- started from PROG10's own handlers and from the camp -- are still not reached.)


### PROG15 mode 2 (the Open Chest spell) reached and verified; a correction to the win run's count (2026-12-03)

**A correction first.** `yemu` stops a run after 130 virtual seconds unless `--max` is given, and `make_game_ref.ps1` did not pass it. The fight runs are longer than that, so the reference made for `prog10_win.txt` ended inside PROG10 -- *before* PROG11 and PROG15 started -- and the "5,635 of 5,635" in the entry above is that truncated trace (a fresh run without `--max` gives the very same 5,635). `make_game_ref.ps1 -Max 100000000000` makes the whole run: `prog10_win.txt` then has 6,304 calls, includes PROG11's item list and PROG15 mode 1 on the loot chest, and the port matches **6,304 of 6,304**. So the claim of that entry holds, but only now. (Check `# start PROG15.EXE` in a reference's `trace.txt` when a script is supposed to reach it.)

**What the three PROG15 modes are** (`sub_105A7`, `parm_0C` -> `byte_1A0F5`): 0 opens the chest if it is not trapped (the chest's byte 4 is 1 for a trapped one: message at 7601h, no loot), 1 is the lock pick set's roll (the odds from the character's class and skill), 2 is the Open Chest spell (`loc_10663`). PROG10 has one handler per mode, all the same shape (a target selection, `sub_1860C`, until the clicked cell has the 80h flag and its coordinates are in the 20-entry table at DS:1C656h, which `sub_10BD2` fills when a monster dies and drops a chest): 6F60h = mode 0, 703Ah = mode 1 (after PROG11 exits with code 5), 7140h = mode 2 (after PROG8). PROG4's `loc_13819` (reached through a handler record, not by a call) is the same for the world map.

**The route to mode 2.** After the ants' last hit the fight screen stays, with the loot chest on the battlefield and the members free to walk (the arrow keys). The cleric (CCC, Cleric/Pupil level 1 of the three-character party) knows Open Chest: step the member next to the chest (a chest two cells away is not a valid target -- the cross-hair click did nothing), click the cast icon (194, 326), Enter on the member card, click "Open Chest" in the list (263, 133: Enter does not pick an entry), then click the chest. "You have defeated the trap." and PROG15 lists the contents (gold coins, processed nuore, bolts, mining tools); ALL takes them. `tests/refs/prog10_chestspell.txt` is that run (the game directory is the one of `prog10_win.txt`, the ants' NPC.DAT record bytes 22-31 set to 1; make it with `-Max 100000000000`) and the port matches **6,135 of 6,135** calls, with PROG8 and PROG15 in the trace.

**Mode 0: not reached** (superseded: it was reached the same day, see the next entry; the table guesses below are wrong). None of the three icons that take a target (look, attack, bow), the book icon, or the keys G-Q, S, T, V-Z, A, B, D (starts PROG7), E, F, L, Space and Tab followed by a click on the adjacent chest started PROG15: look answers "You see a closed chest.", the rest do nothing. 6F60h is entry 1 of the 11-word handler table at DS:62BFh (the others: 6F16h = PROG5, 6FE5h = PROG11, 70A0h = PROG8, 70CBh and 70E4h not looked at yet) that `sub_12E7B` calls for the key `es:2Ch - 47h`; the codes 47h-51h are not the ASCII letters (the letters go through the table at 628Bh). Which key or icon code selects entry 1 is the open question; it may also need a chest with byte 4 = 0 (the loot chests of this fight are trapped, since the spell reports a trap).

### PROG15 mode 0 reached and verified; how PROG10's loot mode and its two icon pages work (2026-12-03)

Mode 0 is the **hand** icon of the loot mode, which is the second icon of PROG10's *page 1* icon bar. What was in the way (and what the entry above guessed wrongly -- the "key table at DS:62BFh, entry 1" is the direction keys of the fight; the table with 6F60h is another one):

- PROG10 has two icon pages of six slots each (24-byte-plus records of 36 bytes at DS:609Fh, slots 0-5 = page 1, 6-11 = page 2; the page of the active bar is `byte_2204E`, the highlighted slot `word_2204A` = DS:609Ah; a slot's `+12h` is its page and `+13h` = 1 marks it as disabled: a beep instead of its handler). Page 2 is the fight bar (back arrow, look, attack, cast, bow, book); page 1 is the bar of hand icons (party sheet, hand, use item, PROG7, talk, forward arrow). The back arrow flips to page 1.
- After the last monster dies the member's turn is still waiting for input; pressing Enter ends it and `sub_1673A` (the loot mode) starts if a chest was dropped. It copies the 12-word handler table at DS:6273h into the slots' `+10h` words (`6F16h` PROG5, `6F60h` the hand, `6FE5h` PROG11, `70A0h` PROG7, `70CBh` look/redraw, `70E4h` PROG8 for the cast icon) and clears the disabled flag of slot 1 (DS:60D6h) and sets that of slot 8, the attack icon (DS:61D2h). In its input loop a click on an icon only *selects* the slot; Enter or a click elsewhere runs the selected slot's handler (`loc_16A18`), Tab / Shift-Tab step through the slots of the active page only.
- The loop starts on page 2, where the hand's slot does not exist, so the page has to be flipped *before* the turn is ended.

**The route** (`tests/refs/prog10_chesshand.txt`, made with the same game directory and `-Max 100000000000`): after the last ant dies step the member next to the chest (Left arrow; a chest two cells away is not a target), click the back arrow (70, 326), Enter (end the turn, the loot mode starts on page 1), click the second icon (112, 326), Enter (it starts the target selection, `loc_16F60`), click the chest: "There was no trap." (this chest is not trapped, the Open Chest spell had said the opposite for the trap check of mode 2: the mode 0 test is `byte 4 of the chest entry = 1`, so the roll of `sub_10BD2` made this one a plain chest), PROG15 mode 0 lists the contents, ALL takes them. The port matches **5,975 of 5,975** calls with PROG15 in the trace. With this all three PROG15 modes are verified.

### PROG18's `sub_1189E` is dead code: a linked-in copy of the dissolve routine (2026-12-03)

The one routine that had stayed "unverified" is not a PROG18 feature at all. Findings:

- It is instruction for instruction the same routine as PROG16's `shared_47fa83` (62 instructions, identical once names and addresses are masked): PROG16's dissolve transition. It clears the 32 x 32 cell bitmap (`shared_27c37f`), then each pass picks cells at random (`shared_1f8a83`, with the visited bitmap at DS:1DFCh; the first calls take random cells, the last five passes sweep the remainder in order) and for each selected cell copies a block of pixels (`int 62h` get pixel, put pixel, with a colour test) between two positions the program has set up in `cs:` variables. PROG16 sets those variables before every call (`word_120F1`, `word_120F3`, ... = rows, columns, the two positions and colours) and calls the routine from `sub_1066E`, which is why its dissolve is verified.
- PROG18 links the same library code but has no caller of it, and **nothing ever writes its parameters**: the `cs:` words (rows, columns, positions) are all zero in the file and no instruction stores to them, so a call would loop 65,536 times over nothing. A log of every execution of the routine's address over both PROG18 scripts (`swap_generic.txt`, `swap18_games.txt`: Twenty-One, High-Low, Even-Odd, the rules screens) shows 0 hits.
- The "entries 13Eh and 149h" an earlier note called its register-call targets are translator artefacts: 13Eh is just the routine's own offset in the generated `callIndirect` switch (it lists every routine of the segment), and 149h (`loc_118A9`, inside the routine) is listed because the data word 0149h exists somewhere in the image (the heuristic of `asm2cpp.py` takes any word of the data segment that equals a label offset as a possible `call reg` target). The same heuristic produced PROG4's `loc_13819` (entry 3819h, a copy of the cross-hair target loop that nothing calls; the word 3819h sits inside a 31-byte object record).

So nothing in PROG18 is left to verify: the routine's behaviour is covered through its live twin in PROG16 and PROG18 never reaches it. This closes the list of unverified programs in Chapter 1 (what remains are play-testing and the parts of the playable build that the replays cannot see: audio, window handling).

## 2026-12-03 -- The shops (PROG9) reached through PROG4 and verified

**What PROG9 is.** The whole of the town's conversation with a merchant, not only a shop: its data holds the keyword lists of every kind of merchant (`ROOM`, `BOOK`, `ALE`, `WINE` for the tavern keeper; `BUY`, `SELL`, `PAY` for the shops; `HORSE`, `SHOES`, `SPECIAL`, `YES` for the stables; `TRAIN`, `PLAY` for the game table) and the strings for each (the magic shoes, "BURY it for you", the track repairs of the casino). PROG4 starts it (`sub_1D076`, talk) when the NPC found by `sub_1AF0C` at the cross-hair has flag 40h in byte 2 of its NPC.DAT record (the town's merchants: records 2, 3, 8, 9, 17-19, 33-39, ...). The cross-hair of `sub_1C33C(ah, al)` moves with the arrow keys and is clamped to two cells from the member vertically (`ah`/`al` = 4/2 in the walking loop, 3/2 for talking: the clamp is the rectangle `ES:678h/679h`), so a click or key sequence meant for a merchant three or more cells away silently does nothing; the NPC table in memory (DS:1985h, 32 bytes) holds the *current* positions, and the merchants wander a cell or two from their NPC.DAT place.

**The run.** `tests/refs/prog9_shop.txt` (start two cells south of the weapon merchant at (9, 40)): talk, `buy`, buy two daggers, ESC, `sell`, sell the three the party now owns, leave. It exercises the item list with its price/strength/dexterity header, the quantity prompt (Enter, right arrow), the sell list ("Value 6") and the conversation prompt (`text` steps type into it; an empty answer is "Thanks, come back soon."). It matches the port on **5,915 of 5,915** driver calls with the PROG9 translation running inside the real PROG4 -- the first time PROG9 was verified in its real context (the earlier swap run replaced PROG4 by PROG9).

## 2026-12-03 -- A second monster fight (wasps), and a timer bug it found

**The route.** The world's monsters are not on the map and not in NPC.DAT: the ants and spiders listed above do not appear when the party is put next to them (and `prog10_ants.txt` only works because of the exact walk from the tavern). What does start a fight reproducibly is the *random animal encounter* (PROG4 `loc_10F79`..`sub_17606`): while the party is in the world with x >= 180 and y <= 122, every step has a 10% chance (`random(99) + 1 <= 10`) to roll an animal id 28h..2Ah (`random(2) + 28h`) as the encounter ES:914h and exit with code 3 to PROG10. With `--clock 4660` the dice are the same every run: `make_start_state.ps1 -Area 0 -X 190 -Y 60 -Facing 0x21` and eight pairs of right/left arrow presses plus one more right press fire it (found by peeking the position after every key: `peek p D60 C43 3` prints spaces once PROG10 runs). It is a fight against seven **wasps** (record 350 + 34 = 384 in NPC.DAT; flying monsters that keep still while the party takes its turns; a hit from the sword icon at an adjacent one, or a bow shot, takes points off). `tests/refs/prog10_wasps.txt` runs it: sword on the adjacent wasp, bow shots at others (the bow works at any range), 16,315 of 16,315 calls. Unedited the wasps lose one point per hit; for a kill the game directory has NPC.DAT record 384 bytes 12-21 set to 01 00 01 00 ... ("The wasp DIES."; bytes 22-26 alone only turn the 1-point hits into 5-point hits, and bytes 22-31 of records 376-440 all set to 1 makes every wasp a ring-shaped sprite that never dies). Record 384 is the only one in 351-395 whose change alters the first hit (found by editing each record in parallel and comparing screenshots).

**The bug.** The first version of the run stopped at call 3097 (213 calls into PROG10), at the idle animation (`sub_17423`, called from the wait loop `sub_12E7B` when `ES:684h` has counted down to 0): the original had `ES:2Ch` (the last key) = 33 left over from PROG4, the port had 0. The wait loop checks `cmp es:684h, 0` *before* it polls the keyboard (`pollInput` writes `ES:2Ch = 0` when no key is there), and the original's timer interrupt had counted `ES:684h` down between the previous driver call and that check. The replay applied such a tick (an `I` line with 0 polls) at the next poll, i.e. one loop iteration too late, so the port ran one extra `pollInput` first. `Machine16::int62` now applies the ticks that are due with 0 polls right after the driver call (`timerPoll()`), as the original's interrupt did. The ants runs never hit it because their timing differed; all earlier references still match (14 baseline cases, win 6,304, chest spell 6,135, chest hand 5,975, shop 5,915).

`yemu` got `YEMU_IP62=1`, which prints to stderr the image offset of the instruction after every driver call with the running call number and `ES:2Ch`: the quickest way to see which routine of the original makes the call a replay stops at.

## 2026-12-03 -- Other PROG9 conversations (tavern, stable, mining supply)

PROG9 is every merchant's conversation: PROG4's talk command (T, cross-hair clamped to 2 cells from the member) starts it for an NPC whose flag byte (+2) has bit 40h. The first screen is either a "More" page (press Enter first) or directly the "You say:" prompt; an empty answer ends it ("Thanks, come back soon."). The keywords PROG9 looks for: ROOM/BOOK/ALE/WINE (tavern), BUY/SELL/PAY, HORSE/SHOES/SPECIAL/YES (stable), TRAIN, PLAY. The party's gold is the little-endian word at PARTY.DAT offset 200 (150 at the start), so a "rich" variant of a run only needs those two bytes changed (88 13 = 5,000).

- Tavern keeper (NPC.DAT record 3, town (35, 43)): `prog9_tavern.txt`, 7,668 of 7,668 calls.
- Stable master (record 18, (56, 11)): `prog9_stable.txt`, 6,649 of 6,649 calls with 150 gold ("You don't have enough gold."); with 5,000 gold the horse / shoes purchase runs too, 6,162 of 6,162.
- Mining supply store (record 17, (57, 5)): `prog9_mineshop.txt`, 3,938 of 3,938 calls -- after a long hunt. The first version stopped at call 2005, in the picture PROG4 draws at its start (the map view, `sub_1946E`): the original left out tiles the port drew. The tile code (`tileOp` AL=1: cache lookup, then `tileLoad` reads the record with a seek/read; a record past the end of the file reads short and nothing is drawn) is translated, and the caches of both sides matched exactly (200 slots, 74 used, the same replacement pointer), so the difference was in what was asked for: the original's seek for the 4th missing tile had CX:DX = 000Eh:0200h (tile 701h), the port's 0000h:0200h (tile 1). The view's loop (17 x 9 cells of 4 bytes, `bl = [si] & 0Fh` the file, `[si+2] & 7FFh` the tile) walks `si` past the end of the 57-column window when the party stands at the east edge (x = 57), into other variables of PROG4's data segment, and one of them was a stored ES: the original's video context segment 0D7Fh, the port's arbitrary 2000h. A "cell" made of those bytes names a different tile number. `Machine16::kSegCtx` is now 0D7Fh, the original's value (a program's own segment values still differ -- they appear in no tile number so far), and every earlier reference still matches (14 baseline cases, win, chest spell, chest hand, shop, wasps, tavern, stable x 2).

While looking, `Runtime::drawTile` (the hand-written ports' tileOp) was made to keep the driver's tile cache in the state the original's `tileOp` leaves it in -- victim search from ES:6 for a slot with flag <= 0, the record copied into the slot's buffer, hits drawn from the buffer -- and the store exists from the start (`Runtime::initTileStore`, the Runtime's constructor) instead of when the first translated program starts. Before, PROG1 and PROG3 left the cache empty and PROG4 started with 2 slots filled where the original has 74; the comparison above showed the state is now identical at PROG4's first map view. It made no visible difference to any run so far (a translated program reloads what is missing), but the cache is what the next program finds, so it is the faithful state. `yemu` got `YEMU_IP62=2` (adds the top 16 stack words, enough to see the caller of a routine such as `tileOp` that makes a driver call for it), `YEMU_DOSSTACK=1` (the same at every DOS read, with `YENDOR1_DOSLOG`), `dos seek` lines in `YENDOR1_DOSLOG`, and the script step `peek <label> 7FFE <off> <len>` (the tile cache's slot table).

## 2026-12-03 -- more PROG9 shops, PROG10 look and the lost fight

Verified call for call (references in `src1/tests/refs/README.md`): the armor shop (5,710), the second stable master (poor 2,870 / rich 3,652) and the fight bar's eye icon (`look`, 11,370). A party that loses a fight (`lose`) exposes the first gap in `SW.EXE`'s own code: after PROG10's exit code 1 (and PROG4's exit code 4) the shell restores the saved game with PROG0 and calls `sub_1082E`, which reads each of the six party slots' records and redraws the party strip with `drawPartyStrip` (portraits, keyed tile copies, BATPIC.DAT records). `Shell::flushPartyAndRefresh` still only truncates BATPIC.DAT and issues `vid 1E`, so the replay of `lose` diverges right after PROG0 (5,964 of 10,734 calls match); the same routine exists in PROG4/PROG6 (the translated copies draw it), so a port can be checked against those.

## 2026-12-04 -- The party strip in SW.EXE's flushPartyAndRefresh, and `lose` matches

`Shell::flushPartyAndRefresh` (`sub_1082E`) is now a hand port: BATPIC.DAT is truncated, then for each of the (up to) six non-zero member words of the party header (DS:0ACh = header bytes 26h..31h) it reads that PARTY.DAT record (100 bytes, the original's DS:46Eh), runs `drawPartyStrip`, writes the record back (bit 40h of record byte 35h cleared: "portrait needs rendering") and ends with `vid 1E`. `drawPartyStrip` is the same code PROG5 (`Prog5::drawPartyStrip`) and PROG4/PROG6 carry: a plain 4x4 picture for a dead or absent member (status 6 or >= 0Eh, `sub_10F33`), otherwise the body in four rows of tiles from the member's picture file (`sub_10D3B`), the status/equipment layer copied with the colour key through the tile drawn at (0, 0) (`sub_11078`, `drawTileKeyed` = vid 13 from the scratch tile at DS:0ECFh/0ED1h to DS:0ED3h/0ED5h with key colour ES:64h), the armour rows from the table at DS:1D86h (`sub_10F9D`), the weapon rows from the (item, pointer) pairs at DS:1B14h (`sub_1101D`, `sub_1105E`), and then the 5x4 portrait is read back from the screen (vid 09) into BATPIC.DAT records and the backdrop tile 0D5h of file 0 is redrawn. The static tables are read from the SW.EXE image (`Shell::exeWord`); the routines' variables that persist between members (the extra tile of `sub_11078` at DS:1DAEh, the weapon pointers at DS:1DB0h..1DB4h) are `Shell` members. Header byte 32h (DS:0B8h) holds the party flags (bits 10h/20h pick special layer pictures).

What the PROG5 port left out and SW does: after each stored portrait tile `tileOp` AL=5 forgets the tile's cache slot. `Runtime::dropTile` implements it, including the side effect of a miss (the lookup still advances the victim pointer ES:6; `Runtime::pickTileSlot` is the shared victim search).

**A replay-harness fix the run needed.** After the fix above `lose` matched up to the first PROG11 (the inventory) the restored game opens, then PROG4 behaved as if the left button were still down (cursor shape 9 = a movement click, `ES:2Ch` = 4 instead of 0): the original's button release came after PROG11's last poll, and `ReplaySystem` only applies a program's recorded mouse events while that program polls. `Replay::programEnded` now applies the events due up to the program's last call, as the original's mouse driver delivered them whether the program polled or not.

`lose`: 10,734 of 10,734 calls (was 5,964), including PROG0's restore, the party strip redraw of all three members and the three PROG11 sessions that follow. Not covered by any reference yet: members with weapons whose pointer tables differ (the ants fight ran with the starting equipment), the flags 10h/20h pictures, and `flushPartyAndRefresh` at start-up with a party (game state 2 skips it).

## 2026-12-04 -- Party strip variants verified

The lost fight was repeated with edited party records (`src1/tests/refs/edit_party.ps1`, list in `refs/README.md`): armours from the first, second and last groups and weapons on both sides of the 3Eh tile shift (`lose_equip`), ailments 8, 9, 0Bh, 0Dh, dead (6) and gone (0Eh) members (`lose_stat3/4/8`), and the party flags 10h, 20h and both (`lose_flag10/20/30`). a weapon id missing from the table and armour ids between / past the groups (`lose_odd`). Every one matches call for call (10,605 to 10,758 calls), so the port of `drawPartyStrip` covers `sub_10F33`, `sub_10D3B` with and without the flag, `sub_11078`'s three picture starts, the armour table and the weapon pair table. Gaps left: status 7 (it stops the fight from ending, so the strip is never redrawn in a replay), the start-up flush with a party.

## 2026-12-22 -- the playable build: closing the window, the saved-game chooser, two keys

Things the replays cannot see, found by scripted runs of `sdl_yendor1` (`YENDOR1_SCRIPT`, dummy SDL drivers):

- **Closing the window** only made `System::pump` return false. The translated programs stop on that, but the hand ports' waits just give
  up and the code after them carries on: closing during the intro of a new game ran PROG2 to its end and saved "prologue seen" (PARTY.DAT
  byte 25h = 1), so the next start skipped the prologue. `sdl_yendor1` now throws `Shared::QuitRequested` from `pump`, which unwinds
  everything; checked at three points of a new game and of state 2 (the state byte is unchanged).
- **Two or more `SAVEGAME.x`**: the SDL system had no `textOut`/`readLine`, so PROG0 got an empty answer and the shell quit with "No party
  was selected". The list and the prompt are now drawn in the window.
- Shift-Tab (the BIOS reports it as the extended key 0Fh, which PROG4 and PROG10 test) and the keypad with NumLock off are sent. The
  shell's parting message is printed to stderr.

## 2026-12-22 -- every PROG9 conversation, and a click delivered with its move

**How PROG9 picks the conversation.** A table at DS:3A95h (file offset 8B85h of PROG9.EXE; DS starts at 50F0h) is indexed by the NPC.DAT
record number. The two flag bytes of an entry choose the kind:

| flags | kind | example records | run |
|---|---|---|---|
| byte 0 80h | shop | 17, 18 | `prog9_shop.txt` and the others |
| byte 0 40h | enhancer | 122, 198, 274 | `prog9_enhance.txt` |
| byte 0 20h | temple | 49 | `prog9_temple.txt` |
| byte 0 10h | trainer | 36, 74, 109, 111, 178, 218, 228, 254, 331, 442 | `prog9_train.txt`, `prog9_train_promo.txt` |
| byte 0 02h | inn | 2, 33, 46 | `prog9_inn.txt` |
| byte 0 01h | tavern, stable | 3, 18 | `prog9_tavern.txt`, `prog9_stable.txt` |
| byte 0 04h | dormitory | 149 | `prog9_dorm.txt` |
| byte 1 80h | guard | 220, 221 | `prog9_guard.txt` |
| byte 1 40h | game table | 163-165 | `prog9_table.txt` |
| byte 1 20h | undertaker | 293, 294, 309-317 | `prog9_bury.txt` |

The mining store (record 17) also pays for track repair (keyword PAY, entry byte 2 bit 10h).

**Who is in a region.** AREA.DAT holds 128-byte records of 64 NPC record numbers, and PROG4 (`sub_184A9`) loads only those, so a moved
NPC.DAT record does not appear unless its number is in the list. An NPC with flags 48h stays hidden until a party member has died.

**PARTY.DAT, verified by these runs** (100-byte records): record 1 is the flag bank (its word at +40h counts repaired track sections:
8 gold and 4 experience each per section; bit 01h of its byte 4 allows burial); record 2 holds gold as base-50000 words and the item
counts; in a member record +1Dh..+20h is experience in packed BCD, big-endian, and +36h is the figure the temple calls "Max" HP.

**Trainer.** The entry's byte 2 names the class (n or n + 4), word 6 is the price per level, the top level is 15, gold is checked before
level and experience, and reaching level 4 adds 4 to the class (bonus points, then the PROG16 cutscene).

No port code changed for any of this.

**A click delivered with its move.** `moveto` directly followed by `click` made a won-fight replay diverge. The original INT 33h handler
(`vid_mouseEventHandler`) asks INT 33h/5 after a button press, which leaves the button states in AL where the event mask was; its next
test of bit 0 then reads "the left button is down" as "the pointer moved", so bit 80h of 953h stays set and the next poll redraws the
pointer. A click is tested against where the pointer is *drawn* (962h/964h), so without this the port judged a fast move-and-click at the
old place. `Video::mouseEvent` now treats a left press as a move too.

**A replay harness fix.** `test_game` took files a reference lacked from whatever the previous run had left in `test_game_work`. It now
takes them from the game directory. A reference with missing inputs can make the replay loop, so give batch runs a time limit.
