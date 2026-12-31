# Engine 5.0.1: the 2017 and the 2019 build in one tree

The matrix of all the builds is in [`/VERSIONS.md`](../../VERSIONS.md). This tree reconstructs engine 5.0.1 / build 1189 as it was built twice:

| Build | Built | Optimisation | Game | Details | Followed when |
|---|---|---|---|---|---|
| 2019 | 8 Feb 2019 | `-O2` | Deponia 1 (Linux, GOG 4.0.1386) | [`VERSIONS-deponia1.md`](VERSIONS-deponia1.md) | `g_engineBuild == EngineBuild::k2019`: the default, and every game that is not listed |
| 2017 | 6 Sep 2017 | `-O0` | Deponia 4 / Doomsday (Linux, GOG 1.2.0267) | [`VERSIONS-deponia4.md`](VERSIONS-deponia4.md) | `EngineBuild::k2017`: the game "Deponia 4", or `VIS_ENGINE_BUILD=2017` |

A third build, **older than the release** (`EngineBuild::k2009`: The Whispered World of 20 Jul 2009, Windows) runs in this player too: little endian containers with the UTF-16 key, an XML project whose names `T<id>` are the ids of the later engines minus 48, PNG pictures, Ogg Vorbis sounds and Ogg Theora movies. It is chosen by the container, not by the game's name; [`VERSIONS-whisperedworld2009.md`](VERSIONS-whisperedworld2009.md) has what is known and where the code tests it.

The folder carries the year of the older build because that is the earliest build year of a game of this release (`/CLAUDE.md`: one folder per version).
The two used to be two trees, `src/vis-5.0.1-2017` and `src/vis-5.0.1-2019` (a copy of it made in October 2026); they were merged on 3 Dec 2026 by a three-way
merge of the sources against the commit the copy was made from (d3fbae6), so the changes made to either since were kept. What the merge did with each
difference is in [`MERGE.md`](MERGE.md).

Other games that run in this tree's player but are of another engine build (Deponia 2 and 3 are engine 4.2.5, The Whispered World Special Edition is 4.2.5 too:
[`../vis-4.2.5-2015`](../vis-4.2.5-2015/VERSIONS.md)) take the 2019 behaviour.

## Where the code tests the build

| What | Where | 2019 | 2017 |
|---|---|---|---|
| Shaping of the text with HarfBuzz, glyphs kept by index | `TFreetypeFont::layoutShaped`, `glyph()`, `GetChar()` | on | off: `layoutPlain`, glyphs by character (`FT_Load_Char`) |
| Letter spacing and the height of the lines | `TCFont::TCFont` (cfont.cpp), `TFreetypeFont::StringLength`, `glyph()` | `StringLength("abc")` first, then the spacing; a space is `size / 4.2` with the spacing set after it | `SetSpacing()` only; the line top follows the highest glyph made so far; the spacing is in the width of a space |
| The text of the log | `Init` (AppFunctions.cpp) | "Build date: Feb  8 2019" | "Build date: Sep  6 2017" |

One function of the older engine (4.2.5: Deponia 2/3, The Whispered World Special Edition) is registered for every game, not tested against `g_engineBuild`: `graphics.setDrawFunc(code)` (`luaGraphics.cpp`, the global `drawLua` of `AppGlobals`, run by `TMasterControl::Draw` after the scene; the 5.0.x engines have `addDrawFunc`/`removeDrawFunc` instead). The scripts of those games call it (`CrossAppPromotion`), and a 5.0.x game never does.

The GL backend of the shaders (`graphicslib/glBackend.*`, `builtinShaders.*`, the camera `matrix1` in `TSdlGraphics::Draw`) came from the 2017 tree; it is on for every
game (`DEPONIA_GL=0` turns off the OpenGL renderer) and does nothing when the data has no shader passes.

## The Pillars of the Earth, book 1 (Linux, GOG 1.1.703): starts in this player (4 Dec 2026)

Unpacked from the installer to `...\Visionnaire\PillarsOfTheEarth-Linux` (1,887 files, installer deleted after every file was checked); book 2 (`PillarsOfTheEarthBook2-Linux`, data only) plays with this executable
(`pillars`, 5.0.1 / 1189). Password of `data.vis`: `gEuXFatgDHPmQ4` (narrow; `GAME_PASSW`). The executable embeds **LuaJIT 2.1.0-beta3** (the other builds have Lua 5.1 or 5.4), LuaSocket 2.0.2,
luasql-mysql 2.3.0, lrexlib-pcre, lua-utf8, luacurl, lfs, Box2D bindings, mobdebug.
- **Loading was minutes, now seconds** (`datastruct/table.cpp`): the data has about 8,000 ActionParts whose ids come twice (ids up to 1,248,380, in a table of 120,000); the original logs
  "table 8 not in sync, recreating index" for each and recreates the index, which changes nothing (the index is kept as the recreation makes it). The recreation is not done, the message is.
- **LuaSocket** (`vscommon/scripting/luaSocket.{h,cpp}`, `luaSocketModules.h` made by `tools/gen_luasocket_modules.py` from `third_party/luasocket/`): `InitLua()` of the original puts `socket.core`,
  `mime.core`, `socket`, `socket.ftp|http|smtp|tp|url`, `ltn12`, `mime`, `mobdebug` into `package.preload`. Without it the game's scripts (`require "socket"` for `socket.gettime`) stopped at line 5
  and the hooks `ControllerInputTimerRun` ... were never defined. The Lua text is the original's (2.0.2); `mime.core` is ported from mime.c; `socket.core` has gettime, sleep, skip, newtry, protect and
  _VERSION, and **no sockets** (`tcp()`, `udp()`, DNS, `select()` say "network access is not available": a game does not use them, and ScummVM has its own networking); `mobdebug` is not done.
  `module()` and `package.seeall` of Lua 5.1 (`luaStdLibs.cpp`) were missing in the tree's package library and LuaSocket's modules start with `module(...)`. Test: `tests/vis/luasockettest.cpp`.
- Run (`renderscene`, `GAME_PASSW=gEuXFatgDHPmQ4`; `RENDER_KEYS=frame[:code:name],...` presses keys): `sys_game_start` ("Press any key": a key at about frame 150), `sys_autosave_warning` (another key),
  `sys_episode_select` (193 objects; a click on the circle "2" shows book two, "Book available on release!").
- **Plays into the first scene (4 Dec 2026).** The menu did not react because the test player (`renderscene`) gave the clicks to `HandleMouseMove`/`HandleMouseUp` and not to `ProcessMessage()` as the
  main loop of `AppFunctions.cpp` does: `ProcessMessage()` is what calls the Lua functions registered with `registerEventHandler("mouseEvent", ...)`, and Pillars' menu is made in Lua
  (`MainMenuInterface`: `OnMainMenuInterfaceMouseMoveEventHandler` hovers a button by the size `graphics.fontDimension` gives its text, the left click acts on the hovered one). Nothing in the engine was wrong
  (called by hand the handler hovers the button); `RENDER_CLICK` now sends move, left down and left up through `ProcessMessage()`. Run: key at 150 and 250, click "Start Book" (960,730; the first click only
  hovers if it is the first), "Yes" of "Start a new game?" (960,804) at about frame 340: the scene `0001_tutorial` (the cathedral, the character, "Walk by left-clicking where you want to go") from about frame 360; a click on the floor (600,820) at frame 480 walks the character and the tutorial goes on to "Move your cursor around the room ... click the right mouse button".
  Still in the log: `[string "(30,829)"]:101: nesting of [[...]] is deprecated` (`ParticlePresets.lua`, a nested `[[` in a comment that LuaJIT reads and ScummVM's Lua 5.1 refuses: LUA_COMPAT_LSTR of
  `common/lua`; only the particle presets are lost), `graphics.createBuffer needs the video card backend`, `Reading of File ./IcarusConfig.ini failed` and `Failed to open soundfile ''`.
  `tests/vis/actiondump.cpp` has `script:<id>` (the Lua text of a script of table 30) and `scriptgrep:<text>` to read the game's Lua.
- Lua 5.4 trees (5.0.3, 5.3): `luaSocket.cpp` is not copied there; LuaSocket 2.0.2's `module(...)` needs a replacement for `setfenv` on 5.4 first (none of the games run there needs socket so far).
- Savegames (31 Dec 2026): Deponia 4's and Deponia 1's `InitType` functions register the same 583 fields, with the same types, versions and savegame flags; both have a lookup table of 0x348 ids and stamp 0xBA. See [`SAVEGAMES.md`](../visionnaire/SAVEGAMES.md).
