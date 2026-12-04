# Versions of the engine and of the games

The Visionaire engine was shipped in many builds: one per game, per platform and often per patch. The reconstruction in
`src/vis-5.0.1-2017/` is of **two** of them (the Deponia 1 Linux build of 2019, the default, and the Deponia 4 Linux build of 2017). This file tracks what is known about the others and where
they differ; the details are in the folder of the engine tree the game belongs to (`src/vis-<release>-<year>/VERSIONS.md`; the trees are named after the engine, not after a game: `python tools/vis_engines.py`), the reasons for the code are in
`src/vis-5.0.1-2017/NOTES.md`.

Evidence comes from the executables (dynamic symbols, strings, section sizes), from the game data (`data.vis` and its
containers) and from running the reconstruction on the data. Say which of the three a statement rests on.

## The builds that have been looked at

| Game | Platform | Executable | Engine build | Project version in `data.vis` | Status |
|---|---|---|---|---|---|
| Deponia 1 | Linux (GOG, game version 4.0.1386) | `Deponia`, 18.9 MB, sha1 `f4cad9601c77` | 5.0.1, build 1189, built 8 Feb 2019 | 3109 | **The reconstruction target.** Confirmed completable in the SDL2 player (28 Nov 2026, a full play-through by hand, with two workarounds for known bugs of the original: the mayor's door and the Viaduct tunnel); its savegames load in the original Windows build and the Windows ones in ours ([details](src/vis-5.0.1-2017/VERSIONS.md)) |
| Deponia 2 | Linux (GOG, packaged Dec 2015) | `Deponia2`, 22.4 MB, sha1 `6d2042d8c5a2` | 4.2.5, build 1185, built 6 Dec 2015 | 2629 | Data loads with the Deponia 2 password; the SDL2 player reaches the language select ([details](src/vis-4.2.5-2015/VERSIONS-deponia2.md)) |
| Deponia 3 | Linux (GOG, game version 3.3.3335) | `Deponia3`, 22.4 MB, sha1 `5792a699a8c4`: **Deponia 2's executable** (34 bytes differ: the build id and the password) | 4.2.5, build 1185, built 6 Dec 2015 | 2925 entries | Data loads with the Deponia 3 password (`kML8jCwHeNtdY3`, wide); the test of the real data stops only at Deponia 1's own expectations ([details](src/vis-4.2.5-2015/VERSIONS-deponia3.md)) |
| The Night of the Rabbit | Linux (GOG, game version 2.2.334) | `rabbit`, 15.7 MB, sha1 `a2be06819343` | **5.0.3, build 1192, built 18 Feb 2025** (the newest), GCC 4.8.5 / 7.3.1 (Red Hat), **Lua 5.4** | 842 XML names, 44 record classes, 619 fields (a superset of Deponia 1's) | Data format read; the scripts stop at Lua 5.3 syntax (`&`), which ScummVM's Lua 5.1 does not have; compared with Deponia 1 function by function (plugins with Lua action parts, conditions of any number of sub-conditions, `TGraphicsOGL` merged into `TGraphicsInterface`) ([details](src/vis-5.0.3-2023/VERSIONS.md)) |
| Deponia 4 (Doomsday) | Linux (GOG, game version 1.2.0267) | `Deponia4`, 27.5 MB, sha1 `7d77245bba56` | 5.0.1, build 1189, built 6 Sep 2017 (**older** than Deponia 1's, the same build number), compiled with `-O0` | 2416 entries | Data loads with the Deponia 4 password; a copy of the reconstruction lives in `src/vis-5.0.1-2017/`, nothing changed in it yet ([details](src/vis-5.0.1-2017/VERSIONS.md)) |
| The Whispered World | Windows (Steam; `TWW.exe` 3.4 MB, MSVC 7.10, README update 24 Mar 2010) | `TWW.exe`, built **20 Jul 2009** (PE time stamp; `TWWLoader.exe` 22 Jul 2009) | **older than every other build here**; no "Engine Version" string; Lua 5.1.2, libpng 1.2.34, ffmpeg 52 DLLs, SDL, Audiere; the engine is `Visionaire.TVisionaireGame` | `VIS3` container (`data.vis`, 126.6 MB, 3009 entries) but with a **little-endian** entry count and entries (the Deponia builds are big endian); password `VSADV3PL`, MD5 of its **UTF-16** form (Deponia 1: the narrow string) | Directory decrypts (`HDR`...`END`, the last entry ends at the end of the file). The Deponia 1 build does not open it ("Could not open the composed file"): `whisperedworld.bat`. Found with a recovered key (`76093af7c458e3c5`), not by a search for the container; no analysis yet |
| The Whispered World Special Edition | Linux (GOG, game version 3.2.0419, Nov 2017) | `TWWSE`, 22.4 MB, sha1 `338a180e1e2e`: **Deponia 2's executable** (34 bytes differ: the build id and the password) | 4.2.5, build 1185, built 6 Dec 2015 (the patch notes say "Engine Update to Visionaire 4.2.5", version 3.2.0418, 21 Mar 2017) | 0xB2 = 178 (read from the file); `VIS3`, big endian, 3,359 entries; password `KabPoomkPy96kY` (wide) | **Plays in the 5.0.1 player like Deponia 2/3, no tree of its own needed** (3 Dec 2026): language select, title screen, New Game, the intro movie and the first scene `1001_wagen`; one Lua function added (`graphics.setDrawFunc`); three movies (Theora, H.264) do not open ([details](src/vis-4.2.5-2015/VERSIONS-whisperedworldse.md)) |
| Nine Noir Lives | Linux (GOG, 2022 release, Silvernode Games) | `visplayer`, 71.2 MB, sha1 `0593af8adec6`, not stripped, DWARF for the bundled Assimp only | **5.3.2**, build 1243, built Jul 19 2024 (found 3 Dec 2026, see below); GCC 7.3.1 `-O3`, **Lua 5.4.0**; a newer generation than the Rabbit's (Box2D, component classes `TObject`/`TButton`/`TItem`, antlr4/`IliosParser`) | **VIS5** container (`NineNoirLives.vis`; not read yet) | Looked at: symbols only ([details](src/vis-unidentified-ninenoirlives/VERSIONS.md)) |

The engine builds are not in the order of the games: Deponia 4's engine (6 Sep 2017) is older than Deponia 1's (8 Feb 2019); Deponia 2 was packaged in Dec 2015 (its build date is
not recovered). Deponia 4 is compiled without optimization (`-O0`; Deponia 1 is `-O2`, Deponia 2 not checked), which changes what every comparison of code means (see `src/vis-5.0.1-2017/VERSIONS.md`).

## More Linux installers: the executable and its engine version (3 Dec 2026)

Seven more GOG Linux installers were looked at without unpacking them: an installer is a shell script with a zip appended, so
`tools/installer_exe.py` reads the zip's directory and takes the one executable out (`python tools/installer_exe.py <installer.sh>`, then with the
member and a new directory; the file is only read, never run). The engine version is **known from the executable**: the start-up code logs
"Engine Version: %s (Build %d from Build date: %s)" and loads the date, the build number and the release as three arguments next to the
address of the format string (the strings themselves are scattered through `.rodata`, so a search for "5.0.1" finds Lua's and libraries' versions: for
Dude and Not Another Weekend `5.3.5` and `5.3` looked like a library's and are the engine's). The same read on Deponia 1 gives 5.0.1 / 1189 / Feb  8 2019.

| Game (installer) | Executable | Engine release / build | Built | `.symtab` | DWARF |
|---|---|---|---|---|---|
| Edna & Harvey: Harvey's New Eyes (`gog_edna_harvey_harvey_s_new_eyes_2.0.0.1`) | `harvey`, 38.2 MB | **4.2.5** / 1185 (as Deponia 2) | Nov 15 2015 (Deponia 2: Dec 6 2015) | yes, 101,250 `_ZN` functions (5,146 methods of 537 `T` classes) | SDL2 only |
| The Pillars of the Earth (book 1, `..._en_1_1_703_19574`) | `pillars`, 17.2 MB | **5.0.1** / 1189 | Jul 17 2017 (older than Deponia 4's Sep 6 2017) | yes, 22,354 functions (2,587 methods of 477 `T` classes) | SDL2 only |
| Pillars of the Earth book 2 (`..._book_2_...19573`) | none: data only (plays with book 1's executable) | | | | |
| Anna's Quest (`anna_s_quest_1_3_4792_85760`) | `anna`, 15.6 MB | **5.0.3** / 1192 (as The Night of the Rabbit) | Jul 19 2023 | yes, 29,850 functions (5,182 methods of 465 `T` classes) | none |
| The Dark Eye: Chains of Satinav (`..._3_0_351_5517_80249`) | `satinav`, 15.7 MB | **5.0.3** / 1192 | Feb 18 2025 (the Rabbit's date; Anna's build of the same release is 2023) | yes, 29,966 functions, the same 5,182 methods | none |
| Not Another Weekend (`not_another_weekend_1_10_70832`) | `visplayer`, 71.0 MB | **5.3** / 1238 | Jan 15 2024 | yes, 41,140 functions (2,549 `T` methods) | Assimp only (25 MB: the 3D importers) |
| Dude, Where Is My Beer? (`dude_where_is_my_beer_7_85766`) | `visplayer`, 21.3 MB | **5.3.5** / 1247 | Jun 17 2025 | **stripped** (695 dynamic symbols, nothing else) | none |
| Nine Noir Lives (already unpacked; its version was "not found" above) | `visplayer`, 71.2 MB | **5.3.2** / 1243 | Jul 19 2024 | yes (see its tree) | Assimp only |

What this gives. **No file has DWARF for the engine's own code**: where there is any it is of a library linked in statically (SDL2 in Harvey and The Pillars of
the Earth, which is the case in Deponia 1 as well; Assimp in Not Another Weekend), so none of them has more to offer a reconstruction than Deponia 1 has.
What does help is `.symtab`: Anna's Quest, Chains of Satinav, Harvey and The Pillars of the Earth keep the names of the `T` classes and their methods
(from the Itanium-mangled names, as Deponia 1 does), Not Another Weekend too, and Dude's executable is stripped. Not Another Weekend's installer also
carries `symbols.txt` (the `readelf` listing of its own executable, 6.6 MB, nothing that `readelf` on the file does not give) and `report.txt` (the list of the
assets in `naw.vis`, which is the data container's own directory: file names, no sizes).

New facts for the tree rule (one folder per release, the year of the earliest build): **5.0.1** has an even earlier build than Deponia 4's, The Pillars of the Earth
(Jul 2017, the year of `src/vis-5.0.1-2017` stays); **5.0.3** has Anna's Quest in 2023, so the tree is `src/vis-5.0.3-2023` (it was `vis-5.0.3-2025`, the Rabbit's build date: renamed 3 Dec 2026; the code is still the Rabbit's); **4.2.5** has Harvey's New Eyes (Nov 2015) and
Deponia 2 (Dec 2015): `src/vis-4.2.5-2015` is right. **5.3.x** (Weekend, Nine Noir Lives, Dude) is a release line of its own after 5.0.3 that has no tree yet; its
three builds are 5.3 / 1238, 5.3.2 / 1243 and 5.3.5 / 1247.

## Engine 5.3.x: the VIS5 container (3 Dec 2026)

Read from `TComposedFile::InitEntries` of Not Another Weekend's executable (IDA listing in `build/naw53/`, not kept in git), checked on
`naw.vis` (8,384 entries) and `NineNoirLives.vis` (33,010 entries); `python tools/vis5.py <file.vis>` reads both (`--list`, `--extract`,
`--vbin`). The layout is documented at the top of that file. What matters for the reconstruction:

- The password is not a game's: it is the global `passw` = `AGAME4VISPL4` of the player's static initialisers, and it opens Weekend and Nine
  Noir alike (the key is the first 16 hexadecimal digits of its MD5, `485f13a285b3f109`, as in VIS3). `find_vis_password.py` is not needed.
- The directory is `HDR`, n sorted name hashes, n records `{container, offset, size, flags}` (big endian), `END`. The names are not in
  the container: a name is looked up by the one-at-a-time hash of its path (backslashes turned into slashes) **computed in 64 bits** (the
  shifts to the right pull in the bits above the 32nd; the low 32 bits are kept): with that, the paths of Weekend's project (the strings of
  the VBIN, as they are) hash to 8,371 of the 8,384 entries of `naw.vis`, so the entries can be named. (A 32-bit one-at-a-time hash found
  none: the first attempts at naming failed for that reason.)
- Offsets are absolute and the data is stored as it is (no compression, no encryption): WebP images (flags 8, in place of the PNG/JPEG of
  older engines: the project has `general/webp = true`), Ogg, Matroska (WebM) movies, one font, and one `VBIN` entry.
- Weekend keeps everything in `naw.vis` (container 1): 8,101 WebP, 267 Ogg, 14 Matroska, 1 TTF, 1 VBIN. Nine Noir Lives has 175 containers: the
  `.vis` holds only the directory (an entry of container 1 offset 0 is the directory itself) and the data is in the files beside it:
  `Character<n>.vc`, `Scene<n>.vs`, `Interfaces.vi`, `Lang_<language>.vt` (each starts with `VIS5` and `ffffffff`, no directory, then the data
  one after the other) and `Video<n>.vv` (plain MP4). Flags: 8 images, 64 (8,298 entries, in the Character/Scene files) and 0 sounds/movies.
- **The game description is no longer XML** (`.vis` of Deponia etc.): in Weekend it is the `VBIN` entry: `"VBIN"`, `0x00011004`, the unpacked size,
  the packed size (all little endian), then a zlib stream; 19,578,349 bytes unpacked, begins with arrays of 32 bit ids and carries the
  project's strings (the project path `C:/Users/.../Not Another Weekend.vis`, the build path `D:/visioBuilds/naw/linux/naw.vis`,
  `#\eScenes;Scene<3c>.vs` and the names of the characters, scenes and image files; 143,000 ASCII strings, no UTF-16). The player reads
  it with `TTokenStream`/`TObject` (the component classes), not with the XML parser of 5.0.x. So `extract_xml_names.py` and
  `extract_schema.py` have nothing to work from for 5.3: the schema is in the loader code.

**The VBIN decodes (3 Dec 2026).** Correction to the above: it is not a new format. It is the binary project of 5.0.x
(`TVisionaire::BinaryLoad`, already reconstructed in `src/vis-5.0.3-2023/datastruct/binaryProjectReader.cpp`), and the 5.3 schema is made by the same machinery (`TTypeGroup`/`TTypeData`, the kinds
0-20 of `loadObject` unchanged). What 5.3 changes in the stream, from `BinaryLoad` of Weekend's executable:
- the project type is preceded by the marker `0x06054AB6`; the project version is 205 (`0xCD`; 5.0.3: `0xC0`); with the marker the Game
  object's fields are preceded by its last-modified stamp (i32, `TVisionaireObject::SetLastModified`);
- every table's marker (`0x06054AB5` in 5.0.x) may be `0x06054AB6` too, and then an i32 follows, the table's versioned id
  (`TTable::SetVersionedId`);
- the limits of the schema ids are 0x3AB (5.0.3: 0x371); the schema has 46 record classes and 673 fields (5.0.3: 44, 619).
`tools/extract_xml_names53.py <exe>` reads the 894 field names from the executable, `tools/extract_schema53.py <listing> <names> <dir>`
makes `schema_groups.tsv` and `schema_fields.tsv` of the listing (`CreateTypeGroup` and `InitType` of each `TT<Name>` class: in 5.3
`InitType(TTypeGroup &, int, int)`, in 5.0.x `InitType(int, int)`), and `tools/vbin.py <raw> <dir>` decodes the whole project:
**Weekend's 19,578,349 bytes read to the last byte** (113 scenes, 159 characters, 166 buttons, 2,583 objects, 5,451 actions with 40,928
parts, 9,559 texts in 5 languages, 107 fonts, 11 components, 15 audio busses; the Game object's resolution is 1920 x 1080). The schema
differences from 5.0.3 (which the 5.3 tree must implement): the new classes `TTComponent` (type, data as a JSON-like string
`{'m':'Assets/Movies/x.mkv','a':false,...}`, links, sub object) and `TTCurve` (points, type) and, in TTBlock/TTBlockContainer/TTAudioBus/
TTButton/TTCharacter/TTInterface/TTObject/TTScene/TTParticleContainer/TTPlugin/TTGame/TTFont/TTCondition/TTDialogPart/TTActionPart, about
50 added fields (component lists, button/dialog "value" operators, game quake/fade/framerate/multi-resolution settings, scene curves and
test character ...) and 3 removed (`ButtonVisibility` 879 is replaced by 888, `InterfaceScale`, `InterfaceRotationCenter`).

**`BinaryLoad` of the 5.3 tree reads it** (3 Dec 2026, `src/vis-5.3-2024/VERSIONS.md`): `tests/vis/vbin53test.cpp` finds the `VBIN` entry in `naw.vis`
(entry 1010 of 8,384, 2,365,777 bytes), loads it with `TVisionaire::Load` and with `LoadDataGame`, and the records of 28 tables are the numbers
above. Found on the way: the list of XML names that `tools/extract_xml_names53.py` made first missed five names (ids 191, 412, 447, 703, 808: a
0xE8 byte inside an address swallowed the following call opcode; 899 names now, no gaps), and the first `TTypeGroup` of the classes that have no
savegame data has another constructor (`(desc, table, versionIn, versionOut)`), which shifted the version columns of 12 classes.

Next for 5.3: `TGameControl::PreLoad` handing `GameContainers` to the manager, how the container numbers of Nine Noir's `.vis` map to
`.vc`/`.vs`/`.vt`/`.vi` files, the component model, the upgrade chain for 0xC1-0xCC.

## The source trees (named after the engine, not after a game)

There are over 160 games made with the engine, so `src/` is organised by engine release, **one folder per version**: `src/vis-<release>-<year>/`, with a
`README.md` in each; the year is the earliest year of a build of any game known to use that release (`/CLAUDE.md`). Three numbers identify a build
(all read from the executables): the **release** and the **build number** (the string "Engine Version: %s (Build %d from Build date: %s)") and the
**project format version** (the number `TVisionaireGame` passes to `TVisionaire`; it also decides which upgrade steps of `UpdateVersion` run on a
project). They rise together, but they do not pin the code down: Deponia 1 and Deponia 4 are the same release and build number built two years apart,
and their code differs a little; the Windows build of Deponia 1 is 5.0.1 / 1189 as well, built on another date. They are one tree
(`src/vis-5.0.1-2017`, the year of the older build) in which the code follows the build played furthest and the few places where another build differs test
`g_engineBuild`; a variant (another platform, another patch) is recorded in the tree's `VERSIONS.md`. `python tools/vis_engines.py` lists the trees; the tools take a short name (`5.0.3`).

| Tree | Release / build | Built | Project format | Games | Code |
|---|---|---|---|---|---|
| `src/vis-4.2.5-2015` | 4.2.5 / 1185 | 6 Dec 2015 | 0xB2 = 178 | Deponia 2, Deponia 3, The Whispered World Special Edition (Linux) | notes only: the games run in the 5.0.1 player |
| `src/vis-5.0.1-2017` | 5.0.1 / 1189 | 6 Sep 2017 (`-O0`, Deponia 4) and 8 Feb 2019 (`-O2`, Deponia 1) | 0xBA = 186 | Deponia 1 (Linux; the Windows build is 5.0.1 / 1189 / 30 Apr 2019), Deponia 4 | one tree for both builds (`g_engineBuild`, see its `VERSIONS.md`); the reference; Deponia 1 is completable |
| `src/vis-5.0.3-2023` | 5.0.3 / 1192 | 19 Jul 2023 (Anna's Quest), 18 Feb 2025 (the Rabbit, Satinav) | 0xC0 = 192 (its data: 0xB2, upgraded on load) | The Night of the Rabbit | a copy with Lua 5.4 and the later changes |
| `src/vis-5.3-2024` | 5.3 / 1238 (5.3.2 / 1243, 5.3.5 / 1247 later) | 15 Jan 2024 (Weekend), 19 Jul 2024 (Nine Noir Lives), Jun 2025 (Dude) | `VIS5` + `VBIN` 205 | Not Another Weekend, Nine Noir Lives, Dude | the 5.0.3 tree with the VIS5 container, the 5.3 project stream (`BinaryLoad`) and schema (46 classes, 673 fields): it loads Weekend's project (`tests/vis/vbin53test.cpp`); the component model and the player are next (the plan is in its `VERSIONS.md`) |

**The Whispered World, two more findings (28 Nov 2026).** (1) The Linux GOG installer `the_whispered_world_special_edition_en_3_2_0419_16378.sh` (Special Edition, Nov 2017) ships `TWWSE`, 22,364,946 bytes, ELF64 "with debug_info, not stripped": it is the **Deponia 2 / Deponia 3 executable (engine 4.2.5 / 1185, Dec 2015) with 34 bytes different** (the build id at 0x2bc and the password block at 0xa258d8), so it is covered by `src/vis-4.2.5-2015` and carries full symbols; its `data.vis` is 115,227,396 bytes (the 2009 Windows one is 126.6 MB). Known by: byte comparison with `Deponia2-Linux/.../Deponia2`. (2) The Windows `TWW.exe` (Steam) is **wrapped by a Steam DRM stub**: `.text` has entropy 8.00, the entry point (RVA 0x31a2ed) is in the `.bind` section (entropy 7.99), and the stub is obfuscated with junk jumps; IDA finds only 6 functions in it. It has to be unwrapped (or dumped from memory) before it can be disassembled. (3) **The Special Edition runs in the existing 5.0.1-2017 player** (`whisperedworldse.bat`, extracted to `WhisperedWorldSE-Linux`; password `KabPoomkPy96kY`, a wide string, found with `tools/find_vis_password.py`): the data loads and the Language Selection scripts run; no new engine analysis was needed for that. (Checked again on 3 Dec 2026 against the executable and the data: the project format is 0xB2, the 4.2.5 one, and the game plays through the start (language select, title screen, New Game, intro movie, the first scene); the details, the missing `graphics.setDrawFunc` that was added and the three movies that do not open (Theora, H.264) are in [`src/vis-4.2.5-2015/VERSIONS-whisperedworldse.md`](src/vis-4.2.5-2015/VERSIONS-whisperedworldse.md).) Two WORKAROUNDs were: the `string.dump`/`loadstring` token replacement of the 2017 tree (`visLua.cpp`, the data's Lua modules call `pcall(string.dump, f)` like Deponia 4's) and no `lua_dump` of function globals in `scriptingutils.cpp`. The log says `action: sys_setLightmap not found!` (an action the data expects; not yet looked at). Not yet played further. IDA tooling: `tools/ida/run_ida_script.ps1`, database `ida/tww/TWW.idb` (the wrapped file; not useful yet).

Not yet looked at: the Windows and macOS builds of these games, other Visionaire games (Chaos on Deponia, Edna & Harvey, The Whispered World, ...), and Linux builds of other patch levels. (Chaos on Deponia is Deponia 2, Goodbye Deponia is Deponia 3, Deponia Doomsday is Deponia 4.)

## What the Linux builds have in common

- The same `VIS3` container for `data.vis` and for the volumes (`scenes/scene.vsNNN`, `characters/character.vcNNN`,
  `videos/video.vvNNN`): `"VIS3"`, the big endian count, then an encrypted directory of `count * 16 + 6` bytes
  (`"HDR"`, the entries, `"END"`) that is XORed with the first 16 hexadecimal digits of the MD5 of the game's password.
- The same code base: the `T*` class names, and most of their method signatures, are the same (see the matrix).
- The same libraries around it: ffmpeg 56 (`libavcodec.so.56` and the rest), zlib, GOG Galaxy.

## What differs between builds (matrix)

| | Deponia 1 Linux | Deponia 2 Linux | Deponia 4 Linux |
|---|---|---|---|
| Executable size | 18,926,351 | 22,364,946 | 27,476,740 |
| `.text` size | 8,449,712 | 9,544,024 | 9,512,752 |
| Dynamic functions / symbols | 11,665 / 16,521 | 8,437 / 12,431 | 32,621 / 37,504 (`.symtab`: 69,377) |
| `T*` classes / methods | 194 / 2,896 | 177 / 2,582 | 214 / 3,140 (the 20 more are inline helpers of Deponia 1) |
| Password of `data.vis` | `ykgT6QsrRNv9XR`, a narrow string | `aqy4rnsmsd8jTw`, a wide (UTF-32) string | `RHgPi6dmqvu6uT`, a narrow string |
| Command line option texts | has `password`, `name of start scene`, `debugger adress`, `profiling mode` | has `password`; has no `name of start scene`, `debugger adress` or `profiling mode` | as Deponia 1 (all four, narrow) |
| Graphics layer | `TGraphicsSubSystemGL`, `TShader`, `TFramebuffer`, `TTexture`, `TBuffer` | only `TGraphicsOGL` and `TAlphaTexture`; no shader or framebuffer classes | as Deponia 1 (`TGraphicsSubSystemGL`, `TShader`, `TFramebuffer`, `TTexture`, `TBuffer`; no `TAlphaTexture`) |
| Debugging aids | TCP debugger server and client, clipboard, tooltips | none of them | as Deponia 1 (`TCPDebuggerServer`/`Client`, clipboard, `Tooltip`) |
| Libraries in `libs64` | with `libopenal.so`, `libpng12.so.0` | without them (the system ones) | with `libopenal.so`, without `libpng12.so.0` |
| String types of the helpers | `std::string` (`LuaDoString`, `LuaExecuteFunction`), `x_assert(bool, char const *, char const *, int)` | `wxString` for the same, `x_assert(bool, wchar_t const *, wchar_t const *)` without the line | as Deponia 1 (`std::string` helpers, `x_assert(bool, char const *, char const *, int)`) |

Deponia 2 is the older engine that differs most: its data model is a subset of the newer builds' (every field has the same id and type; the newer builds add 3 record classes and 32 fields), and it has none of the Lua hook API, 46 of the Lua graphics functions, the shader layer, the console load/save or the controller key events (details in `src/vis-4.2.5-2015/VERSIONS-deponia2.md`; the one change of a function found by running both is `GetAngle`, which the newer builds take modulo 360).

The differences of Deponia 4 from Deponia 1 were what the two trees were merged on (3 Dec 2026) and are collected in `src/vis-5.0.1-2017/MERGE.md` with what was done with each: the text path (HarfBuzz shaping, the height lock of the game's fonts, the rendered-text cache), the outline shader and a few graphics details; everything else that could be checked mechanically is the same.

Deponia 4 sits with Deponia 1 on every row of this table where Deponia 2 does not: the two share the graphics layer, the debugging aids and the `std::string` helpers, so the
newer generation of the engine starts between Deponia 2 and Deponia 4. Further rows that only Deponia 4 and Deponia 1 differ in (`-O0` against `-O2`, HarfBuzz, typed `wxLog::log<T...>` against
`wxLog::logexpanded`, the glyph-buffer variants of the text printing) are in `src/vis-5.0.1-2017/VERSIONS.md`.

How much the shared code differs (Deponia 1 compared with Deponia 2): of 7,082 functions that both executables define under the same symbol, 46% have the same
size. Where they differ most (functions of another size / functions in common): `TVisionaireObject` 87/98, `TGameControl`
65/93, `TConsole` 54/59, `TVisionaire` 48/85, `TGCharacter` 45/71, `TTable` 39/49, `TGraphicsOGL` 31/41.
`tools/compare_binaries.py` prints this for any two builds.

## How to look at a new build

Quick look (minutes):

1. `python tools/compare_binaries.py <known build> <new build>`: the sizes, hashes and the table above for the pair.
2. `python tools/find_vis_password.py <new executable> <its data.vis>`: finds the password of the data (every string of the executable, narrow and wide, is tried against the directory of the container; the entries must lie inside the file, because the key is made of hexadecimal digits only and a check of `HDR`/`END` alone lets false hits through).
3. The engine build: the references to the wide string "Engine Version: %s (Build %d from Build date: %s)" in the code give the version, the build number and the date (`Init`; e.g. Deponia 2: 4.2.5 / 1185 / Dec  6 2015). `readelf -p .comment` gives the compiler; check `-O0` or `-O2` by reading a tail-call function such as `TGameControl::DisplayConsole`.
4. Run the reconstruction on its data with the password: `tests/vis/realdatatest.exe` with `GAME_PASSW=<password>` from the game folder, or the SDL2 player with `-p <password>`. The first thing that fails is the first difference.

Full comparison (what was done for Deponia 4 and Deponia 2; `src/vis-5.0.1-2017/VERSIONS.md` has the reasons and the pitfalls):

5. Make the cache of each executable: `python tools/crosscompare.py <tree> --original <executable>` writes `build/cross/original-<name>.pkl` (it also compares with the reconstruction of `<tree>`; the table it overwrites is regenerable).
6. `python tools/symdiff.py <first> <second> -o out.md`: classes, methods, free functions and libraries that only one has. A `-O0` build has every inline function as a symbol: read the additions with that in mind.
7. `python tools/origdiff.py <first.pkl> <second.pkl> --engine out.tsv`: calls of the engine that one build makes and the other does not (it reads a `-O0` second build together with what its functions call, three levels down); `--consts`, `--args` and `--conds` are for the numbers, field ids and tests, but between `-O0` and `-O2` they drown in noise (`--conds` especially).
8. `python tools/globaldiff.py <first.pkl> <second.pkl>`: texts and numbers used anywhere in the `T*` code that the other build does not use; `tools/floatconsts.py` for the floating point constants; `tools/assertlines.py` for the line numbers in the asserts, which says in which source files lines were added or removed.
9. `python tools/emucompare.py <first exe> <second exe> [--methods] [--trials N]`: runs the same functions of both executables in an emulator (Unicorn) on the same inputs and compares the results: the check that does not care how the compiler wrote a test. Needs `pip install unicorn`. `tools/condcompare.py` compares the reconstruction compiled at `-O0` with an `-O0` original.
10. The data model: make an IDA listing (`idat64.exe -A -B` on a copy of the executable; plain `idat.exe` refuses an ELF64), then `tools/extract_xml_names.py` and `tools/extract_schema.py` on it (they read `-O2` code; run them in a folder of their own, they write `manifest/*.tsv` there) and compare with `manifest/`.
11. Write what was found in `src/vis-<release>-<year>/VERSIONS.md` (create the tree and its `README.md` for an engine build that has none) and add a row to the tables above.

Keep the runs out of the game folders: the engine writes a `userdata` folder next to `data.vis` (remove it, or run from a copy).

## Linux installers, unpacked (4 Dec 2026)
The installers `.sh` of the Linux games were unpacked in full (the archive is a zip behind the script) to `D:\Games\ScummVM\Dev\games\Visionnaire\<Game>-Linux`, each file checked against the archive
(CRC and size) before the installer was deleted: Anna's Quest, Not Another Weekend, Dude, Edna & Harvey, Pillars book 2, Pillars book 1. **The Dark Eye: Chains of Satinav's installer was kept**: its
`videos/video.vv042` has a bad CRC in the archive (the rest is fine). Which player starts each game, and the passwords, are in the notes of each tree: Edna in `src/vis-4.2.5-2015/VERSIONS.md`, Pillars in
`src/vis-5.0.1-2017/VERSIONS.md`, Satinav in `src/vis-5.0.3-2023/VERSIONS.md`, Dude and Nine Noir in `src/vis-5.3-2024/`.
