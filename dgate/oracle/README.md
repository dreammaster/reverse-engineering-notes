# The original under control

`run.py` starts the original game in a patched DOSBox without a window or sound, feeds it keys and mouse clicks at fixed times, and saves exact screenshots and the
program's variables. This is what the engine's screens and whole runs are compared with. (Single functions are checked with the emulator in `reversing/scripts`.)

```
python oracle/run.py oracle/scripts/look_at_xar.ts            # --vga for the VGA version, --window to watch it
python oracle/state.py show temp/.../answer.state current_verb current_dobj
python oracle/state.py diff room.state answer.state           # what the command changed: variables and object records
python oracle/shot.py png answer.dgs                          # or cmp A B [rectangles to leave out], or sheet OUT.png A B C ...
```

The results of a script are in `temp/dgate/oracle/<name of the script>`, savegames in `c/DGATE` below it. Several scripts run at the same time. From the start of
the program to the first command takes about five seconds.

## Pieces

| File | What |
|---|---|
| `dosbox/timed_script.inc` | the addition to DOSBox; the commands of a script are described at its top |
| `dosbox/make.sh` | builds that DOSBox in `temp/dosbox-dgate` from a copy of `c:/dev/dosbox-0.74-3`, which already has Gateway's patches and stays as it is |
| `run.py` | runs scripts; adds `include`, `state` and symbol names (`@current_room`) to the script language |
| `state.py`, `shot.py` | show and compare states and screenshots |
| `scripts/` | `first_room.ts` is the way from the title to the first room, to be included; `look_at_xar.ts` an example of a command |

## Good to know

- **Runs repeat exactly.** Everything goes by emulated time, the number of cycles is fixed and so is the clock, from which the game seeds its random numbers.
  Changing the DOSBox settings in `run.py` changes timing, so do it for all comparisons at once.
- Gateway's way of feeding keys, when the program asks the BIOS for one, doesn't work here: the game asks DOS. The time-driven script puts keys into the BIOS buffer.
- Screenshots have the palette index of every pixel and the 6 bit palette, not a converted picture. The mouse pointer is in them; move it out of the way.
- Mouse positions are given for a 640x480 screen in both versions.
- The program lies at fixed addresses in memory: `CODE` and `DATA` in `run.py`. `state.py` checks the data with every state it reads and stops if it moved.
- Esc in the first room asks whether to quit, so a script must not send one too many.
- Not tried yet: sound and voices switched on (`MUSIC`, `SOUND` in `run.py`), which will change the timing of conversations.
