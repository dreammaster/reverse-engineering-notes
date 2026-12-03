# Engine 5.0.1, build 1189 (2017 and 2019 builds): the reconstruction target

| | |
|---|---|
| Engine release | 5.0.1 |
| Build number | 1189 |
| Builds | **2019** (default): 8 Feb 2019, `-O2` (the Linux build; the GOG Windows build of Deponia 1 says 5.0.1 / 1189 / 30 Apr 2019: the same release compiled again). **2017**: 6 Sep 2017, `-O0` |
| Why "2017" | the folder is named after the earliest build year of any game with this release (`/CLAUDE.md`): Deponia 4's build is the older of the two |
| Project format version | 0xBA = 186 (what `TVisionaireGame` passes to `TVisionaire`; the schema of a savegame says version 186, revision 308) |
| Lua | ScummVM's Lua 5.1 stands for LuaJIT |
| Games of this release | **Deponia 1** (Linux, GOG 4.0.1386, executable `Deponia`, the 2019 build; confirmed completable in the stand-alone player) and **Deponia 4 (Doomsday)** (Linux, GOG 1.2.0267, executable `Deponia4`, the 2017 build; data loads, not played) |
| Compare with | `../vis-5.0.3-2025`, `../vis-4.2.5-2015` |

One code base for both builds: the code follows the 2019 build (Deponia 1), and the few places where the 2017 build (Deponia 4) differs test
`g_engineBuild` (`AppGlobals.h`). The build is chosen from the name of the game when its data is loaded (`selectEngineBuild()` in
`AppFunctions.cpp`: "Deponia 4" is the 2017 build, every other game the 2019 one); `VIS_ENGINE_BUILD=2017` or `2019` in the environment overrides it, so any
data can be run with either. What differs (the text path: HarfBuzz shaping against one character after the other, the glyph cache, the line top of the fonts;
the shaders and the camera of the Shader Toolkit, which the GL backend runs for every game and which do nothing without passes in the data) and what
was done with each difference is in [`MERGE.md`](MERGE.md). What is known about each game is in [`VERSIONS.md`](VERSIONS.md),
[`VERSIONS-deponia1.md`](VERSIONS-deponia1.md) and [`VERSIONS-deponia4.md`](VERSIONS-deponia4.md); the reasons for the code in `NOTES.md`; `COMPARE.md` and
`COVERAGE.md` are the comparison with the original executable and the coverage of the tests; `SYMDIFF.md`, `FUNCDIFF.md` and `ENGINECALLS.md` the generated
comparisons of the 2017 executable with Deponia 1's.

The two workarounds for known bugs of the original Deponia 1 (the mayor's door in the Rathaus, the Viaduct tunnel) are in `TGObjectManager.cpp` and
`TGCharacter.cpp`, marked `WORKAROUND:`; they only act for the game `Deponia` and name the object, area and scene they are for.

Build and run: `SDL=1 tools/build.sh 5.0.1-2017`, then `deponia1.bat` or `deponia4.bat` (they start `vis-5.0.1-2017_sdl.exe` in the game's folder with
its password). Tests: `python tools/tbuild.py <test>.cpp` (the sources are in `tests/vis`).
