# Scripted oracle for the original Gateway

Goal: run the original DOS game headlessly from a text file of commands and
record its text output, so a reimplementation can be compared with it.

## Pieces

* `docs/dosbox-scripted-keys.patch` - patch for DOSBox 0.74-3
  (`src/ints/bios_keyboard.cpp`) that feeds keystrokes from a text file
  through BIOS INT 16h. Build it with the Visual Studio project in
  `visualc_net` (Debug|Win32). Apply with `patch -l` (the file has CRLFs).
* `oracle/run_original.ps1` - generates a DOSBox config, mounts the game
  folder, starts `GATEMAIN.EXE` with the usual `gw.bat` arguments and the key
  script, waits for DOSBox to exit.
* The game's own transcript command (`SCRIPT`, asks for a file name) writes
  everything the game prints to a text file in the game folder. This is the
  text record of a run.

## Environment variables read by the patched DOSBox

| variable | meaning |
|---|---|
| `DOSBOX_KEYS` | key script file (enables the feature) |
| `DOSBOX_KEYMODE` | `poll` = also feed on INT 16h AH=1 polls (needed for Gateway: it polls) |
| `DOSBOX_KEYGAP` | idle polls to wait before the first key of each line |
| `DOSBOX_KEYEXIT` | `0` = do not quit when the script is exhausted |
| `DOSBOX_KEYLOG` | file receiving a feed/consume log (debugging) |

## Key script format

One line = the characters typed followed by Enter. `# comment` lines are
ignored. `{WAIT n}` on its own line = skip n idle polls before the next key.
`{NOENTER}` at the end of a line suppresses the Enter. Special keys:
`{ESC} {ENTER} {TAB} {BS} {SPACE} {LBRACE}`, arrows, `{HOME} {END} {PGUP}
{PGDN} {INS} {DEL}`, `{F1}`..`{F10}`.

## Scripted mouse ({MOVE}, {MDOWN}, {MUP})

The ship console (and other screens of the graphics layouts) are mouse driven. `docs/dosbox-mouse.patch` (on top of the key script patch; `bios_keyboard.cpp`, `mouse.cpp`) adds the
tokens `{MOVE fx fy}` (the mouse position in per mille of the range the program set with INT 33h 7/8, e.g. `{MOVE 133 380}` = 13.3 % / 38 %), `{MDOWN}` and `{MUP}` (left button).
They are performed when the program polls the keyboard (INT 16h) or the mouse driver (INT 33h 3/5/6/0Bh; a program waiting for the button to be released does not poll keys), after
the idle polls of a `{WAIT n}` before them (press and release need a `{WAIT 3000}` between them). The port reads the same tokens from `GW_KEYS` (host_io.cpp, scripted mouse state
for INT 33h when there is no window). DOSBox draws its own mouse cursor into the screenshots: `IGNORE` the rectangle around the position.
The ship console is mode 13h (320x200, 256 colours); DOSBox's screenshots of it are 640x400 (every pixel doubled), the port's too (hwSavePPM).

## Screenshots ({SHOT})

`{SHOT}{NOENTER}` (a key script token) makes the patched DOSBox write the next rendered frame as a binary PPM (640x480) to `shotNNN.ppm` in the folder named by
`DOSBOX_SHOTDIR` (`run_original.ps1 -ShotDir <folder>`); the patch is `docs/dosbox-shot.patch` (DOSBox is built without libpng, so these are PPM files). DOSBox renders the
VGA in 16 bit colour, so colours are reduced to 5-6-5 bits (`src/tools/shotcmp.py cmp` does that on both sides before comparing). Place `{WAIT n}` (idle polls, tens of
thousands for a second or more of real time) before a `{SHOT}`. `src/tools/shotcmp.py` also converts (`png`) and magnifies (`crop`) screenshots.

`oracle/run_shots.sh <keys> [build] [--oracle]` runs the walk on the port (and the original) and compares every shot. The game folder's save files (`GATE*.SAV`) matter: with
any save present the game starts with the dialog "Do you want to RESTORE?" (a space answers No) before the title screen. `run_shots.sh` therefore hides the saves unless the key
script has the line `# NEEDS SAVES`, and puts the original files back after each run (the walks save games themselves). `shots/sav2.keys` walks the save and restore dialogs.

## Findings

* The game waits for keys by polling INT 16h AH=1 (`Events_isKeyPending`) and
  then reading through DOS INT 21h AH=7 (which DOSBox maps to INT 16h AH=10h).
  Feeding only on blocking reads (default mode) therefore never delivers a key.
* Starting position: the very first screen needs one key (any) after the
  intro; then `{F4}` switches to the full-screen text mode, where the output is
  plain text and "- MORE -" pauses are rare (in the graphics layout the
  paging prompt interrupts long descriptions and swallows a key).
* A typical script starts: `{WAIT 4000}`, `{SPACE}{NOENTER}`, `{WAIT 5000}`,
  `{F4}{NOENTER}`, `script`, `<transcript file name>`, then the commands.
* The transcript records the commands (`>look`) and the replies.

## Gateway II

Run with `run_original.ps1 -Game c:\dev\legend\gateway2\game -Exe HOME.EXE -Args ""` (`HOMEMAIN.EXE` refuses to start without `HOME.EXE`).
`HOME.EXE` insists on an install configuration, **`LEGEND.INI`** (tried and rejected: HOME, GW2, GATEWAY2), in the game folder (or `C:\GW2\`), one
`KEY=value` per line: `MOUSE=`, `GAMEDATA=`, `SAVEDATA=`, `MODE=`, `MUSIC=<s> <c> <s>`, `SOUND=<s> <c> <s>` (parsed by the code at 0x22C28 of the
flattened HOMEMAIN image). A file with `MOUSE=OFF`, `GAMEDATA=C:\`, `SAVEDATA=C:\`, `MODE=VGA`, `MUSIC=NONE`, `SOUND=NONE` (CRLF line ends) is
accepted; it is not in the repository (it belongs to the game folder). The intro is a slide show: one space per page, then the game starts at its
graphics layout, where one more space clears the first "- MORE -" before `{F4}`. `oracle/g2_s1.keys` is a complete example that ends in a save
(`HOME_001.SAV`). `-KeepOpen` leaves DOSBox at the DOS prompt (to read error messages); `-Exe` selects the program.
