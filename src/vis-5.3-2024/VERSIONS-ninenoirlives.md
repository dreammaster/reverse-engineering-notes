# Nine Noir Lives (2022 release; Silvernode Games)

Looked at on 19 Nov 2026. Folder: `D:\Games\ScummVM\Dev\games\Visionnaire\NineNoirLives-Linux` (GOG, game id 1805490116, build id 57807033147516547). Nothing of the engine is reconstructed here yet; this file is the log of what is known and how.

## The build
- Player: `visplayer` (the other games' players are named after the game), 71,170,704 bytes, sha1 `0593af8adec6`, ELF64 x86-64, **not stripped**, `.comment`: GCC 4.8.5 (Red Hat) and GCC 7.3.1 (`-O3 -std=c++1z -fvisibility=hidden -fPIC`; so an optimized build like Deponia 1 and the Rabbit, not the `-O0` of Deponia 4). Built on the same Jenkins machine as the others (`/home/simon/Documents/jenkins/vis-repo/...`). Lua **5.4.0** (as the Rabbit).
- Start script `start` runs `./visplayer`, log in `$XDG_DATA_HOME/Silvernode Games/Nine Noir Lives/messages.log`; `config.ini` has `FILE = NineNoirLives.vis`, `FULLSCREEN`, `RESOLUTION`, `INTRO`, `LANGUAGE`, `LOGLEVEL` (the Rabbit's `configure`/`configtool` are gone).
- The engine version string ("Engine Version: %s (Build %d ...)") is a wide string, but the version is not next to it: the code that logs it loads the date, the build number and the release as three arguments (found 3 Dec 2026 with `tools/installer_exe.py --report`): **engine 5.3.2, build 1243, built Jul 19 2024** (the GOG package of 2022 has a later build of the executable than the game's release). The same generation as Not Another Weekend (5.3 / 1238, Jan 2024) and Dude, Where Is My Beer? (5.3.5 / 1247, Jun 2025): see `/VERSIONS.md`.

## Debug information: yes, but not for the engine (checked in the executable)
- `file` says "with debug_info, not stripped": there are `.debug_info` (25 MB), `.debug_abbrev`, `.debug_line`, `.debug_str`, `.debug_loc`, `.debug_ranges`, `.debug_aranges`, and a full `.symtab` (66,775 entries; 55,156 defined symbols; 34,179 functions) with the mangled names, as in the other Linux builds.
- **All 105 compile units of the DWARF are third-party code** (Assimp 97, poly2tri 5, Open3DGC 2, irrXML 1, built from `vis-repo/src/assimp-cmake/...` with `-g`). The engine's own classes (`TGameControl`, `TVisionaireObject`, `TComposedFile`, ...) have **no** DWARF: no struct layouts, member names or line numbers for them. So the invented member names stay invented, as for the other games; what is new against them is only the readable symbol table (and `symbols.txt` in the game folder, a `readelf -s` dump of the same table, which ships with the game).

## The engine is a newer generation than the Rabbit's (5.0.3)
`python tools/symdiff.py rabbit visplayer` (`build/nnl_symdiff.md`, not kept in the repository): 
- Libraries (symbols: Rabbit / Nine Noir Lives): Assimp 1243/1985, **Box2D 0/538**, FreeType 944/937, HarfBuzz 563/1006, Lua 495/497, SDL2 3325/3396, libpng/zlib 475/511, curl 60/83, wxWidgets 275/298; Spine is `spine::` in both (nm: 896 symbols in this build; `symdiff` does not see the namespace). New in the symbol table: **antlr4 (1,178) with `IliosParser`/`IliosTreeCreator`/`LuaParser`/`LuaLangVisitor`** (a parser for a Lua dialect or for the scripts of the editor), **asmjit (143)**, p2t.
- 15 classes only here: `TButton`, `TItem`, `TObject`, `TTComponent`, `TTCurve`, `TCurveCache`, `TSpritePartTexture`, `TPictureSVG`, `TMXRenderer` (Tiled maps?), `TTokenStream`, `TernaryNode`, `TokenRange`, `Transition`, `TransitionTag`, `TGraphicsSubSystem`. 23 classes only in the Rabbit, among them `TGObject`, `TGItem`, `TGActionArea`, `TGCommand`, `TGParticleEmitter`, `TGParticleSystem`, `TGPlaceHolder`, `TGScrollButton`, `TDataGroup`, `TFontTexture`: the scene objects are a different set of classes (a component model: `TObject` + `TTComponent`, `TCurveCache`...), so this is not a Deponia-style `TGObject` engine with additions. 438 methods only here and 373 only in the Rabbit (of the classes both have); 10,528 free functions/globals only here (mostly the new libraries).
- The `TCFont` of this build has full-size text drawing (`DrawFullSizeText`, `RenderTextAtFullSize`, `fullSizeFonts`) and `PrintText` takes a `TMatrix3`.

## The data: VIS5, not VIS3
- `NineNoirLives.vis` 380,922,350 bytes starts `VIS5` and a big endian count 33,010 (`0x80F2`); the directory after it is encrypted (a repeating pattern of printable bytes, as the key stream of the VIS3 directories, but not the VIS3 layout: `tools/find_vis_password.py` stops at "not a VIS3 container"). The volumes (`Scene000.vs`..., 110 of them; `Character000.vc`..., 31; `Interfaces.vi`; `Lang_English.vt`) start `VIS5` + `FFFFFFFF` and then **the first file's own bytes** (a PNG, an Ogg stream) with parts that look altered (`IHDR135.402` in a PNG header: the size fields are not binary), so only part of each entry is scrambled. The videos `Video000.vv`... (31) are plain MP4 (H.264, `ftypisom`), no container, no encryption.
- Where to read next: `TComposedFile::Init/InitEntries/Open`, `TComposedFileManager::DecryptComposedFile`, `TComposedFileManager::InitMainContainer` (the symbols exist; IDA listing needed: `idat64 -A -B` as in `VERSIONS.md`).
- The password is not in the executable's strings the way the other games' is (not found by `find_vis_password.py`; that tool needs the VIS5 layout first).

## What was found with the listing and a run (3 Dec 2026)
- IDA listing: `idat64 -A -B build/nn53/visplayer_nn` (the exe copied there; 280 MB `.asm`, about 12 minutes). `tools/extract_xml_names53.py` (911 names, ids 1-952) and
  `tools/extract_schema53.py` (46 classes, **685 fields**; Weekend's is 673) work on it unchanged.
- **The project** is `game.veb` (hash `HashName("game.veb")`, container **227** = `NineNoirLives.vis` itself, offset 378,423,414, 2,498,936 bytes), `VBIN`, **project version 207
  (0xCF)** (Weekend 205 / 0xCD), 15,989,433 bytes unpacked; `tools/vbin.py <raw> build/nn53/manifest` reads it to the last byte (53 characters, 141 scenes, 579 buttons,
  1,734 objects, 5,517 actions with 36,076 parts, 13,300 texts, 153 audio busses, 2 components). The other containers are the files beside the `.vis` (`Character###.vc`,
  `Scene###.vs`, `Video###.vv`, `Interfaces.vi`, `Lang_English.vt`; each begins with `VIS5` too); the number of the container of an entry in the main directory (52, 178, 227...)
  is not the number in the file's name: the number is the index + 1 in the project's own `GameContainers` string list (227 entries; 52 = `Lang_English.vt`, 53-177 `Scene###.vs`, 178-223 `Character###.vc`, 226 `Interfaces.vi`, 227 = `NineNoirLives.vis`).
- **The schema differs from Weekend's by 12 fields, all added** (the other 673 are identical, with the same version ranges): version 206: `AnimationMirrorCopied` 0x3AC,
  `CharacterWaySystem` 0x3AD (savegame only, out in 206), `CharacterScaleX/Y` 0x3AE/0x3AF (savegame, from 206), `CharacterSnoopAnimation` 0x3B0 (link to table 9),
  `CharacterSnoopAnimationOffsetPos` 0x3B1, `CharacterRandomAnimationDisabled` 0x3B2, `FontShadowColor` 0x3B3, `ActionDisabled` 0x3B4, `ActionAreaDisabled` 0x3B5; version 207:
  `GameCommentWithStandardCommand` 0x3B6, `GameDialogTextAlignment` 0x3B7. The id limit of the stream is 0x3B7 (Weekend 0x3AB), the lookup table has 0x3B8 entries.
- **`UpdateVersion` of 5.3.2** (asm 2243860-2243901) has two new steps: a project of 0xCD or older gets `FontShadowColor` = 0xFF000000 on every font; one of 0xCE or older gets
  `GameCommentWithStandardCommand` = true and `GameDialogTextAlignment` = 0. Its current version is 0xCF (`LoadDataGame`: `cmp 0xCF`).
- In the 5.3 tree all of this is **one code for both builds**, not a `g_engineBuild` test: the schema is made before the game is known, the project's own version selects the
  fields (`TTypeData` version ranges), and `kCurrentProjectVersion` (0xCF, `vstables/fieldIds.h`) is what every project is brought to (Weekend's 205 gets the two steps above
  too, which its own build does not do; nothing reads the new fields yet). `tests/vis/vbin53test.cpp`: `VIS5_VBIN=<game.veb>` loads Nine Noir's project (version 207, 14 table counts
  of `tools/vbin.py`); `VIS5_FILE=naw.vis` still loads Weekend's (version 205).
- Not looked at yet: the 5.3.2 changes in the player's functions (`symdiff`), `AnimationMirrorCopied` (what the mirror step of `UpdateVersion` does with it), and the log line
  `table 37 not in sync, recreating index` that the load of this project prints 27 times (the audio busses: duplicate ids?).

## Played with the 5.3 player (3 Dec 2026)
- `renderscene` of the 5.3 tree opens `NineNoirLives.vis` as it is (`RENDER_FILE`): the splash scene `000_Main_Splash_Screen_logo`, then `000_Main_Menu` (172 objects drawn, the title, the five menu items, the hover marker), a click on New Game opens the interface "Choose Your Experience" (a Lua script sets `InterfaceVisible`), Normal Mode starts the game in scene `1_Tiki_Bar`, which draws (the cat, the bar, the notebook and settings icons).
- **The pictures are PNG** (not WebP as Weekend's): `TPicturePNG.cpp` reads them without libpng (chunks, the zlib stream by `zlibShim.h`, the five filters, every colour type and depth to RGBA; the flag `IsPNGHeaderEncrypted` of the composed file scrambles the width and height at 0x10 of the file, undone by the same `decryptPictureHeader` as the WebP reader's). Interlaced PNGs are not read (none met yet). `Write` (screenshots) is not reconstructed.
- 5.3.2's Lua `__index` of the objects (asm 2177840-2178170): the names in the order `id`, `tableId`, `empty` (a boolean, works on an empty object: the scripts test `game.CurrentObject.empty`), then any other name on an empty object is the error `error: object is empty`, then `name`, `order`, `parent`, `parentField`, then the fields. The 5.0 code only knew `id`, `tableId`, `name`, `parent`, and the error of an empty object came first.

## Next steps
1. IDA listing of `visplayer` (`build/nnl/…`), then the VIS5 reader (directory, key, the partly scrambled entries) so the data can be listed.
2. The data model: `tools/extract_xml_names.py`/`extract_schema.py` against `manifest/` to see how far the Rabbit's fields carry over.
3. Decide how much of `src/vis-5.0.3-2023` can be the base (the 23/15 class difference says the scene-object layer has to be written new).
