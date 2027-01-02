# The original under control

`run.py` starts the original game in a patched DOSBox without a window or sound, feeds it keys and mouse clicks at fixed times, and saves exact screenshots and the
program's variables. This is what the engine's screens and whole runs are compared with. (Single functions are checked with the emulator in `reversing/scripts`.)

```
python oracle/run.py oracle/scripts/look_at_xar.ts            # --vga for the VGA version, --window to watch it
python oracle/state.py show temp/.../answer.state current_verb current_dobj
python oracle/state.py diff room.state answer.state           # what the command changed: variables and object records
python oracle/shot.py png answer.dgs                          # or cmp A B [rectangles to leave out], or sheet OUT.png A B C ...
```

The results of a script are in `temp/dgate/oracle/<name of the script>`. Savegames are in `c1/DGATE` below it, with a new number for every run, because savegames that are already
there change what the game does. `--save FILE` gives the game a savegame to find. Several scripts run at the same time. From the start of
the program to the first command takes about five seconds.

## Pieces

| File | What |
|---|---|
| `dosbox/timed_script.inc` | the addition to DOSBox; the commands of a script are described at its top |
| `dosbox/make.sh` | builds that DOSBox in `temp/dosbox-dgate` from a copy of `c:/dev/dosbox-0.74-3`, which already has Gateway's patches and stays as it is |
| `run.py` | runs scripts; adds `include`, `state` and symbol names (`@current_room`) to the script language |
| `state.py`, `shot.py` | show and compare states and screenshots |
| `scripts/` | `first_room.ts` is the way from the title to the first room, to be included; `look_at_xar.ts` an example of a command; `save.ts` and `restore.ts` save and restore |

- `rooms.py`: compares the engine's main screen with the original's, room by room; see the top of the file. `python oracle/rooms.py 44 --play 3 --set "carry 16"` makes ten random clicks in
  room 44. What the original did is kept in `temp/dgate/rooms`, so only the first run is slow.
  `--talk` compares the conversations, `--menus FILE` runs a file of scripts, each for one savegame: `menus.txt`
  (dialogs), `magic.txt`, `books.txt`, `puzzles.txt`, `places.txt` (map and ship), `films.txt` (story films, arrivals, the end).
- `exchange.py`: savegames of the engine in the original and the other way round.

## Good to know

- `move` also reports the movement to the game, as a mouse does; setting only the position isn't enough for what lights up under the pointer.
- **Runs repeat exactly.** Everything goes by emulated time, the number of cycles is fixed and so is the clock, from which the game seeds its random numbers.
  Changing the DOSBox settings in `run.py` changes timing, so do it for all comparisons at once.
- Gateway's way of feeding keys, when the program asks the BIOS for one, doesn't work here: the game asks DOS. The time-driven script puts keys into the BIOS buffer.
- Screenshots have the palette index of every pixel and the 6 bit palette, not a converted picture. The mouse pointer is in them; move it out of the way.
- Mouse positions are given for a 640x480 screen in both versions.
- The program lies at fixed addresses in memory: `CODE` and `DATA` in `run.py`. `state.py` checks the data with every state it reads and stops if it moved.
- `current_room` has its value before the game begins; wait for `start_room?` instead.
- F2 opens the menu with Save (`s`) and Restore (`r`). With a savegame in its folder the game asks "Restore?" before the first room.
- `state.py` also takes savegames: `diff A.state DGATE000.SAV`.
- Esc in the first room asks whether to quit, so a script must not send one too many.
- `run.py --sound` gives the game a Sound Blaster 16, for sounds and voices. Nothing is heard, but the game waits for them, so conversations take their real time. Without it,
  as in all of `rooms.py`, the game is silent. Music is always off.
