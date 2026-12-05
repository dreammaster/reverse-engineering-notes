# gateway/src - playable C++ Gateway

Rules: C++11 at most, no exceptions, no RTTI, platform code isolated, no game data or game text in the repository, verified against the original
(see `../oracle/README.md` and `../docs/playable-plan.md`).

## Two engine generations

Legend's games came from two clearly separate engines, and shared code should be filed under the generation it belongs to:

| generation | games | interface |
|---|---|---|
| **Early** | Spellcasting 101/201/301, Timequest, Gateway, Gateway II, Eric the Unready | text parser plus a graphics window (menus/buttons are only a front end for the parser) |
| **Later** | Companions of Xanth, Shannara, Death Gate (Superhero League of Hoboken) | picture view driven by verb menu and clicking, no parser |

Where the code lives:

| location | generation | status |
|---|---|---|
| `xanth/src/common` | neutral (files, streams, basic types) | shared by everyone; owned by the Xanth work, **do not change incompatibly** |
| `xanth/src/legend` | **Later** (DCL pictures, Xanth/Shannara resource formats, text window ...) | owned by the Xanth work, read-only from Gateway |
| `gateway/src/early` | **Early** shared code (candidates for Spellcasting, Timequest, Eric) | this directory; may move to a top-level Early library later |
| `gateway/src/gateway` | Gateway only (savegame entity/field tables, entity logic) | |

Differences already found between the generations (evidence for the split):

* Message files: both use the same Huffman string coding with a phrase table, so the decoder is shared (`Legend::MessageFile`). Early ids are
  `(section << 10) | index` (Gateway: u16 section sizes; Gateway II: u32, the same as the Later games), Later ids are `0xF0BBIIII`.
* Pictures: Gateway uses an LZ77+Huffman hybrid with per-video-mode blits (`docs/file-formats.md`), the Later games use DCL / LHA `-lh4-` pictures.
* Game logic: Early games are compiled 8086 code per entity reached through a handler table; the Later games differ (Xanth: object handlers plus
  conversation tables).
* Gateway II sits between the two on the file-format side (u32 section sizes) and is the earlier Early-engine build on the code side.

Anything not yet checked against a second game is generation-specific by default: put it under `early/` or `gateway/`, not in shared code.

## Playing Gateway (Windows)

`tools/build_gen.sh <build dir> [--exclude <list>]` generates the C++ from the disassembly, builds it with the host layer (`gateway/`) and links `gw_run.exe`
(build directories belong under `c:\dev\legend\temp`). Three ways to run it:

| command | what it does |
|---|---|
| `gw_run <decoded exe> play` | **interactive**: a window with the virtual VGA screen (640x480, scaled with the 4:3 aspect ratio), the keyboard and the mouse; the data files (and `GATESTR.DAT`) are taken from the folder of the exe (`GW_GAME`, `GW_STRINGS` override) |
| `GW_KEYS=<keys> GW_GAME=<folder> GW_STRINGS=<GATESTR.DAT> gw_run <decoded exe> run` | scripted: the commands come from a key script (see `../oracle/README.md`), the game's own transcript goes to `GW_LOG`, `GW_SHOTS=<folder>` writes a screenshot at every `{SHOT}` |
| `gw_run <decoded exe> <function> ...` | debugging: calls one function |

The interactive front end is a `HostUI` (`gateway/host.h`): the host asks it for keys and the mouse (INT 16h, DOS function 7, INT 33h functions 0, 3-8, 0Bh) and
gives it a chance to run its message loop whenever the game polls or waits (`frontend/win32ui.cpp`, GDI). The mouse position is in the virtual 640x480 screen.
In this mode `_clock` is real time in milliseconds (the delays of the game, like the 300 ms of a double click), otherwise a virtual clock keeps the runs reproducible.
Things that are the original's behaviour and not bugs: the mouse pointer is hidden until the mouse moves (a click while it is hidden is swallowed), and after
a click on a verb the left list shows the words that can follow it ("off", "out" ... after "Take").
`GW_MOUSEDBG=1` logs the mouse driver calls.
