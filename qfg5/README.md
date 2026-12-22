# Quest for Glory V: Dragon Fire – reverse engineering

Goal: a standalone C++ codebase that can run the 1998 Sierra game, to become the basis of a ScummVM engine.
The code in `src/` is C++ (currently written in a plain C-like style)
(ScummVM style: C++11, no exceptions or RTTI in the final engine).
QfG5 is a native Win32/C++ engine (not SCI); see [docs/architecture.md](docs/architecture.md) and
[docs/formats.md](docs/formats.md) and [docs/room_api.md](docs/room_api.md) (how the room DLLs talk to the engine) and [docs/classes.md](docs/classes.md) (the script, message-tree, sound and character classes)
for what has been learned so far.

## Layout

| Path | Contents |
|------|----------|
| `ida/QfG5.asm`, `ida/QfG5.idc` | IDA 8.3 disassembly / name script of `QfG5.exe`, regenerated from the idb (committed). `ida/QfG5.idb` is local only. |
| `annotations/*.tsv` | **Source of truth for names/types/comments** (`addr<TAB>name<TAB>decl<TAB>comment`). Applied to the idb by `tools/ida.py apply`. |
| `tools/` | `ida.py` driver, `ida_apply.py`, helper IDAPython scripts, `gen_tables.py`, `fn.sh` (print one function from the asm). |
| `src/` | The C++ code: `spk.cpp` (archive reader), `rooms.cpp` (room->DLL), `x86.cpp` (interpreter for the room DLLs' code, see [docs/room_trace.md](docs/room_trace.md)), generated `qfg5_flags.h` / `qfg5_rooms.h`, `tools/` (spkdump, roomcheck). |
| `docs/` | Findings. |

## Workflow

```powershell
python tools/ida.py create      # once: build ida/QfG5.idb from D:\GOG Games\Quest for Glory 5\QfG5.exe (~40 s)
# ...edit annotations/*.tsv...
python tools/ida.py apply       # applies names, rewrites ida/QfG5.asm and ida/QfG5.idc
python tools/ida.py run tools/some_script.py   # run any IDAPython script headless against the idb
tools/fn.sh sub_45C690          # read a function from the exported asm
```

Set `QFG5_EXE` / `IDAT` to override the exe and `idat.exe` locations.

## Build and validate the C code

```powershell
cmake -S . -B build -G "MinGW Makefiles"; cmake --build build
build\spkdump check "D:\GOG Games\Quest for Glory 5\DATA\HDNW.SPK"     # also CDN, HDN, CDA
build\roomcheck "D:\GOG Games\Quest for Glory 5"
python tools/gen_tables.py      # regenerate src/qfg5_flags.h and src/qfg5_rooms.h from the exe
```

## Walk around the views

```powershell
build\roomwin "D:\GOG Games\Quest for Glory 5\DATA" 2100
```

Left click looks, right click acts, the arrow keys or dragging turn, Page Up / Page Down change the view, Esc quits. Exits are followed by right
clicking them, as are those doors whose room script is understood; X outlines the walk-in spots and lists every way out with a number, the number
keys take them, Backspace goes back. Exits to the world map (or the M key) show it: click a location to go there, or a landmark to read about
it. The characters a room places on a first visit by day stand, sit and move as it sets them up (left click looks at one, right click talks, with their conversation menus; C hides them); those of rooms
whose setup the trace host cannot finish may be missing. Water, fires, torches and flags that the views animate by themselves move, and
the sea, rivers and lava the rooms set rippling ripple; graphics rooms use to show a change are not drawn. The story state is not modelled, so doors that depend on
the story are open here (by number key) although the game would keep them shut. T plays the next
recorded line of the room (character dialogue, with its caption; V turns the sound off). The game has no recordings for almost all look
and act descriptions.
