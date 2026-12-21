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
* Milestone 2, first part (2026-12-20): `shannara/screen` = the 640x480 screen: marble backdrop (SHAN000.PIC entry 36, which also carries the interface palette), the two main windows (picture window
  10,9 - 538,301 and the black text window 10,306 - 538,368 after the window table of `popup_window_event?`), `draw_bevel` (flag 0x10: two passes in the 640x480 mode - the rectangle and one pixel outside it; edge pixels
  go through the lighten/darken tables of `_draw_bevel`, ramp [0x11,0x19), up 4, down 3 as set by `set_bevel_style` at start), pictures (plain, index 254 transparent with flag 0x20, XOR with flag 0x40) and the room's palette
  taking over (colour 254 stays 7,7,22). `tests/test_screen` compares the first room of the game (picture + the fishing pole and the book) with a dump of the original's screen
  (`WIN_SCRIPT` line `snap game_out/oracle_s1.png` of `shannara_win.exe` now also writes `.idx` = indices + DAC; the script clicks through the splash at 4, 10, 14 and 18 s and snaps at 24 s):
  171,332 pixels and the whole palette equal. Not compared yet: the interface panels (inventory, compass, undo, right panel, message-window text), the room animations (`load_pic_sequence?` frames: willow branches, water), the
  mouse pointer. Observed but unexplained: the right bevel column x=539..540 is overdrawn by the right panel from y=204 down.
* Milestone 3, interface panels and message text (2026-12-20): `shannara/screen` now also has `InterfaceArt` + `Screen::drawInterface` (the panels are pictures of SHAN000.PIC found by matching the original's
  screen: inventory panel 45 at (10,366), side panel 49 at (540,366), compass 0 at (539,250) with its eight arrows 1..8 XORed at the compass origin plus their own frame offsets, undo button 24 / 21 / 22 at (550,8) /
  (555,13) / (588,8), portrait frame 52 at (18,368) - the party table at 0xADB84 starts with 0x34 = entry 52 - and the bag 62 at (52,403); the message window's black reaches (12,366)-(276,368) over the
  inventory panel) and `Screen::showMessage` (font SHAN110.FNT, colour 13, window (10,306)-(538,369), margins 2 and 3: `TextWindow::setMargins`). `tests/test_screen` now compares the whole 640x480 screen
  (280,850 pixels, palette) of the first room and the message window with the opening text (0 differences; frames taken with `shannara_win.exe`, script lines `snap`). Still open: the animation boxes of the room,
  portrait/bag choice per party member (table 0xADB84: 0x34..0x3B, flags), the verb column and command line, hover labels, scroll arrows and inventory item drawing, buttons' pressed states, the mouse pointer.
* Milestone 3, verbs and held item (2026-12-20): `Screen::showVerbs` (SHAN101.FNT, colour 15 over a colour-0 shadow at +1,+1, from (545,70), 22 apart), `Screen::showCommandLine` (same font outlined 13/0, centred on x = 273, top y = 279;
  verified for one text width only) and `Screen::drawHeldItem` (48x48 icon from SHAN001.PIC, the journal is entry 8, at (565,396)); `test_screen` compares all three with oracle frames (0 differences; env SHANNARA_ORACLE_VERB_FRAME,
  SHANNARA_VERBS, SHANNARA_COMMAND, SHANNARA_ORACLE_HELD_FRAME). Findings: taking the journal puts it in the hand slot and clicking it opens the journal book (full-screen, its own pictures), the pole is not
  taken ("You aren't holding the fishing pole" after a pick-up), so the inventory grid stays empty in the first room and its item drawing (SHAN001 entry 0 slot tile, icons) is still to be checked with a party that carries items.
* Milestone 3, inventory (2026-12-20): `Screen::drawInventory`: a page of ten slots (five a row, two rows) from (190,370), 63 across and 52 down; the slot tile is SHAN001.PIC entry 0 and an item's icon number is
  256 * picture file + entry (Telsek = SHAN000 entry 55, the knife 0x102, the pole 0x101); the list is built by sub_1D970 over the containment tree of the member (newest item first) and drawn by sub_10B70 / sub_80C2C / sub_80D24.
  `test_screen` now includes Jak's knife in the first screen and a five-item strip (0 differences; x < 504, the scroll arrows change shade with the item count and are not modelled yet; scroll offset
  and the two arrow pictures 0x2F / 0x30 of SHAN000 are drawn by sub_10B70 when the list is longer than a page). `Screen::showMessage` no longer clears row 366 (the panel's first row).
  **Oracle bug found and fixed**: four code blocks that the game reaches only through a stored address (`mov edx, offset loc_1D930` = the callback that collects an inventory list, and 0x21D6C, 0x220E0, 0x25DE8)
  were missing from the recompiled program, so the host layer ran them as no-ops and the inventory strip stayed empty (also Jak's knife). They are now entries in `reversing/scripts/extra_entries.txt`
  (regenerate with dump_full.sh / transpile_handlers.py --full / build_full.sh). Frames taken before this fix (strip empty) must be retaken; `win_front.cpp` gained script commands `omove OBJ PARENT+256*SLOT`
  and `callx ADDR EAX` (put objects in the party's hands and redraw: `omove 35 3` / `callx 4262768 3`) and HOST_CALLNAME accepts `0xADDR`.
* Milestone 3, journal (2026-12-20): `Screen::showJournal` draws the first journal page (SHAN007.PIC entry 0 with its palette, colour 254 = 48,9,0 for the red writing; tabs = entries 24, 25, 26, 29, 30 drawn
  transparent at their own positions; SHAN102.FNT: title (string 0 of SHANSTR block 19) colour 0 at (177,43), heading (the place name) colour 254 at (177,86), page number colour 254 centred on x = 316 at y = 413). `test_screen` compares
  it with the oracle (x >= 160, mouse pointer excluded): 0 differences, palette equal. Open: the left page area (x < 160) is drawn by the original as uniform 4x4 blocks whose colour is one of the
  block's own pixels in entry 0 (97.6 % of blocks; not the mean, median, a fixed offset, nor the darkest) - rule not found, so that strip differs from the original (about 35,000 pixels); how the
  journal's content is laid out (entries per page, Find box = entry 27, notes, index), page turning and hover states of the tabs.
* Milestone 3, journal opening animation (2026-12-20): the left page strip is not a picture effect but what the page-opening animation 1910.FLC (9 frames + ring frame, 640x480 FLC) leaves: opening the
  journal (sub_73D1C -> sub_74804 -> sub_74D70 -> sub_74E90 -> sub_74FAC) draws the page, then each frame over it with colour 162 = leave the screen as it is and colour 163 = put back the page picture
  (the table entry's two marker bytes, read by sub_74D70 from the entry at +6 / +8). New `legend/flic.{h,cpp}` (FLI/FLC decoder: COLOR_256/64, DELTA_FLC/FLI, BYTE_RUN, COPY, BLACK); the
  flic palette is not used. `Screen::showJournal(..., opening)` composes it; `test_screen` now compares the whole journal page (0 pixels, palette equal). Oracle script: HOST_WATCH=lo,hi[,] reports who writes
  guest addresses (windowed oracle; the VESA window is at 0xA0000, bank = offset / 64 KB).
* Journal code map (2026-12-20, for the layout work still to do): objh_043 (the journal object's handler) -> sub_73D1C (open: draws page 0x700 = SHAN007 entry 0, plays the animation, then the tabs by sub_786F4 with ids 0x719, 0x718, 0x71A,
  0x71D, 0x71E) -> sub_74914 (draws the page: sets font 2 in the journal window, then for every entry of the _journal_table (22-byte records: +4 string id, +6 picture, +0Ch next, +0Eh / +10h links, +12h page,
  +14h y position) on the current page prints its string with the template at off_C6690 and, where the record has a picture, centres it (display_pic); the heading is printed in colour 254 and the page number with
  wprintf at window position (0x89, 0x172)); journal_render_page? (0x74670) lays entries out (a page is full when the pen reaches y 0x17C or after 12 entries); sub_73C60 registers click regions
  (tabs at x 0x1E0-0x1FE: y 0x33-0x50, 0x50-0x9C, 0x9C-0xB8, 0x130-0x17C, 0x17C-0x1C4; text area x 0-0xB1.. y 0x2B-0x1A7; feather 0x1FE-0x278 x 0x23-0x139) and sub_73BF4 finds the region under the mouse.
* Journal entry pages (2026-12-20): Screen::showJournalEntries is pixel-identical (whole screen) to the oracle for the pages the game shows after the first (game strings: block 19 of SHANSTR.DAT; entries 1-3 on page 2 under the heading
  of the place, entry 4 on page 3 with no heading). Layout facts: heading colour 254 at (184,43); text colour 0, SHAN102, from (177,73) (from (177,43) without a heading); a line is 13 pixels; 4 more between entries; lines after the
  first of an entry start 2 pixels to the right (179); a word goes on a line while pen + width <= 451 (the last fitting line in the game ends at 450, the first line that did not fit would have ended at 452); the page number is black
  (red on the title page), left aligned at x = 314 (the original prints it at window position 137,370). Oracle script: `jadd ID` (journal_add_entry? at 0x47529C), `jdump` (the journal table on stderr). Opening the journal then pressing '+' / '-'
  turns pages (sub_741E4 event 4, key). Not done: the Find box (SHAN007 entry 27, a mouse click on the Find tab), Notes / Index tabs, tab hover states, pages with several places.
* Journal Find box (2026-12-20): the feather (click region 7, sub_75CB0) opens it: SHAN007 entry 28 (302x154 at 133,109) plus a caret (1x13 pixels of colour 251 at 150,124); Screen::drawJournalFind is pixel-identical
  (SHANNARA_ORACLE_FIND_FRAME). Typing and the search result are not traced. Notes / Index tabs (oracle observations): a click on the Notes tab (y 304-380) changes nothing visible on an empty journal; a click on the Index tab (y >= 380)
  plays the page-turn animation again and leaves a different left strip (34,700 pixels differ in x < 312) with the title page's right side unchanged; the index page (journal entry 0xE7, tab 0x71E) needs entries to show text. Open.
* Journal notes (2026-12-20): correction to the previous note: the feather (region 7, sub_75CB0) is the *note* box, not a search: typing text and pressing Enter adds a note (sub_75C14) and jumps to its page,
  headed "Player Notes" (engine string of the exe, colour 254 at 184,43) with the text in colour 0 from (177,60), page number continuing the journal's (4 after 3 pages). Screen::showJournalEntries(..., firstLineY = 60) is pixel-identical
  (SHANNARA_ORACLE_NOTES_FRAME + SHANNARA_NOTES_HEADING). The notes live in NOTES.TXT (sub_73F80 reads it when the journal is built: without the file the index entry 0xE7 is never paginated, which is why the Index tab did
  nothing on a fresh journal). Oracle: `key 72 / key 105 / key 13` type "Hi" + Enter. Still open: the Index page (tab 0x71E, entry 0xE7) still shows no change in the oracle after a note exists; the Notes tab only reacts in index mode.
* Journal Index (2026-12-20, traced): "Index" (event 4, region 5) sets byte_C6699, redraws tab 0x71E and goes to the page of entry 0xE7 = the chain of the player's notes (flag 2), so the Index screen is the notes page already matched
  (page numbers continue the journal's); "Notes" (region 6, only while in index mode) goes back to entry 1. Clicking Index on a notes page changes only the pointer (tab pictures redraw identically). The "Find" tab (region 3) is a
  real search box (SHAN007 entry 27 at 467,78; sub_75334; matches the strings of visible entries case-insensitively with strstr, "Not found" otherwise). What remains different between visits is the left strip: every page change replays a page
  turn through sub_74804 -> sub_74D70 (forward) / sub_74E00 (backward) with an animation, and the strip keeps the residue (up to 35,000 pixels differ in x < 312); those animations are not reproduced yet.
* Journal page turns (2026-12-20): every page change plays a flic over the finished page (sub_74914 draws page, tabs and text first): forward = 1910.FLC (the same as the opening), backward = 1920.FLC (the animation table's
  second entry; names at the table the exe keeps next to "1900.flc"). Rule, as before: 162 leaves the screen, 163 puts back what the page showed before the animation (the page with its text; flic frame 5 of 1920 paints a few
  literal pixels, e.g. column 255, which is why the text must be drawn before the animation). Do not apply the extra ring frame. Screen::playJournalTurn; whole-screen checks: backward turn (SHANNARA_ORACLE_BACK_FRAME, '+','+','-'),
  both forward pages, notes, Find, title: all 0 pixels different.
* Milestone 4, start (2026-12-20): `shannara/game.{h,cpp}` = `Game::command(verb, dobj, iobj)`, the port of run_command? (0x1B7B0) with the exact stage order: room (mode 1), the leader when the actor (word 0xADE98) is not the leader (word 0xADEB0),
  the actor's location when it is not the room, the room again (mode 2), the common pre-check (sub_1E110, not written yet), the indirect object's location (3) and itself (4), the direct object's location (5) and itself (6), then the verb's
  default handler; the first non-zero result wins; the command registers are restored on exit; repeating the same command from inside a handler more than four times is refused with the "now is not the best time" text (result 2; the
  original leaves its depth counter incremented on that path, kept). Handlers register by the index the object record carries (call_object_handler? maps it to code); none are written yet. `tests/test_game` checks the order with synthetic handlers.
  The behavioural specification for the rest: `reversing/scripts/oracle_matrix.py OUT.tsv [objects]` runs every verb against objects in the start state of the original logic (unicorn, 16 s for 2,324 commands) and records result, printed text
  (game text: keep local, game_out/) and state changes (object bytes, flags); the plan is to port handlers in matrix order and diff against that file. Open decision: handlers are 637 + 78 functions of tangled 32-bit code
  (sub_1E110, objh_001 ... in `pseudo_c.py` output); writing them by hand is slow, so a Watcom-32 decompiler pass (structured if/switch + named calls from `all_names.txt`) is probably worth building first.
* Milestone 4 infrastructure (2026-12-20): `ExeImage` (shannara/exeimage) reads the LE exe's pages so engine strings can be looked up by address (`Str::aXxx` constants in tables/engine_names.h, generated by tools/gen_engine_names.py: addresses only, no text); `Game` got the text API (po = print_obj, msg = SHANSTR id, exe = engine string, print = sequential %s substitution) and `tests/matrix_diff.cpp` replays the oracle matrix against the C++ port (baseline: 2,324 of 2,324 rows differ, nothing ported). A whole-function decompiler was tried and dropped: verbs are ported by hand from the asm and the matrix.
* Milestone 4, verbs (2026-12-20): all 78 verb defaults and the common pre-check (sub_1E110 plus the check blocks that sit inside the Take / Put / Give ... handlers) are in `shannara/verbs.cpp`; most were produced with `tools/verb_gen.py` (symbolic reading aid: registers hold expressions, call arguments come from `tools/func_params.py`'s live-register analysis, print_obj/wprintf collapse to `po`/`print` with the arguments in substitution order: the last print_obj result pushed is the first %s) and then checked against the oracle matrix: 2,324 -> 60 rows differ, all of them waiting for object handlers (room/character descriptions, journal, Shella's kiss ...). Stubs: goDirection / goDoor (the room-exit table at 0x217A4), updateRoomLight, advanceTime, delay. Facts: a print_obj flag 0x80 prints by itself (sub_1C94C lists contents with 0x83); format arguments may be %c; object_has_attr(0, n) is false; Take sets points/attr 5 and moves the object into the actor; the default verb byte sits at +1Dh/+24h/+0Ch/+25h (items, containers, props, characters); weight dwords +11h/+14h/+15h, capacity +18h/+19h+4*slot.

## Milestone 4: object handlers (translated)

The 637 object handlers (and the engine code they call: about 2,000 functions of the game layer) are translated mechanically by `tools/handlers_gen.py`
from the decoded instruction listing into register-level C++ (`game_out/gen_objh.cpp`, not committed: it is large and derived from the user's exe).
The generated code runs against `Game`'s memory model (`shannara/runtime.cpp`): saved variables and object records are the live game state, the
command registers mirror the current command, the machine stack is a private region, everything else reads the exe image. Engine services that
are not game logic (graphics, sound, input, saving) are placeholders in `tables/engine_stubs.inc` (`tools/gen_engine_stubs.py`); the matrix test
prints which of them were called. `matrix_diff` built with `-DSHANNARA_GEN_HANDLERS` and the generated file: 2,324 of 2,324 oracle rows match.
Next: replace the generated handlers one by one with readable hand-written ones, starting with the most-used; the matrix is the regression test.

`tools/handlers_readable.py` writes `shannara/handlers_readable.cpp`: 528 of the 637 handlers as goto-style C++ over the Game API (flags, `g.po`, `g.print`, `g.msg`,
`g.world()`), with no game text. It is registered on top of the mechanical translation (`registerReadableHandlers`) and still calls the translated engine
functions through `call_*` wrappers, so it links only together with `game_out/gen_objh.cpp`. `tests/handler_diff.cpp` runs 210,176 commands (every verb x every
object x 3 indirect objects, plus rooms as the current room) through both versions: 0 differ (every command is started from a reset scratch state, including the machine stack);
difference on a prop), everything else matches in result, text and saved state. Handlers whose eax is reused as a scratch register, or that use switches, stay
translated mechanically; commands that loop on input (`get_event`) are abandoned after a stub budget so both versions can be compared.

Milestone 4, other rooms (2026-12-20): `reversing/scripts/oracle_matrix_room.py OUT ROOM` repeats the verb x object scan with the party's room switched (the objects of that room, Jak and the room itself;
`--list` shows the busiest rooms) and `matrix_diff` takes `SHANNARA_MATRIX_ROOM`. Rooms 88 (start), 157, 412, 173, 224, 257, 321, 338, 362, 527, 98: 11 scans, 14,000+ rows, all identical. The scans found
four translator problems that the first room never exercised: the acting character and the leader (words 0xADE98 / 0xADEB0) are set by start-up code outside the saved regions (now Jak by default); six handlers were
rejected for "flags unknown" (the translator now carries the compare across jumps: every jump stores its operands in fa / fb first); indirect calls (callbacks, function tables) go through a generated
`dispatch_by_address`; and code after an epilogue `retn` lost the frame depth (sub_1B5F0, the tree walker behind the room-light test, read garbage), so blocks reached only by later jumps now use the body depth.

All rooms (2026-12-20): `oracle_matrix_room.py --all DIR` scans every room (137 rooms, 31,673 rows: Jak, the room and up to 12 objects of the room) and `matrix_diff` skips rows where the oracle itself gave up ("ERR": a loop that waits for
input). Everything is identical (the last difference, Talk to in rooms 441 and 538, was a handler testing edx, which the original's caller leaves holding the mode: the adapters now pass the mode in edx as well).

Walkthroughs (2026-12-20): `oracle_walk.py OUT SEED STEPS` plays a random command sequence through the original (state carried over; direction commands, teleports to other rooms because the start
region has no way out) and `matrix_diff` with `SHANNARA_MATRIX_SEQ=1` replays it, comparing result, text and the state changes of every step: 5 walks (1,000+ commands, real room changes) identical.
It found that the exe image's tables of pointers (exit kinds, string pointers, the object record table) hold link-time offsets: `ExeImage` now applies the LE fixup records and `Game::rd32` returns
relocated values for image reads; functions reached only through such tables are extra generation roots (`tools/code_table_roots.txt`).

UI oracle (2026-12-20): `port/src/ui_tool.cpp` runs the whole recompiled game headlessly (`HOST_NOSOUND=1`, link against `port/build/rtfull` + `genfull` objects as `build_full.sh` does, minus full_tool/win_front) and feeds it a script
(`wait MS | key N | scan N | move X Y | click X Y | shot FILE.png | peek ADDR LEN | quit`, wall-clock time; see `tools/ui_script_example.txt`). The title screen needs ~12 s, then Enter starts the game
at the fishing spot. This is the reference for the interface work (milestones 3 and 5): screenshots and memory peeks after scripted clicks. The game-logic services still stubbed in the C++ port (get_event, send_event_code,
show_dialog, set_room_music, delay_animate, journal_add_entries) are exactly what this layer drives.

UI oracle notes (2026-12-20): the full build loads the image 0x400000 above its link-time addresses, so `peek` wants addresses + 0x400000 (e.g. the inventory scroll offset dword at 0xA7EA0 is `peek 0x4A7EA0`; it moves in steps of 5 by the
inventory arrows only). The room picture is not scrolled by the mouse: the first seconds show a camera pan of the room (the picture changes between shots 1-3 s apart), so screenshot comparisons must wait until it settles.
The interface runs on Legend's windowing / region library (code above 0x75000: get_region_, make_region_, sub_7D7D4 ...) that the oracle executes natively; the readable port needs those regions as its own
small module (rectangles/polygons from the .RGN files, hit test, enable/disable) before handle_click_event? / handle_move_event? / build_command_line? can be written.

**Picture regions and hover.** `PictureRegions` (picregions.cpp) holds the room picture's click regions: the .RGN scene loaded as `sub_7D8A4` does, plus the enable/disable calls the room handlers make (modes 0x16 and 0x17). `ui_regions_diff` compares the start room's 16 regions and 38 mouse positions with the original (`ui_tool` `regions` / `peek 0x4A7E70`); both match. The window's own region names no object, so hovering empty picture gives 0.

**Command line (milestone 3).** `build_command_line?` (the verb / object text such as "Look at the willow tree" and the command registers) runs as translated code and equals the original for 7,000 fuzz vectors (`tests/build_cmd_diff`, vectors from `reversing/scripts/build_cmd_gen.py`). For that the engine now has the C runtime calls (`strcmp_`, `memmove_`, `memset_`, case functions), `load_string_` and the OBJECT.DAT name pool. Observed in the original (`ui_tool`): clicking a scenery object in the start room runs its default verb (Look = verb 3) and the command line text stays on the picture's bottom edge while the message window is still empty; the registers keep the last command, so a second click combines with them (verb 2, dobj 93, iobj 92 after clicking the branches then the willow). Next: an `Interface` class that ties hover, click, command line, message window and `Screen` together and compare frames after scripted clicks (`ui_tool` `shot`).

**Picture, verb menu and clicks (milestone 3).** `Game` records the room picture and overlays that the translated room entry asks for (`load_pic`, `load_pic_in`); `Interface::drawRoom` draws them and the first room's picture window is pixel-identical to the original (`ui_regions_diff` with `SHANNARA_PICS` / `SHANNARA_ORACLE_FRAME`). `sub_105B0` (the verbs offered for an object) equals the original for all 760 object numbers (`verb_list_diff`), and `Interface::verbMenu` / `Interface::click` reproduce the original's popup flow: a click on an object opens the menu in the right column (rows of 22 from y = 70), a click on a row settles the command through `build_command_line?` (menu verb 7 "Look" becomes verb 3); checked with `ui_tool` clicks for the branches (verbs 3, 1, 8, 25) and the willow (3, 1, 8). Next: run the command and show its text in the message window, the hover label, inventory / held item from the game state, exits for the compass, and the second-object commands ("use X on Y").

**Interface session (milestone 3, finished).** `Interface` is now a playable session: `pointerMoved` / `pointerClicked` / `advance(ms)` / `render(Screen&)`. Hover name, verb menu, command line, compass moves (the Go verb with the direction byte), room changes (`enterRoom` = translated `refresh_room?` plus room handler modes 0x16/0x17), the message window (with the strip a full message leaves over the inventory panel) and conversations are checked against whole 640x480 frames of the original: the start room, 9 other rooms, one real room change (105 east to 106), and the Leah gate conversation (portrait, text box, four lines, redraw at the end). `show_dialog_` queues the dialog; the interface follows the descriptor chain (`word_BBA0E`, 6 bytes: layout/speaker, text, next), text from the message table at `dword_B66F0`, portrait from the speaker table at `word_C2876` (0x4E-byte records, layouts 0x100-0x300 keep the speaker the call named). Picture animations: `load_pic_sequence?`, `sub_79660`, `stop_animation` and `unload_pics` record requests in `Game`; `Interface::advance` runs the `update_animation` state machine (XOR frames on a persistent picture canvas, delays from the pictures' own bytes). Front ends: `shannara_play` (scripted, writes PPM) and `shannara_win_readable` (Win32 window with a 30 ms timer). Not yet: portrait lip-sync animation, voices, sound, branching dialogs (`choice_dialog?`), the journal, save/load, combat.
