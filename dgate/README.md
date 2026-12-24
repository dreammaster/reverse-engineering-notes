# Death Gate (Legend Entertainment, 1994) - reverse engineering

Goal: understand the game well enough to re-implement it (ScummVM style), as done for Companions of Xanth and in progress for Shannara.
Work concentrates on the Super VGA version (`game/DGATE`); the VGA version (`game/DGATEVGA`) follows later.

## Layout

| Path | What |
|---|---|
| `Dgate.idb`, `DgateVGA.idb` | IDA 8.3 databases (32-bit, use `idat.exe`) of the 1.2.0 executables; git-ignored, rebuilt as below |
| `Dgate.LE`, `DgateVGA.LE` | the input files of the databases, cut out of the game's EXE; git-ignored |
| `Dgate.asm`, `DgateVGA.asm` | full text listings; git-ignored |
| `docs/engine_plan.md` | **plan for the C++ engine**: decisions, structure, milestones, risks |
| `src/` | **the engine**: `src/README.md`, progress in `src/docs/milestones.md` |
| `oracle/` | the original game, run from scripts in DOSBox, to compare with: `oracle/README.md` |
| `reversing/scripts/` | tooling, each file documents its use |
| `reversing/analysis/object_model.md` | **objects, handlers, verbs, exits**: the tables, the attributes, and how a command runs |
| `reversing/analysis/handler_digest.md` | **what the handlers do**: how to read `handler_digest.txt`, `handler_features.tsv` and `variables.tsv` |
| `reversing/analysis/dialog_digest.md` | **the conversations**: how they run, and how to read `dialog_digest.txt` and `dialog_*.tsv` |
| `reversing/analysis/*.tsv` | the extracted tables, listed in `object_model.md` |
| `reversing/analysis/names_*.tsv` | function names carried over with BinDiff, with similarity and source address |
| `game/` | contents of the CD; git-ignored |

## The executables

`DGATE.EXE` is a 32-bit Watcom C program with DOS/4GW bound in front of it, like Shannara. There are no RTLink overlays, so nothing needs
flattening: `extract_le.py` cuts out the MZ stub + LE image at file offset 0x344A4 and IDA's own loader does the rest.
Code is object 1 at 0x10000, data and stack object 2 at 0x80000.

Both version folders have the same three builds. The databases are of `DGATE.EXE`; the others are not analysed.

| File | Version string |
|---|---|
| `DGATE.EXE` | 1.2.0 02-14-1995 |
| `DGATE11.EXE` | 1.1.0 10-24-1994 |
| `DGATE10.EXE` | 1.0.0 10-23-1994 |

## SVGA and VGA versions

`DGATE` is the Super VGA version: it requires VESA mode 101h (640x480x256) and says so in an error message the VGA executable doesn't have.
Room pictures are 528x293, against 264x122 in `DGATEVGA`: scaled by 640x480 : 320x200.

- **Identical files**: `DGATESTR.DAT` (text), `OBJECT.DAT`, all `.RGN`, music, sound drivers, help, the fonts both have, and the pictures 020-028, 060-064,
  066, 067 and 069.
- **Different**: the other `.PIC` files. The `.Q` videos are numbered 100+ in the SVGA version and 000+ in the VGA one;
  the VGA ones are ordinary FLIC animations, the SVGA ones an earlier version of Shannara's Q format. The SVGA version has four additional fonts
  (100, 101, 110, 113). `.FLI` files and the 409 MB voice file `DGATE001.VOC` exist only in the `DGATE` folder.
- **Code**: BinDiff pairs 2,450 functions, 2,392 of them identical. About 35 differ noticeably, nearly all in graphics (0x60000-0x68000 and
  0x71000), timer and layout code. The region files are the same although the resolution isn't, so the VGA build presumably scales coordinates.

So the second version should indeed be a matter of a graphics layer and layout tables, not of game logic.

## Rebuilding the databases

From `dgate/` in Git Bash, IDA closed (well under a minute each):

```
bash reversing/scripts/create_idb.sh game/DGATE/DGATE.EXE Dgate
bash reversing/scripts/create_idb.sh game/DGATEVGA/DGATE.EXE DgateVGA
bash reversing/scripts/apply_to_idb.sh Dgate.idb reversing/scripts/apply_names.py
bash reversing/scripts/apply_to_idb.sh DgateVGA.idb reversing/scripts/apply_names.py
bash reversing/scripts/apply_to_idb.sh Dgate.idb reversing/scripts/apply_symbols.py --export Dgate.asm
bash reversing/scripts/apply_to_idb.sh DgateVGA.idb reversing/scripts/apply_symbols.py --export DgateVGA.asm
```

To add names, edit `reversing/analysis/manual_symbols.tsv` (SVGA addresses), then regenerate the symbol tables for both databases, which finds
the VGA addresses by itself, and repeat the last two commands:

```
python reversing/scripts/dump_tables.py
python reversing/scripts/digest_handlers.py
```

The name tables were made with `bindiff.sh` and `make_bindiff_names.py`: Shannara -> Dgate -> DgateVGA. A trailing `?` marks a name that is
likely but not confirmed by reading the code. `survey_code.py` lists suspicious spots in a database.

`init_idb.py` repairs what IDA gets wrong here:

- Numbers taken for addresses. The image is linked at 0x10000, so constants (0x10101, the VGA window 0xA0000) look like addresses, and one had
  split a function near `main_`. Every real pointer in an LE has a fixup, so IDA's guessing is switched off.
- Computed calls followed to bogus targets, past the end of a table or through a biased index (`call [table - 0x8000*4 + eax*4]`).
- Shared function tails. Watcom merges identical function endings; IDA gave them to only one of the functions and cut off the one running into it.
- Functions reachable only through pointers, and linked but unused library code.

## State

2,475 functions in `Dgate.idb`, all code belongs to a function. Named are most engine and library functions, and the game layer's
470 object handlers (`objh_NNN`), 57 computed exits, default verb actions (`verbdef_NN_Name`), 40 timed events, object accessors and command
processing. What the handlers do is tabulated in `handler_digest.txt`, checked against the machine code with an emulator. The 202 saved variables
among the 367 they use have names; the other 158 without one are mostly state of the interface and of animations.
The 160 menus and 919 lines of the conversations are tabulated and checked in the same way.

The text in `DGATESTR.DAT` has Shannara's format; `../shannara/reversing/scripts/shanstr.py` reads it unchanged (48 blocks, 5,450 strings).
A message id is 0xF0BBIIII, block and index; the blocks correspond to the game's source files.
