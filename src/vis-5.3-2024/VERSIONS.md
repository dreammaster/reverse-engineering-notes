# Engine 5.3: versions, differences and the log of the work

The tree follows **Not Another Weekend** (5.3 / 1238, 15 Jan 2024). Where Nine Noir Lives (5.3.2 / 1243, 19 Jul 2024; notes in
`VERSIONS-ninenoirlives.md`) and Dude, Where Is My Beer? (5.3.5 / 1247, Jun 2025, stripped) differ, the code tests `g_engineBuild`
(`AppGlobals.h`; `EngineBuild` has to get the 5.3 builds when the first difference is implemented), as in `../vis-5.0.1-2017`.

## What was done (3 Dec 2026)
- The tree is a copy of `../vis-5.0.3-2023` (the files under git, without its notes about Night of the Rabbit's audio and Deponia 1).
- The version line of the log says 5.3 / 1238 / Jan 15 2024. `manifest/` is Weekend's data model (see `README.md`).
- **The VIS5 reader is in `baselib/composedfile`** (`TComposedFile::InitEntries` reads "VIS3" and "VIS5"; 5.3 accepts 999,999 entries for both):
  the directory of hashes and records `{container, offset, size, flags}` with absolute offsets (`SEntryInfo::container`), `IsVis5()`,
  `GetHashes()`, `FindEntry(path)` and `HashName(path)` (the one-at-a-time hash in 64 bits that names the entries: found in
  `GetComposedFileInfo`, it matches 8,371 of Weekend's 8,384 entries with the paths of its project). `TComposedFileManager::IsComposedFile`
  accepts both magics. `tests/vis/vis5test.cpp` builds a VIS5 file and reads it back (the entries, by path, through `GetMemoryFile` and
  `Open`); with `VIS5_FILE=<naw.vis or NineNoirLives.vis>` it reads the real directory (8,384 and 33,010 entries; Weekend's
  `Interface/Notemap/Notemap_2024_JANUARY.webp` comes out as a WebP of 162,670 bytes). The VIS3 tests (`containertest`, `compmgrtest`) pass.
- Not done of the container: the manager (`TComposedFileManager`) does not look entries up by hash yet (the original keeps the hashes and
  records of a compiled game's main container in `s_hashes`/`s_files`, `GetComposedFileInfo` hashes the path), nor open the other files of
  Nine Noir Lives (`entry.container` is not mapped to a `.vc`/`.vs`/`.vt`/`.vi` file yet).
- Nothing else is changed: it does not load Weekend's data yet.

## What the data of Weekend needs (read from the executable and the project, `/VERSIONS.md` "Engine 5.3.x")
1. **The container** `VIS5`: done in `TComposedFile` (above); the manager's lookup by hash and the volumes of Nine Noir Lives are left.
2. **The project** is the binary one (`VBIN` entry, zlib): `datastruct/binaryProjectReader.cpp` has to read the marker `0x06054AB6`
   (project type), the Game object's last-modified stamp and the versioned id of a table with the marker `0x06054AB6`, project version
   205, and the larger id limit 0x3AB (5.0.3: 0x371). `tools/vbin.py` reads all of Weekend's project with the 5.3 schema.
3. **The schema** (`manifest/schema_*.tsv`): the new classes `TTComponent` and `TTCurve`, about 50 new fields and three removed ones, in
   `vstables/` (`records.h`, `fieldIds.h`, `xmlNamesData.h`). The kinds of field (`eTypeData` 0-20) are unchanged.
4. **The component model**: objects, buttons, characters, interfaces and scenes have lists of components (`TTComponent`: type, a
   JSON-like data string, links, a sub object); the classes of the executable `TObject`, `TItem`, `TButton` ... are not in 5.0.3
   (`/VERSIONS.md`; `python tools/symdiff.py rabbit <Weekend's visplayer>`). Also new: Box2D, antlr4 (a script parser, `TTokenStream`),
   `TPictureSVG`, `TMXRenderer`, `TCurveCache`; Spine is gone.
5. Images are WebP only (the 5.0.3 tree already links libwebp), movies are Matroska (WebM), sounds Ogg.

## Order of work
Container reader (port of `tools/vis5.py`) -> `BinaryLoad` with the 5.3 stream and schema -> the loader runs on Weekend's project ->
the component classes -> the player reaches the first scene -> the differences of 5.3.2 (Nine Noir: about 10 methods and 16 functions
by `symdiff`) -> 5.3.5 (Dude is stripped: match its functions by fingerprint against Nine Noir's names).
