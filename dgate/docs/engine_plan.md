# Plan for the C++ engine

Written 2026-12-25 from the tables in `reversing/analysis` and from trying Shannara's file readers on Death Gate's files. No engine code exists yet.
The SVGA version comes first; the VGA version is the last milestone, but the layout is kept apart from the start so that it stays small.

Addresses are of the SVGA `DGATE.EXE`. `?` after a name and "(unconfirmed)" mean the same as in the other documents.

## In short

- **A readable C++11 engine in `dgate/src`**, by the rules of `../xanth/src/README.md`: no exceptions, no RTTI, platform code behind small interfaces, no game
  data or game text in the repository.
- **The readers and window code come from Shannara.** All of its file readers work unchanged on Death Gate's files, except the one for the SVGA videos.
- **The game's own rules are generated once, from the evaluator behind the handler digest**, as readable C++ with our names; what the digest can't express
  cleanly is written by hand.
- **Every step is compared with the original**: rules and conversations in the CPU emulator we already have, screens with DOSBox.

## What we start from

| Part | Known | Still open |
|---|---|---|
| Text, objects, fonts, regions, pictures, music | formats, tested on all files | which colours and positions the screens use |
| 487 objects, 172 exits, 84 verbs, 40 timed events | tables, checked | |
| 470 handlers, 80 verb defaults, 57 exit functions | digest, checked against the machine code | |
| 160 menus, 919 lines, 1,147 texts | tables, checked | the drawing side of `play_scene?`: portraits, lip movement, line list |
| Savegame | layout: 32 + 18,096 + 5,080 + 4 + 48 = 23,260 bytes | meaning of the 32 byte header |
| Main screen, command building, dialogs | function names only | behaviour and layout |
| Puzzle and other special screens | start and end, variables they set | nearly everything inside them |
| SVGA videos | container; the block decoder is `sub_758B0` with the pieces around it (0x75840-0x75CAF) | the block codes |

### File formats, tested

A throwaway program linked with `shannara/src/legend` and `shannara/datafiles` read all files of both versions:

| Files | SVGA | VGA | Result |
|---|---|---|---|
| `DGATESTR.DAT` | 48 blocks, 5,450 strings | same | unchanged reader |
| `OBJECT.DAT` | 487 names | same | unchanged reader |
| `.FNT`, `.RGN` | 11, 21 | 7, 21 | unchanged readers |
| `.PIC` | 61 files, 6,256 pictures | same numbers | unchanged reader, not compressed |
| `DGATE001.MUS` | 153 tunes, all valid XMIDI | same | unchanged reader |
| `.FLI` | 21, every frame decodes | none | unchanged reader |
| `.Q` | 18 + `TEST.Q`, 640x288 | 14, 320x200 | **see below** |
| `DGATE001.VOC` | 2,585 sounds | not in the folder | new reader: u16 count, u32 offsets, then raw 8 bit samples, played at 22,050 Hz by `make_voice?` |

"Decodes" means that the reader accepts the file and the sizes add up. Pictures weren't looked at.

- **VGA `.Q` files are ordinary FLIC animations** and play with the FLI reader.
- **SVGA `.Q` files are version 3 of Shannara's video format** (that one has version 4). The header counts pixels instead of 4x4 blocks and has no audio
  field; the chunks follow at 0x16: one palette, then one full frame each. Shannara's block decoder runs on them but gives a wrong picture, so the
  block codes differ. The VGA videos show what the pictures should look like (`100`-`106` and `113` have the same frame counts as `000`-`006` and `013`).
- The program names `NEXUS.FLI`, which isn't on the CD. The engine must accept a missing animation.

## Decisions

**1. The original's program flow, but no jumps out of functions.** `load_game?` jumps straight back into `main_` (`longjmp`) for restore, undo and restart, also from deep
inside a handler or a conversation. We have no exceptions, so: a request (`restore`, `undo`, `restart`, `quit`) is stored, `Game::leaving()` becomes true, and
from then on output, waiting and moves do nothing until everything has returned to the main loop. Only there is the state replaced. Every loop has to test
`leaving()`. ScummVM's own quit request fits into the same test.

**2. Screens wait for input themselves**, as in the original: conversations, puzzles and dialogs have their own loops around one `waitEvent()`, which also moves
animations and sound along. Turning all of them into state machines would make the code harder to compare and gain nothing in ScummVM.

**3. The game state is a plain struct with our names.** `gamestate` holds the object records and one member per saved variable. A generated table gives the original
address and size of each, for two uses: savegames in the original's format, and comparing states with the emulator. The 158 unnamed variables aren't saved; most
belong to one screen and get their names when that screen is written.

**4. Rules are generated, then frozen.** `tools/gen_logic.py` turns the evaluator's result, not the text of the digest, into C++, one file per source file of the
original (the text blocks 12-31 show which handlers belonged together). 612 of 664 functions have a digest without loops, stack variables or `old X`; these
are the ones to generate. The other 52 are listed at the end and are finished by hand. Once a file has been checked it is edited like any other and no longer
generated. This differs from Shannara, whose rules are a register-level translation that is built locally and not committed.

**5. Conversations stay data.** The four tables become generated C++ arrays of ids. The 136 menu functions and 49 text functions are generated like the handlers.

**6. Text that is only in the program is read from the user's `DGATE.EXE`**: verb names, buttons, messages of the interface, 32 conversation texts. The repository
only has addresses. ScummVM will want a data file instead; `programtext` is the only place that has to know.

**7. No coordinates in the code.** All positions, fonts and picture numbers of the screens are in `layout`, one table per version.

**8. Shared code is copied from `shannara/src`, not moved**, with the commit it came from noted in the README. `shannara/` isn't touched. Later all Later-engine games
can be merged into one `later/` tree, as already planned there.

## Structure

```
dgate/src/
  common/      types, streams, files                         copied from shannara/src
  legend/      messages, pic, font, rgn, surface, draw, textwindow, flic, qvideo, xmidi      copied; qvideo gets version 3
  dgate/       the game, see the table
    tables/    generated: objects, exits, rooms, verbs, events, saved variables, conversations
    logic/     generated, then edited: handlers, verb defaults, exits, events, menu functions
    screens/   one file per puzzle or special screen
  frontend/    play (no window, scripted, writes pictures and states), win32, sdl
  tools/       gen_tables.py, gen_logic.py
  tests/       ctest
```

| Module of `dgate/` | Replaces | Notes |
|---|---|---|
| `gamestate`, `savegame` | object records, `save_regions`, `serialize_state?`, undo | undo is one copy of the state in memory |
| `world` | 0x13740-0x14E98: attributes, containment, `object_move` | |
| `text` | `print_obj`, `wprintf`, `add_score` | the articles and pronouns are those of Shannara (to be checked) |
| `command` | `run_command`, `process_command`, `run_verb_prehandler`, `verb_offered?` | order of the phases: `object_model.md` |
| `rooms`, `time` | `go_to_room`, `go_direction`, `describe_room`, light, events | |
| `conversation` | `play_scene?` (1,272 instructions, the largest function) | logic and drawing separated |
| `mainscreen`, `inventory`, `automap` | `redraw_screen?`, `handle_event`, `draw_map` | |
| `spells` | 0x54000-0x55A72 | the Magic list and the drawing of runes (unconfirmed) |
| `dialogs` | save, options, help | |
| `video`, `sound`, `music` | 0x5D13F-0x5DD82, 0x5E000-0x601C0 | platform side: a mixer and a MIDI/OPL driver |
| `random` | `rand_`: `seed * 0x41C64E6D + 0x3039`, bits 16-30 | must be the same, or comparisons don't work |
| `programtext`, `layout` | | see decisions 6 and 7 |

### Size

Machine instructions of the SVGA program by area, as a measure of the work:

| Area | Functions | Instructions | How |
|---|---|---|---|
| Interface, windows, objects, commands (up to 0x18D8D) | 139 | 9,771 | by hand |
| Rooms, map, saves, dialogs, conversations | 262 | 12,398 | by hand |
| Verb defaults, handlers, exits, events, menu functions | 1,009 | 55,304 | mostly generated |
| Spells | 21 | 1,837 | by hand |
| Special screens, videos, credits | 88 | 9,389 | by hand |
| FLIC, sound, events, palette, pictures | 172 | 7,773 | partly in the copied code |
| Regions, mouse, fonts, windows, video files | 325 | 11,383 | mostly in the copied code |
| Libraries (AIL, C library, graphics driver) | 461 | 16,574 | not needed |

The areas are cut at addresses, so a few functions are counted next door. The handlers are the largest part and the best prepared one; the work is in the 33,000
instructions "by hand".

## Milestones

Each one ends with a check against the original and its own commit.

| # | Milestone | Done when |
|---|---|---|
| 0 | **Set up.** CMake project, copied code, `GameFiles` for both folders, VOC reader. In parallel: get the original to run scripted in DOSBox | a test reads every file of both versions with the numbers above; a script brings the original to the first room and takes a screenshot |
| 1 | **State and tables.** `gen_tables.py`, `gamestate`, `world`, `text`, `random`, savegames | a fresh state equals the program's bytes; a savegame of the original loads and saves back byte for byte; random moves, attribute changes and `print_obj` calls agree with the emulator |
| 2 | **Rules without a screen.** `gen_logic.py`, `command`, `rooms`, `time`. Special screens are stubs | every verb on every object, from the start and from random states: messages, moves, variables and result are the same as in the emulator |
| 3 | **Conversations without a screen.** Tables, menu functions, the order of events in `play_scene?` | all 160 menus walked through at random: lines offered, texts, switches and effects are the same |
| 4 | **Main screen.** Room picture with overlays and animations, text window, inventory, compass, command line, verb menu, automap | the first room and a sample of others equal the screenshots of the original; scripted clicks lead to the same commands. **First version that can be walked around in** |
| 5 | **Conversations and dialogs on screen.** Portraits, line list; save, options, help; spells; undo | screenshots; a game can be saved in one program and continued in the other |
| 6 | **Special screens**, in the order of the story | each is solved by script in both programs with the same result |
| 7 | **Videos, sound, music, voices.** Version 3 of the Q decoder, FLIC scenes, title, endings, credits | the frames equal those of the original decoder in the emulator; every sound starts at the same place |
| 8 | **The whole game.** Walkthrough script to the end, random play in between to find gaps | the state is the same after every step |
| 9 | **VGA version.** `layout` for 320x200, its pictures and videos, no voices | milestones 4-6 again with VGA screenshots, the same walkthrough |

2 and 3 need no picture and can run next to 4. The video decoder of 7 depends on nothing and can be done whenever it suits.

### Special screens

| Where | Function | Instructions, with the functions around it | What |
|---|---|---|---|
| valve (32) | `sub_294E5` | 65 | valve |
| the four hands (119-122) | `sub_31DEB` | 145 | order of the hands; its rules are in the digest already |
| broken pipe (30) | `sub_58AD4` | the largest, about 2,900 | pipe puzzle |
| clock (164) | `sub_56284` | about 870 | clock with buttons |
| books (109, 110, 146-148, 165, 335 and others) | `sub_5A502` | about 1,600 | pages, with animations |
| cave (312), way north | `sub_5B340` | about 980 | board with pieces (unconfirmed) |
| focus (422) | `sub_5BEDD` | about 770 | aiming |
| Duke, zinger, Plaza, ship and others | `sub_5CCAD` | about 950 | view with places to go to, `map_place*_shown` (unconfirmed) |
| steering stone (470) | `sub_5034E` | 154 | departure of the ship |
| catacombs (482) | `exit_fn_56` | in the digest | maze, 10 x 10 cells |

## Checking against the original

- **Emulator (rules).** `verify_digest.py` and `verify_dialogs.py` already run single functions of the program. For milestones 1-3 this grows into a small program that
  keeps the state between calls and runs whole commands, with the drawing and sound functions replaced. The engine's `play` front end reads the same script and
  writes the same list of calls and states; a `diff` is the test.
- **DOSBox (screens).** `c:\dev\dosbox-0.74-3` has our patches from Gateway for scripted keys, mouse and screenshots. Death Gate reads keyboard and mouse
  through interrupts as well, but from protected mode, and runs in VESA mode 101h. **Whether the patches work there hasn't been tried**; that is the first
  thing to find out in milestone 0. Its screenshots have only 5-6-5 bits of colour, good enough for finding differences.
- **If DOSBox doesn't work out**, the way Shannara went is open: recompile the whole program with the tools in `shannara/port`. Much more work, but proven.
- **Never compared**: time and the exact speed of animations.

## Risks

| Risk | What we do |
|---|---|
| The original can't be controlled in DOSBox | tried first; otherwise recompile |
| The generated C++ repeats itself, because the digest writes out both ways of a condition (median 20 lines, but `objh_359` 1,122) | join equal endings when generating; anything still over about 150 lines by hand |
| The digest looks at functions one at a time, so an effect of a called function on a later condition isn't covered | milestone 2 runs whole commands, not single functions |
| The conversation screen hides rules that were only read, not run | milestone 3 before milestone 5 |
| The three program versions (1.0, 1.1, 1.2) may differ in tables and addresses | 1.2.0 only; `programtext` checks the version and says so |
| Shannara's shared code changes meanwhile | copy once; carry fixes over by hand |

## Written by hand: the 52 functions

Loops, stack variables, values changed on the way, or something the evaluator couldn't follow:

- Object handlers (34): `objh_003`, `objh_014`, `objh_024`, `objh_025`, `objh_026`, `objh_027`, `objh_051`, `objh_053`, `objh_054`, `objh_071`, `objh_080`, `objh_174`, `objh_280`, `objh_287`, `objh_320`, `objh_355`, `objh_359`, `objh_360`, `objh_375`, `objh_376`, `objh_377`, `objh_378`, `objh_379`, `objh_380`, `objh_381`, `objh_399`, `objh_410`, `objh_411`, `objh_452`, `objh_453`, `objh_455`, `objh_465`, `objh_468`, `objh_469`
- Verb defaults (4): `verbdef_01_Take`, `verbdef_02_Put`, `verbdef_16_Wait`, `verbdef_58_Apply`
- Exits (3): `exit_fn_43`, `exit_fn_53`, `exit_fn_56`
- Timed events (10): `event_05`, `event_06`, `event_11`, `event_14`, `event_23`, `event_24`, `event_25`, `event_26`, `event_27`, `event_30`
- Room music (1): `room_music_466`

The 51 functions outside these groups (`sub_...`, `play_scene?` and so on) belong to the engine and the special screens and are written by hand anyway.
