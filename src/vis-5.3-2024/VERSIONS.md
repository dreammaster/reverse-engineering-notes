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
- **The manager looks files up by hash** (read from `GetComposedFileInfo`, `GetComposedFile`, `TComposedFile::Open`/`GetMemoryFile`/
  `InitEntries` and `FileExists` of Weekend's executable): in a compiled game the first VIS5 container read that is not the savegame
  container (the main one) keeps its hashes and records in a shared table (`TComposedFile::s_sharedHashes`/`s_sharedEntries`: the original's
  `s_hashes`/`s_files`) and has none of its own; a name that is not a reference (`x.webp#g#-01#00001#`) is hashed (the reference suffix
  cut off) and found there: `TComposedFileInfo{entryIndex = its place, volume = its container, type = kEmbeddedInExecutable}`;
  that type is the "manual" container number `volume` (`s_manualContainers[volume - 1]`, made from the game's `GameContainers` list,
  field 803: Weekend has one, `naw.vis`), which reads the entry of the shared table at `entryIndex` from its own file (a volume file of
  Nine Noir Lives, "VIS5" and the count -1, has no directory and is only data). `FileExists` of a compiled game is true for a name of the table too.
  `tests/vis/vis5test.cpp` covers it with a main container and a second volume, and with the real `naw.vis` (the same image through the
  manager). **Not done:** Nine Noir Lives' volumes were not read (its directory is: 33,010 entries in 175 containers); `PreLoad` hands `GameContainers` on (below).
- **`BinaryLoad` reads the 5.3 stream and the schema is the 5.3 one** (read from `TVisionaire::BinaryLoad` and `TVisionaireGame::TVisionaireGame`/
  `InitWithVersion` of Weekend's executable):
  - the stream: an optional marker `0x06054AB6` before the project type (with it the Game object has an `int` last-modified stamp before its
    fields, `TVisionaireObject::SetLastModified`), project version **205 (0xCD)** (5.0.x: 0xC0; a different version runs `InitWithVersion` and
    `CreateTempData`), the id limit of the schema tree **0x3AB** (5.0.3: 0x371), and per table the int that 5.0.x skipped is `0x06054AB5`, or
    `0x06054AB6` followed by the table's versioned id (`TTable::SetVersionedId`, only for a file that is not a savegame and an id >= 0; 5.0.x
    set -1 for every table, 5.3 sets what the file has). A record is still name, id, order, last-modified, fields.
  - the schema (`manifest/` and `vstables/` are made with `tools/extract_xml_names53.py`, `tools/extract_schema53.py` and the same generators
    as 5.0.3, `tools/gen_records.py`, `gen_field_ids.py`, `gen_xml_names.py`; the generators reproduce 5.0.3's `vstables` from its own manifest
    except the hand-added methods of `records.h`, which are kept): 46 classes (5.0.3: 44; new `TTCurve` (table 42, description 894) and `TTComponent`
    (table 43, 898)), 673 fields, 899 XML names (ids 1-58 and 100-940). From 5.0.3: 57 fields added (ids 0x36F-0x3AB: the component and curve
    lists, `GameBehaviours`, `GameLeftClickBehaviour`, `ButtonOffset`, `GameFadeCenter`, `GameMinimumTurnAngle` ...), three removed
    (`ButtonVisibility` 879 and `InterfaceScale`/`InterfaceRotationCenter` 880-881 of Night of the Rabbit, whose ids now name other fields; the
    new `ButtonVisibility` is 0x378), `TTObject` field 467 ends in version 198, the fields `AnimationParts`, `ParticleMaxLife`,
    `ParticleContainerCameraZoom`, `FontKerning` and `AnimationModelFile` are still there, and the XML name of id 3 is `top` (5.0.3: `t`).
    A field of a savegame class can be a link too: `TTypeData(..., eSaveGame, in, out, saveIn, saveOut, eVisionaireTable link)` has the link
    as its last argument (`TTAnimation` 576 and `TTScene` 838 use it); the 5.0.3 assert on the savegame range is gone.
  - `TVisionaireGame`: 44 tables (`CreateTables(0x2C)`), the two new `AddTable` calls (893 `eCurves` 42, 897 `eComponents` 43), the type
    lookup table of 0x3AC entries, `TTCurve`/`TTComponent::InitType` after `TTBlock`; the version is 0xCD.
  - `OnCreate`/`OnInit` of the records (`tools/cmp_callbacks53.py` lists the field ids a callback sets in the listing against the tree's): new
    `TTBlock`, `TTComponent`, `TTCurve` defaults, `TTButton::OnInit` sets `ButtonOffset`, `TTDialogPart`/`TTObject::OnCreate` the operators of
    their value conditions, `TTGame::OnCreate` three more (`LeftClickBehaviour`, the minimum turn angles, the frame rate limit) and `OnInit`
    the fade centers; `TTInterface::OnInit` no longer sets scale and center. (Not compared: the values of the fields that both builds set.)
  - **Not done:** the upgrade chain of `TVisionaireGame::UpdateVersion` (versions 0xC1-0xCC and what the 5.3 build adds for the current
    version: Weekend's project is already 205), the XML project reader (still 0xC0; the compiled games have no XML project) and the writing
    side (`BinarySave` writes the 5.0.x stream).
- **`TGameControl::PreLoad` starts a compiled 5.3 game** (asm 490624-491939): the kind of file is told by its first four bytes alone (`<?xm`, `VBIN`,
  `VIS3`, `VIS5`; 5.0.x also took the extensions vis/exe/ved), a VIS5 container's project is the entry **`game.veb`** (found by the hash of that
  name), and the player's password `passw` is `AGAME4VISPL4`. `TComposedFileManager::GetComposedFile` returns the **main container** for an
  entry of type 7/8 when there are no manual containers yet or the volume is not one of them (asm 573351-573370): that is how `game.veb` is read
  before `GameContainers` (field 0x323, `naw.vis`) goes to `Init`. `tests/vis/preload53test.cpp` (`VIS5_FILE=naw.vis`) runs `PreLoad`,
  `InitPlayerCommands` and `LoadAndInitGame` on Weekend: it loads and initializes (the "ObjectsHash.size() == Objects.size()" assertion of table 21
  during the loading-table pass is the same one the 5.0.3 tests print).
- **Action parts: the ifs of 5.3** (`TGAction::Execute` and `SkipToNextExecutable` of Weekend's executable, asm 48218-49100 and 43999-44200):
  the project's actions use **else if** (an if part, any if except 0xA0, whose second integer `ActionPartAltInt2` is 1; it shares the end if of the
  if it follows), so a chain `If .. Else If .. Else If .. End if` has one end if. 5.0.x kept a depth in the record
  (`ActionContinueWaitForEndIfElse`) and counted the parts of a branch that was not taken one by one; 5.3 skips it at once
  (`TGAction::skipToNextExecutable`: counts the ifs, `TTActionPart::IsIFActionPart`, and the end ifs, stops at an else or an else if of its own level
  for an if that is false, goes on to the end if for an else or else if that is come to from a branch that was done). A part with `ActionPartDisabled`
  (0x38D) is passed. Seen in the data: the start action `Action` (id 429) is `If script (platform is ios) .. Else If (android) .. End if`; with the
  5.0.x depth count the whole action was skipped and no scene was ever shown. The command 171 (0xAB) is a new if (a block of the component model,
  `__ap<id>`), 169 (0xA9; used 49 times by Weekend) and 170 (3 times) are new commands, 168 and 172 exist in the jump table: **not done**.
  `getProperty` knows `eos_initialized` and `eos_ready` (Epic: false here).
- **Weekend's first scene is reached** (`tests/vis/renderscene.cpp` with `RENDER_FILE=naw.vis`, `DEPONIA_TRACE=<flags>` now also works there): the start
  action goes through the language and platform scripts, calls `Left click`, goes on to the scene `Opening_Blank` and plays the animation of
  Animatic Vision's logo (`Animation_Animatic Vision_Final`).
  By frame 150 it is at the **Title Screen** (the game's name, the hotel, the menu Continue / New Game / Load Game / Settings / Credits / How To Play / Quit and the
  four social buttons are drawn; Continue is grey: no autosave). What it needed besides the ifs:
  - command 155 (`Display object text`): the font is the one the **part's string** names (`"(3,19)"`, table and id, as `FindObjectByNameOrId` reads it; the game's
    `ObjectFont` when none is found; asm 60270-60340). `StartObjectText` has one more `bool` (pushed as 0).
  - `TGObject` no longer reads `ObjectParticleSystem` (the field ends in project version 198; only `UpdateVersion` looks at it): the particles of an object are a component.
  - new commands: **170** is a comment of the editor (does nothing), **169** fades an audio bus in (0) or out (1) (the link is the bus, `AltInt` the milliseconds and `AltInt2` the
    curve of the fade; sound manager functions +0xE8 / +0xF0): the tree has a stub that does nothing (Weekend uses it 49 times for its `muffle_mix` bus). The audio
    busses are reconstructed in the combined tree only: `src/visionnaire/soundengine/BUSSES.md`. 168 (two links) and 172 are in the jump table and not used by Weekend.
  `tests/vis/if53test.cpp` covers the ifs.
- **The first scene of the game** (New Game on the Title Screen goes to `F_Ground Floor_Cutscene`: the delivery boy at the reception says "Special delivery for Mr
  Prince!", with the interface drawn: the menu icon, the day box, the beeper, the 12 slots). What it needed:
  - `renderscene` sets up the savegame path as the player's `Init` does (`TStandardPaths` + `TMSavegame::InitSaveGamePath()`); without it the autosave of the game's
    first action fails with "Write to disk failed" (the path is empty).
  - **Ogg Vorbis** sounds: Weekend's sounds are Ogg Vorbis, not Opus (no `OpusHead`). `soundengine/audioDataSource.cpp` has `AudioDataSourceOggVorbis` (libvorbisfile
    `ov_open_callbacks` over the file in memory, `ov_read` as 16-bit little-endian); `TestOpen` picks it for an `OggS` file without an Opus header.
    `tools/build_third_party.py vorbis` builds `vorbisfile.c` into `libvorbis.a` as well. A run of the player with `RENDER_AUDIO=<wav>` decodes the sounds with no
    "Failed to open soundfile".
  - **A button or an object can be shown by a value** (5.3, `BasicEntity::IsActive`, asm 537875): besides its condition (`ButtonCondition`/`ObjectCondition`, turned round by
    `...ConditionNegate`) it has a variable (`ButtonValue` 0x372 / `ObjectValue` 0x34E, a Value of table 20), an operator (0x373 / 0x34F: 0 `==`, 1 `!=`, 2 `<=`, 3 `<`,
    4 `>=`, 5 `>`) and a number (0x374 / 0x350). It is shown when the condition is met, or (when there is a variable) when `Value.ValueInt <op> number` holds; with a
    variable and no condition only the comparison counts. The interface's per-language buttons (`Rooms_Tag_ENG/GER/SP/FR/IT`, `Employees_Tag_*`, `Main Menu Tag *`)
    are all in the interface and are told apart only by this (variable 61 = the language, number 0..4): without it all five texts were drawn on top of each other. With it the cutscene shows one "Menu" and an empty counters panel, as the game means: the action that starts New Game sets variable 61 to -1 (hidden) before it switches to the scene.
    `ConditionListener` has `IsActiveWithValue` and `RegisterConditionAndValue` (`BasicEntity::RegisterCondVal`: the value is listened to as well, `kValueInt` changes
    show or hide the owner); `TMButton`, `TGInterface::SetObjectsActive`, `TGObject`, `THButton` and `THObject` use them.
- **Played with `renderscene`** (a click every 150 frames from frame 400; the lines of the cutscene end in `<p>` and wait for a click): New Game -> the delivery cutscene ->
  `S_Mike Room` (Mike sits on the bed, then the cursor and the interface are live). Clicking the clothes makes Mike get up and dress, the hover text "Clothes" is
  drawn in its font, and a click on the floor of the bathroom makes him walk there (scene `S_Mike Room`, 18-32 objects drawn). No errors in the log (the
  `table 21 not in sync` line is the original's own message).
- `tests/vis/vbin53test.cpp` reads Weekend's project: with `VIS5_FILE=naw.vis` it finds the `VBIN` entry in the container, writes it to a file
  and loads it with `TVisionaire::Load`; the numbers of records of 28 tables are the ones `tools/vbin.py` decodes (40,928 action parts, 9,559
  texts ...).

## What the data of Weekend needs (read from the executable and the project, `/VERSIONS.md` "Engine 5.3.x")
1. **The container** `VIS5`: done in `TComposedFile` and the manager (above); `PreLoad` has to hand `GameContainers` to the manager.
2. **The project** is the binary one (`VBIN` entry, zlib): `BinaryLoad` reads it now (above); `tools/vbin.py` reads all of Weekend's project
   with the 5.3 schema.
3. **The schema** (`manifest/schema_*.tsv`): done (above). The kinds of field (`eTypeData` 0-20) are unchanged.
4. **The component model**: objects, buttons, characters, interfaces and scenes have lists of components (`TTComponent`: type, a
   JSON-like data string, links, a sub object); the classes of the executable `TObject`, `TItem`, `TButton` ... are not in 5.0.3
   (`/VERSIONS.md`; `python tools/symdiff.py rabbit <Weekend's visplayer>`). Also new: Box2D, antlr4 (a script parser, `TTokenStream`),
   `TPictureSVG`, `TMXRenderer`, `TCurveCache`; Spine is gone.
5. Images are WebP only (the 5.0.3 tree already links libwebp), movies are Matroska (WebM), sounds Ogg.

## Order of work
Container reader (port of `tools/vis5.py`, done) -> `BinaryLoad` with the 5.3 stream and schema (done) -> the loader runs on Weekend's project ->
the component classes -> the player reaches the first scene -> the differences of 5.3.2 (Nine Noir: about 10 methods and 16 functions
by `symdiff`) -> 5.3.5 (Dude is stripped: match its functions by fingerprint against Nine Noir's names).

## Dude, Where Is My Beer? (5.3.5 / 1247, stripped) runs in this player (4 Dec 2026)

The installer (GOG 7) was unpacked to `...\Visionnaire\DudeWhereIsMyBeer-Linux` (98 files, the installer deleted after the check): `visplayer` (21 MB, stripped, 777 dynamic symbols; `symbols.txt` of
the game is only its `.dynsym`), `dwimb.vis` (462 MB, VIS5, no password needed). **With no change to this tree**: `RENDER_FILE=<game>/dwimb.vis renderscene` loads the project (the version of
Nine Noir's schema is enough: no read error), shows `Start Quote`, then `StartMenu` (the logo animates in, Load Game / New Game / Credits), New Game goes through `Bus Stop INTRO` to
`Bus Stop` with the speech bubble "I dunno..." (1,800 frames with random clicks). Messages in the log that are not looked at: `Unknown data-field "Value"/"Int" for object (-1,-1)` from the
script `read_ini` when `config.ini` does not exist yet (the defaults path), `setanimframes` / `Loading` printed by the game's scripts.

The libraries that the executable carries (from `strings`, to be checked against what the tree implements, as the executable has no symbols): antlr4 (parser of the scripts), Assimp (3D import),
Spine, libcurl, Lua, Opus, Ogg/Vorbis, WebP, libpng, and FFmpeg as shared libraries in `libs64` (libavcodec 56, libavformat 56, libavutil 54, libswscale 3, libswresample 1: the movies as in
Deponia 1) with libwebm. The tree has Opus, Vorbis, WebP, FreeType, HarfBuzz and Box2D; it has nothing yet of Assimp (3D models), antlr4, curl, or Spine's runtime beyond the notes (`grep -ri spine`).
That is the list to work through for this build (the note of 4 Dec 2026 says: for a build without symbols every library is to be implemented, not only those the first scenes use).

## Boxes and lines take their opacity from `alpha` alone (25 Dec 2026)

`DrawBox()` and `DrawLine()` of both renderers multiplied `alpha` by the top byte of the colour. The fades of the scene changes draw their boxes with the colour 0, so a fade showed one black frame instead of
fading. Found with The Whispered World (2009) in `src/vis-5.0.1-2017`; corrected here.

- E (`build/naw53/visplayer_naw.asm` and `build/nn53/visplayer_nn.asm`): `TGraphicsInterface::DrawBox(rect, colour, alpha)` (and Nine Noir Lives' one with a matrix), the one of four floats and `DrawLine` take red, green and
  blue from the three low bytes, and `alpha` is the opacity; the box of two colours clears the top bytes. `FadeIn` draws with `DrawBox` and the colour 0. Only the sprite drawing calls `DrawBoxPremultiplied`.
- R (`renderscene` on Not Another Weekend, `RENDER_FADE=3:8000:59 RENDER_SWEEP=30:30`): the brightness of the shown frames goes 130 -> 0 -> 144 in steps (before: one black frame). The game's scripts set the fade
  themselves, hence the frame in `RENDER_FADE`. Dude, Where Is My Beer? (stripped) was not looked at.

## Dude: `fieldID != -1` is the game's scripts (30 Dec 2026)

R (`src/visionnaire`, engine 5.3, on `dwimb.vis`): the failed check comes with `Unknown data-field "Value"` or `"Int"` for object (-1,-1): the scripts write to values and conditions
that the data does not have. The script `GOG` writes `Conditions["gogLoaded"]` (at the start, and again when New Game replaces the game); `read_ini`, when there is no
`config.ini`, writes `Values["cfg_res_x"]` and `Values["cfg_res_y"]`. Nothing to change in the engine.
