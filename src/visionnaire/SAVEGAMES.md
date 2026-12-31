# Savegames that the original players load

A savegame lists, for every table it holds, the ids of the fields its records have. The original player of a release knows
only the ids below the size of its field lookup table (`TVisionaireGame::InitWithVersion`) and refuses a savegame that names
another field or table (`make_structure`). This engine's schema is that of all releases together, so what it wrote for an
older game did not load there. It now writes what the game's own engine writes: `savegameFormat()` (`vstables/fieldIds.h`)
gives the project version and the id limit, and `TVisionaire::BinarySave` leaves out the rest. Game data are not affected.

## Per release

| Engine | Games | `g_engineVersion` | Version in the save | Ids below | Fields in a save | Left out of this engine's schema |
|---|---|---|---|---|---|---|
| 4.2.5 | Deponia 2 and 3, Whispered World SE, Harvey's New Eyes | `k425` | 0xB2 (178) | 0x31A (794) | 174 | 794, 795, 801, 802, 805, 812, 813, 840, 841, 842, 855, 941; tables Shaders, AudioBusses, Events |
| 5.0.1 | Deponia 4 (2017), Deponia 1 (2019), Pillars | `k501d2017`, `k501d2019` | 0xBA (186) | 0x348 (840) | 181 | 840, 841, 842, 855, 941 |
| 5.0.3 | Night of the Rabbit, Anna's Quest, Chains of Satinav | `k503` | 0xC0 (192) | 0x372 (882) | 192 | 941 |
| 5.3 | Not Another Weekend | `k53`, data version 0xCD | 0xCD (205) | 0x3AC (940) | 198 | 942, 943, 946 |
| 5.3.2 / 5.3.5 | Nine Noir Lives; Dude, Where Is My Beer? | `k53`, data version 0xCF | 0xCF (207) | 0x3B8 (952) | 201 | none |

The two releases of 5.3 share `k53`; the version of the game's data (`g_projectVersion`) tells them apart. Ids 941 to 943 are
`CharacterWaySystem`, `CharacterScaleX` and `CharacterScaleY`; 794 to 855 are the shader, overlay, per-axis scale, float value,
saved action value and audio bus fields.

## How this is known

- **The originals' tables** (disassembly): the limit and the constructor's version from each executable's
  `TVisionaireGame` (Dude is stripped: its `make_structure` compares with 0x3B7 as Nine Noir's does, and its data are
  0xCF), and the fields of a save from each executable's `InitType` functions (`tools/extract_schema.py`,
  `extract_schema53.py`). Deponia 4's 583 fields are the same as Deponia 1's, savegame flags and versions included.
- **A save of an original** (data): the Windows Deponia 1 (build of 30 Apr 2019) has the 181 fields derived from the
  listing. This engine loads its mid-game saves and writes them again byte for byte.
- **Saves of this engine** (run): for Deponia 1, 2, 3 and 4, Night of the Rabbit, Weekend, Nine Noir Lives and Dude, a new
  save has the version and exactly the fields above, loads in this engine and in the per-release player, and is written
  again byte for byte.

## Not verified, not done

- Only Deponia 1 has an original save to compare with, and no new save has been opened by an original executable. For the
  other releases the evidence is the disassembly.
- The checks used saves made near the start of each game (Deponia 1: also the original's mid-game saves).
- **The Whispered World of 2009** is unchanged: it writes the same binary savegame as 5.0.1. `TWW.exe` has no binary (`VBIN`)
  format, so it cannot load it. Its saves (`vtp_savedata%d.xml`) are presumably XML with the fields named `T<number>`;
  writing them needs the 2009 schema from that executable.

## Loading

- Saves of the originals carry the older version of their engine. `BinaryLoad` takes the release's own version as current
  (before, it rebuilt the schema for that version under the loaded objects).
- 4.2.5 has one scale for an object: `TVisionaireGame::LoadSaveGame` sets `ObjectScaleX` and `ObjectScaleY`, which the
  objects are drawn with, from `ObjectScale`.
- Other fields that are left out are not in the data of those games, and keep the value they have when the save is loaded.
- A save written before this change still loads here. Load it and save again to get one that the original loads.

## Script variables piled up across load and save (an original bug)

The script variables are records of table 34, made anew by `SaveGlobalScriptVariables` for each save. `SaveGame` empties
the table after writing; a load empties it before reading, and nothing does after `LoadGlobalScriptVariables` has put the
values back. So the first save after a load holds the loaded records and a new set, and a chain of loads and saves grows
(Deponia 1: about 1,550 records and 83 KB each time). The originals do the same: in the executables of 4.2.5, both builds
of 5.0.1, 5.0.3, 5.3 and 5.3.2, `SaveGame` and the start of a load are the only places that empty the table, and
`TraverseTable` makes new records without looking for old ones. A save that is not the first after a load is clean again,
which is why it shows little in play.

`WORKAROUND` in `TGameControl::Load`: the table is emptied once the variables are restored. A save that has grown loses the
extra records when it is loaded and saved again. (The numbered saves in the Windows Deponia 1's folder are no evidence about
the original: most are saves of the reconstructed player, copied there on 27 Nov 2026.)

## For the ScummVM engine

1. `vstables/field_ids.h`: add `SavegameFormat` and `savegameFormat()`.
2. `datastruct/binary_project_reader.cpp`, `BinarySave`: when `saveGame`, write `format.version` instead of `_version`; skip
   fields and tables with an id of `format.numFieldIds` or more, both in the structure at the head and in the records (six
   places: the Game's fields twice, a table twice, a record's fields twice).
3. The same file, `BinaryLoad`: do not call `InitWithVersion` / `CreateTempData` for a savegame whose version is
   `savegameFormat().version`.
4. `vstables/visionaire_game.cpp`, `LoadSaveGame`: the `ObjectScaleX` / `ObjectScaleY` refill.
5. `vsplayer/control/game_control.cpp`, `Load`: `ResetActiveData(eVisionaireTable::kValue34)` after
   `LoadGlobalScriptVariables` (the script variables above).

To try a ScummVM save in an original, take the data without ScummVM's own block (the original ignores it) and name it
`savegameNN.dat` with the same number: the entry names inside include it.
