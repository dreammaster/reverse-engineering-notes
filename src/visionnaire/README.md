# The combined engine

One codebase that plays the games of all the engine releases reconstructed in the other trees of `src/`, chosen at run time.
It is the tree meant to go into ScummVM, and new fixes go here. The `vis-<release>-<year>` trees are what it was merged from
(5.0.1 with 4.2.5 and 2009, 5.0.3, 5.3); they stay as the reference for how one release behaves.

## Building and running

```
PATH=/c/mingw64/bin:$PATH SDL=1 tools/build.sh visionnaire
src/visionnaire/visionnaire_sdl.exe <game folder>
```

Build without `-O2`: with it the link fails on `Common::File::~File()` (the ScummVM headers used by the Lua build).

The only argument is the folder of a game. `detection.cpp` searches it (three levels deep) for one of the files listed in
`detectionTables.h` (size, then MD5 of the first 5000 bytes, as ScummVM does), which gives the game's id, its engine
release and the password of its archives. The player then runs in the folder of that file, so `config.ini` and `userdata/`
are the same as when a single-release player is started there, and savegames carry over. The game's `config.ini` decides
full screen or window; `VISIONNAIRE_WINDOWED=1` asks for a window.

To add a game, or another release of one: a line in `kGameFiles` (and in `kGameNames` for a new game). The size is that of
the main archive, the MD5 is `head -c 5000 <file> | md5sum`, and the password comes from the player's executable
(`tools/find_vis_password.py`).

## Layout

| Where | What | Namespace |
|---|---|---|
| the root | the launcher (`player.cpp`), the list of games (`detection.cpp`, `detectionTables.h`) | `Visionnaire` |
| `main.cpp` (in the root) | `main()`; not used inside ScummVM | none |
| `baselib/` | files, archives, XML, the string and buffer classes, hashes, timers, paths | `Visionnaire::Shared` |
| `utils/` | assertions, events and signals, tweens and easing | `Visionnaire::Shared` |
| `datastruct/` | the game's data: tables, records, fields, project readers | `Visionnaire::Shared` |
| `vstables/` | the record schema, and the typed handles onto records (`TT*`, `TSText`) | `Visionnaire::Shared` |
| `vscommon/`, `vscommon/scripting/` | fonts, animations, object access; the Lua bindings | `Visionnaire::Shared` |
| `vsplayer/` | the running game's classes (`TG*`), the drawable base classes, the console | `Visionnaire::Shared` |
| `vsplayer/actions/` | the running of actions (`TGAction`) | `Visionnaire::Shared` |
| `vsplayer/handlers/` | the classes the game creates, which follow changes of their data (`TH*`) | `Visionnaire::Shared` |
| `vsplayer/managed/` | the base classes of what is shown and animated (`TManagedObject`, `TM*`) | `Visionnaire::Shared` |
| `vsplayer/control/`, `vsplayer/main/` | the game, scene, cursor and master controls; start-up and globals | `Visionnaire::Shared` |
| `vsplayer/scripting/` | the player's Lua commands | `Visionnaire::Shared` |
| `graphicslib/` | pictures, sprites, fonts, particles and the graphics backends | `Visionnaire::Shared` |
| `soundengine/` | the mixer and the sound streams | `Visionnaire::Shared` |
| `mmedialib/` | movies | `Visionnaire::Shared` |
| `p2t/` | the triangulation library of the way system | `Visionnaire::Shared` |
| `v501/` | the sound system of the releases before 5.0.3 (volumes in percent) | `Visionnaire::V501` |
| `v503/` | the sound system of 5.0.3 and 5.3 (decibels, audio busses: `soundengine/BUSSES.md`) | `Visionnaire::V503` |
| `thirdparty/lua51.cpp`, `thirdparty/lua54.cpp` | the two Lua libraries, built as C++ | `...::Lua51`, `...::Lua54` |
| `stubs/` | stand-ins with the names of the real libraries (SDL, wxWidgets, glm) | as the originals (global; glm's in `Shared`) |

A header is included by its path from this folder (`"vsplayer/managed/TMObject.h"`). Where the original engine's folder of a
class is known, from the file names in its assertions (`manifest/source_layout.tsv`) or from its neighbours in the order of the
binary (`manifest/proprietary_classes.tsv`), the class is in the folder of that name. `utils/` and `stubs/`, and the
subfolders `actions/`, `handlers/` and `managed/` of `vsplayer/`, are groupings of this reconstruction. The tests of `tests/vis/`
include headers by their bare names, as the other trees have them in their roots: `tools/tbuild.py` adds the folders to its
search path, and a new folder has to be added there.

The C media libraries (SDL, FreeType, HarfBuzz, Ogg, Vorbis, Opus, Theora, VPX, WebP, FAAD2, OpenH264) are linked
unchanged, to be replaced by ScummVM's.

There are no version namespaces for the rest: a class exists once, and a bug is fixed once.

## Differences between releases

`g_engineVersion` (`vsplayer/main/AppGlobals.h`, `enum class EngineVersion`: `k2009`, `k425`, `k501d2017`, `k501d2019`, `k503`, `k53`)
is set from the list of games before anything else runs. The rule:

- an older release behaves as its own tree did;
- what a later release does differently is behind a test, such as `g_engineVersion >= EngineVersion::k503`;
- something that is only added (a new command, a new Lua function, a field no older data has) needs no test.

Places where a release differs in data, not only behaviour:

- **Record schema** (`vstables/records.cpp`). Links that 5.0.3 (`linkFrom503`) and 5.3 (`TTypeData`'s last argument) gave to
  existing fields are not set for older releases. 5.0.3 has its own fields 879-881 (`k...503` in `fieldIds.h`), whose
  numbers 5.3 gave to others.
- **Savegames** are written with the field set and version of the game's own engine, so that the original loads them
  ([`SAVEGAMES.md`](SAVEGAMES.md)). A field added to the schema needs nothing there: its id is above the older limits.
- **XML names**: field 3 is `t` before 5.3 and `top` from 5.3; the 2009 build names fields `T<number>`, also as Lua globals.
- **Lua**: 5.1 (ScummVM's `common/lua`) before 5.0.3, 5.4 from 5.0.3. The bindings are compiled once:
  `vscommon/scripting/luaApi.h` declares `lua_*` and `luaL_*` functions that go to the library of the running game through
  `LuaBackend`. A function of the Lua API that is not there yet is added in `luaFunctions.inc` or `luaApi.h`.
- **Sound**: `TSoundManager` is the interface; `masterControl.cpp` makes the `V501` or `V503` class. Its methods have
  defaults that do nothing, so a method of `v501/` or `v503/` must say `override`, or a changed signature goes unnoticed.

The combined record schema can be compared with a tree's with `tests/vis/schemadump.cpp`. The only differences left are
fields that are additions.

## Tests

The tests of `tests/vis/` build against this tree with the release to test:

```
PATH=/c/mingw64/bin:$PATH python tools/tbuild.py <test>.cpp --game combined --engine k503
```

Most tests were written for 5.0.1. As 5.0.3 or 5.3, these fail or do not build because the release differs:
`condtest` (conditions of any number of parts), `luastdtest` (Lua 5.1 basics), `luasockettest` (opened for Lua 5.1 only),
`particlefiletest` (new particles have default positions), `sound2test` (the sound of 5.0.1), `xmltest` (project
version), and for 5.3 `particletest`, which aborts because particles on objects are not reconstructed for 5.3.

## Not done

- The new tree has been through the test suite and a short start of every game; none has been played through with it.
- What the per-release trees had not reconstructed (their `NOTES.md` and `VERSIONS.md`) is still missing here.
