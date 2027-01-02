# Superhero League of Hoboken (Legend Entertainment, 1994) - reverse engineering

Goal: understand the game well enough to re-implement it (ScummVM style), as done for Companions of Xanth, Death Gate and Shannara.
The copy used is the CD version 1.1 as sold by GOG.

## Layout

| Path | What |
|---|---|
| `slh.idb` | IDA 8.3 database (16-bit, use `idat.exe`) of the flattened executable; git-ignored, rebuilt as below |
| `slh_decoded.exe` | its input: `SLH.EXE` with the overlays laid out flat; git-ignored |
| `slh.asm` | full text listing; git-ignored |
| `reversing/scripts/` | tooling, each file documents its use |
| `reversing/analysis/overlays.tsv`, `stubs.tsv` | where each overlay and overlay call stub is in the flat image |
| `reversing/analysis/names_slh.tsv` | function names carried over from Xanth, with how each was found |
| `reversing/analysis/tables.md` | objects, attributes, handlers, verbs, exits, conversations and saved state: layouts, and the dumps that go with them |
| `host/` | runs the original game on an emulated PC, to compare a rewrite against; see `host/README.md` |
| `src/` | the engine being written; see `src/README.md` |
| `game/` | the game's files; git-ignored |

## Rebuilding the database

From `hoboken/` in Git Bash, IDA closed (a few minutes). It needs `rtlink_decode` from `c:/dev/tools` and Xanth's `../xanth/xanth.idb`.

```
bash reversing/scripts/create_idb.sh
bash reversing/scripts/name_functions.sh
```

After a rebuild, the digest and variable list are refreshed with `extract_digest.py slh.asm reversing/analysis/handler_digest.txt`
and then `dump_saved_state.py`.

Later name tables can be applied with `bash reversing/scripts/apply_to_idb.sh slh.idb reversing/scripts/apply_names.py --export slh.asm`.

## The executable

`SLH.EXE` is a 16-bit real-mode Microsoft C program using the RTLink/Plus overlay manager, like Xanth, but with everything in one file
(no `.OVL`) and the overlay list in the layout `rtlink_decode` calls version 2:

- 57 overlays, listed by 32-byte records at file offset 0x26480. Their numbers run from 2 to 61 with gaps.
- 1,319 call stubs (`call far rtlink_thunk; jmp far target`) from 0x27AC0. A stub names its overlay by position in the list, counting from 1.
- The tool needed two fixes for this (a 64-byte header before the list, and the gaps) and one for a fault it would have caused: the
  overlays' references to the data segment have to follow it to the end of the flat image. `layout.py` checks every stub against the original.

What `init_idb.py` has to do that IDA does not: define the stubs and their targets, give two overlays their own segments, apply the
Microsoft C signatures, and turn `mov reg, imm; push ds; push reg` into string references.

## Relation to Xanth

This is Xanth's engine at about the same stage: the executable even keeps a "Companions of Xanth" version string. BinDiff and the
string/call-graph matcher from the Shannara work (`../shannara/reversing/scripts/match_engines.py`) together named 318 functions, on top
of 133 library functions: object accessors, message decoding, files, windows, fonts, pictures, mouse, regions, lists, palette and saves.
Of those names 196 were found by both matchers independently. A trailing `?` means the name has not been confirmed by reading the code.
Few have been checked by hand, and some have turned out wrong (see `reversing/analysis/tables.md`). Many of Xanth's names are themselves
transfers from Shannara.

## Data files

`python -I reversing/scripts/check_data.py game` runs the Xanth and Shannara readers over them. All of these work unchanged:

| File | Result |
|---|---|
| `HOBOSTR.DAT` | message text: 37 blocks, 3,429 strings, all decode |
| `OBJECT.DAT` | object names: 972 (Xanth has 498 objects) |
| `HOBO_nn.FNT` | 8 one-bit fonts, sizes match exactly |
| `HOBO_nn.RGN` | 4 hotspot files, 653 regions |
| `HOBO_nn.PIC` | 18 picture files, 2,113 entries: PKWARE DCL compressed, 87 stored raw. Room pictures are 264x122 in the 320x200 mode |
| `HOBO_01.MUS` | 82 standard MIDI files, as in Xanth |
| `HOBO_01.VOC` | voices: 1,697 directory offsets (the last is the file size), 4 KB aligned |

Not looked at: `RESTART.DAT` (22,881 bytes, presumably the initial saved state) and `DIALOG.SV0`/`SV1` (64,000 bytes each, one 320x200 screen).
Xanth's `.RS` sound effect files and `.HLP` tutorial have no counterpart here.

## Next

Following the order that worked for Xanth:

1. ~~Find the object table, attribute descriptors, handler table, verbs and exits.~~ Done.
2. ~~Digest the handlers and conversations, and list the saved variables.~~ Done.
3. ~~An oracle: the original running on an emulated PC.~~ Done, in `host/`.
4. The engine, in `src/`: its own copy of Xanth's shared layer. State, object model, turn order, exits and movement, object names, room
   listings, picture and text drawing are in and checked; next are the handlers and the remaining default verbs.
5. The parts Xanth does not have: the role-playing layer (party, combat, equipment), including the meaning of the hero and enemy fields.
