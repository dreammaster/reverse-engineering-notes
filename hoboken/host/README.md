# The original game on an emulated PC

Runs the unmodified `game/SLH.EXE` under the [unicorn](https://www.unicorn-engine.org/) CPU emulator (`pip install unicorn`, tested with 2.1.4),
so that anything rewritten can be compared with what the original does. Only what is below the program is emulated: DOS, the BIOS
video, keyboard and timer calls, the mouse driver and the VGA ports. The game's own overlay manager loads the overlays; nothing is
translated or patched.

This differs from Xanth's host, which lifts the listing to C++ (`xanth/engine/host`). Emulation needs no lifter and cannot
mistranslate, and the scripted tests take seconds; what it does not give is code that could later be edited into the engine.

| File | What |
|---|---|
| `machine.py` | the PC. Files are read from `game/` and never written there |
| `game.py` | runs the game: clicks, keys, screenshots, the printed text, calls into the code, snapshots; also a script runner |
| `test_host.py` | boots to the first room and checks the reverse engineering against the running game |
| `test_engine.py`, `test_turn.py`, `test_names.py`, `test_graphics.py` | compare `../src` with the running game; see `../src/README.md` |

```
python host/test_host.py                 # from hoboken/
python host/game.py script.txt
```

A script that skips the intro, looks at the storage cabinet and saves the screen:

```
wait 200
key esc
wait 150
key esc
wait 150
key esc
wait 300
click 20 32          # "Look at"
click 110 60         # the cabinet
text
shot screen.png
```

`game.py` documents the other commands. Runs are deterministic: the clock the game reads is counted in emulated timer ticks.

## What was checked

`test_host.py`:

- a command given with the mouse answers as `handler_digest.txt` says;
- the 744 object records in memory match `objects.tsv` (one room record has changed by the first room), and the game's own
  `object_get_location` agrees for the 521 objects that have a location;
- all 135 responses of the form "in phase 6, for this verb, print this message and return 1" that the digest states without conditions
  are what the handlers do. Responses that depend on game state are not covered;
- a call into an overlay (`go_to_room`) draws the room.

## Things to know

- The host supplies its own `LEGEND.INI` without sound: no sound card is emulated, so music, effects and speech are silent.
- The program is loaded at segment `0x800`, not `0x1000` as in `slh.idb`, because it needs the memory. `Machine.ea()` and `Game.data()`
  translate addresses.
- The game looks at the pointer only now and then, so a click takes a while (`Game.click` allows for it).
- Calls are injected where the main loop polls for input (`0x102C0`), so they work only while the game is waiting there. The injected
  call is a real `call far`: the overlay manager reads the instruction before a return address when it moves code.
- An overlay function with no call stub is reached through a neighbour's (`call(..., near=)`); a function that waits for the player is
  let through with `clicks=`.
- `snapshot()` and `restore()` cover memory, the screen, the palette and the emulated DOS files. CPU registers are not part of it: take
  and restore snapshots between calls.
- `Game.capture()` is `mute()` that also collects the text, as formatted, before it is broken into lines.
- `Game.mute()` makes the text routine return at once. Use it for long runs of calls, so a full text window never waits for a key.
