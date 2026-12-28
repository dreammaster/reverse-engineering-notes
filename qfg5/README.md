# Quest for Glory V: Dragon Fire – reverse engineering

Goal: a standalone C++ codebase that can run the 1998 Sierra game, to become the basis of a ScummVM engine.
The code in `src/` is C++ (currently written in a plain C-like style)
(ScummVM style: C++11, no exceptions or RTTI in the final engine).
QfG5 is a native Win32/C++ engine (not SCI); see [docs/architecture.md](docs/architecture.md) and
[docs/formats.md](docs/formats.md) and [docs/room_api.md](docs/room_api.md) (how the room DLLs talk to the engine) and [docs/classes.md](docs/classes.md) (the script, message-tree, sound and character classes); [docs/combat.md](docs/combat.md) how combat works and how much of it is ported
for what has been learned so far.

## Layout

| Path | Contents |
|------|----------|
| `ida/QfG5.asm`, `ida/QfG5.idc` | IDA 8.3 disassembly / name script of `QfG5.exe`, regenerated from the idb (committed). `ida/QfG5.idb` is local only. |
| `annotations/*.tsv` | **Source of truth for names/types/comments** (`addr<TAB>name<TAB>decl<TAB>comment`). Applied to the idb by `tools/ida.py apply`. |
| `tools/` | `ida.py` driver, `ida_apply.py`, helper IDAPython scripts, `gen_tables.py`, `fn.sh` (print one function from the asm). |
| `src/` | The C++ code: `spk.cpp` (archive reader), `rooms.cpp` (room->DLL), `x86.cpp` (interpreter for the room DLLs' code), `roomvm.cpp` / `roomengine.cpp` (the engine the rooms run on, see [docs/room_trace.md](docs/room_trace.md)), generated `qfg5_flags.h` / `qfg5_rooms.h`, `tools/` (spkdump, roomcheck, roomwin, vmcheck and more). |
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
python tools/worlddata.py       # regenerate src/world_data.inc (needs the unicorn module), see docs/world.md
```

## Play

```powershell
build\roomwin "D:\GOG Games\Quest for Glory 5\DATA"
```

Without a view number the game starts as the original does: the films (Esc skips one), the main menu, making a character, and the first room.
Below the view is the bar with health, stamina and mana, the day and time and the money; click the portrait for the hero's sheet and the pack
to open it. Esc brings up the control panel: save under a name, restore, quit to the menu, or
open the Controls page for the difficulty and the three volumes. When the hero dies the death
screen offers the last autosave, a saved game of your choosing, or quitting. Saved games are `*.sav` files in the directory roomwin is run from, and `autosave.sav` is written where the original saves itself.
A Paladin is played by importing a character of Quest for Glory IV (the game's `IMPORTS\Paladin.sav` is one). See [docs/frontend.md](docs/frontend.md) for what follows the
original and what does not.

Optional changes to the game, such as skill costs, unlimited health or the Mystic Magnet's destination, go in `qfg5-options.ini`: see
[docs/options.md](docs/options.md). What is still missing is listed in [docs/todo.md](docs/todo.md).

## Walk around the views

```powershell
build\roomwin "D:\GOG Games\Quest for Glory 5\DATA" 2100
```

Each room runs the code of its DLL, so what a click does, who is there, what they say and offer in conversation menus, which graphics show
and where doors lead are the game's own, and characters walk where their room sends them. Story flags and the inventory are kept from room to room. Left click looks and right click acts or
talks, the arrow keys or dragging turn, Page Up / Page Down change the view, C hides the characters, Esc opens the control panel. X outlines the walk-in spots
and lists every way out with a number, the number keys take them (also those the hero cannot yet get to), Backspace goes back. Exits to the
world map (or the M key) show it: click a location to go there, or a landmark to read about it. T plays the next recorded line of the room
(character dialogue, with its caption; V turns the voice off). The game has no recordings for almost all look and act descriptions. The
rooms' sound effects and the music are played; S turns all sound off. Shops list their wares as a menu, for buying and
selling; G hands the hero 100 drachmas to try them. I opens the pack: pick an item, then left click a character or thing to use it
(right click puts it away). F5 saves and F9 loads (`roomwin.sav`). H prints the hero's statistics; skill checks can now fail, and tire the hero. The hero is a fighter unless
`--class mage`, `thief` or `paladin` says otherwise; rooms offer and allow different things to each.

Fights: right click a monster (or press A) to attack, Z for the weapon's other attack, B to block, Q and E to step aside, Y to throw
a dagger or spear. A mage casts with F (Flame Dart), L (Lightning Ball), O (Force Bolt) and P (Protection); N chooses among all the spells
and paladin abilities the hero knows and K uses the one chosen, on the foe in view or else on what the pointer is on (Open a lock, Fetch
something out of reach); a spell picked from the pack is cast where you click. R takes a pill or potion that would help. To wear or wield something else,
pick it from the pack and click on the empty scene.
Monsters in the wilds and dungeons start on their own when the hero is near; townsfolk only fight when attacked (with `attack n` in a
script) or when their room says so. See [docs/combat.md](docs/combat.md) for what is exact and what is approximate.

```powershell
build\vmcheck "D:\GOG Games\Quest for Glory 5\DATA"    # run every room and report faults
```
