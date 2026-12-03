# Merging the Deponia 4 tree into the Deponia 1 tree: what differs and what was done with each

**Done on 3 Dec 2026.** `src/vis-5.0.1-2017` (Deponia 4, engine 5.0.1 built 6 Sep 2017, `-O0`) and `src/vis-5.0.1-2019` (Deponia 1, the same release built
8 Feb 2019, `-O2`) are one tree now, `src/vis-5.0.1-2017` (a folder carries the earliest build year of the games of its release: `/CLAUDE.md`). The merge was a
three-way merge of every source file against the commit the Deponia 4 tree was copied from (d3fbae6), so what either tree changed since was kept (Deponia 1's
play-test fixes and workarounds, Deponia 4's GL backend). The code is Deponia 1's; the places where the 2017 build differs test `g_engineBuild`
(`EngineBuild::k2019` or `k2017`, `AppGlobals.h`), chosen by the name of the game when the data is loaded (`selectEngineBuild()`; `VIS_ENGINE_BUILD=2017|2019`
overrides it). The table below is the list that was worked from; the last column of the first table, "In the merged engine", is what was decided, and
the section after the tables says what is in the code.

## Differences that need a decision in the merged engine

| # | What | Deponia 1 | Deponia 4 | How known | In the merged engine |
|---|---|---|---|---|---|
| 1 | Text shaping | `RenderString_i` cuts a string into runs of one script (`itemize`), shapes each with HarfBuzz (direction, script, language `ar`), glyphs by index | one character at a time (`decode_utf8_next_char`, `GetChar`), no shaping | calls of `hb_*` (only in `RenderString_i`), listings | a switch in `TFreetypeFont` (`shaping`): on for Deponia 1, off for Deponia 4. Needed for Arabic/right-to-left and ligatures only. `src/vis-5.0.1-2019` has the shaped path, `src/vis-5.0.1-2017` the plain one |
| 2 | Glyph cache key | `HashMap<int,int>` character to glyph index, glyphs by index (`GetCharIndex`, `CreateCharIndex`) | glyphs by character (`CreateChar`, `FT_Load_Char`) | listings, symbols | follows 1; the same bitmaps and metrics |
| 3 | Height of the game's fonts | `TCFont` measures "abc" (`StringLength`), then sets the lock flag and the spacing: the line top (`_maxBearingY`) is fixed from "abc" | `TCFont` only calls `SetSpacing()`; `LockHeight()` is called by the editor GUI's fonts only: the line top follows the highest glyph made so far | listings of both `TCFont` constructors/`OnEvent`, `CreateChar`; `tests/vis/ftfonttest.cpp` (Deponia 4's behaviour) | **Deponia 1's**: it removes a line that moves when a taller glyph first appears. Keep as a setting only if a Deponia 4 data set shows text that depends on the old behaviour |
| 4 | Width of a space with letter spacing | measured with spacing 0 (because of 3): `int(size / 4.2)`, then the spacing is added | `int(size / 4.2 + spacing)` and the spacing again | listings, `ftfonttest` | follows 3 |
| 5 | Rendered text cache | `TGText` keeps `std::vector<GLCharBuffer*>` (glyph vertices per line); `TFontManager::PrintTextLines` and `TCFont::PrintText/PrintTextLines` take the buffer | none: the text is laid out every frame | symbols (signatures), `TGText` constructor/destructor | speed only; the reconstruction does not batch glyphs, so keep Deponia 4's signatures (no buffer). A GL backend can add the cache |
| 6 | Text shader | extra shader file `outline.bin` (shader object at `+0x6B0`, loaded in `ResizeScene`), uniform `borderColor` set in `RenderString_i`; `SetOffset` updates 7 shaders | no `outline.bin`; has `sht_color.bin`; `SetOffset` updates 5 | strings, listings | only for a GL backend: load the shaders the data names. Nothing in the reconstruction |
| 7 | `TGraphicsOGL` | `EnableMipmaps(int)` and `SetEmptyTexture(int,int,int)` are empty; `graphicsOGL.cpp` has 5 + 2 more lines before 0x4F3 / 0x94E | both contain `assert(false)` ("must not be called") | symbols, assert line numbers | keep the empty functions (they are called from nowhere that matters) |
| 8 | `cfont.cpp` | 4 more lines before line 0x155 and 5 more before 0x2A2 | | assert line numbers | probably the `GLCharBuffer` argument and the spacing priming of 3 and 5 (the lines were not located) |
| 9 | Logging | `wxLog::logexpanded(fmt, ...)` at every site | typed `wxLog::log<T...>(fmt, T...)` at most sites | symbols (676 and 65 sites of `logexpanded` against 172 + 161 + 71 + ... of `log`) | keep one API in `WxStub.h`; no behaviour |
| 10 | Platform SDK layer | `TGameClientSDK` methods inline `GetSteamSDK` etc. | explicit accessors (`GetSteamSDK`, `GetGalaxySDK`, `GetSteamStatus`, `GetGalaxyStatus`, `Update`, `InitSDK`, `DeleteCloudSavegame`) | every string and call of the three classes compared: no string differs; the calls differ only in inlining and constructors (the listener classes have explicit constructors at `-O0`) | no difference in behaviour; Deponia 4's accessors are inline helpers of Deponia 1's code |
| 11 | Libraries | HarfBuzz 1.8.8 linked; `libpng12.so.0`, `libopenal.so.1`, `voices_ES/IT.lua` shipped | no HarfBuzz; none of those three | symbols, game folders | HarfBuzz follows 1; the rest is packaging |

## Differences that are in the data or the harness, not the engine

| What | Detail |
|---|---|
| Password | Deponia 1 `ykgT6QsrRNv9XR`, Deponia 4 `RHgPi6dmqvu6uT`, both narrow strings |
| Shader Toolkit script | Deponia 4's data runs a Lua `DataDumper` at load that calls `pcall(string.dump, f)`; ScummVM's `lua_dump` is fatal. `InitLua` in `src/vis-5.0.1-2017` replaces `string.dump` by a function that raises a Lua error (`WORKAROUND:`). **Put it in the merged `InitLua`** (and in `scriptingutils.cpp`'s `traverseTable`, which also calls `lua_dump`, not reached yet) |
| Lightmap test | `realdatatest` loads `1001_lightmap.webp#s#000#00002#`, a name of Deponia 1's data; Deponia 4's `scene.vs000` has no entries, so the test line is Deponia 1's own (the open question about Deponia 2's data with this name is in `src/vis-4.2.5-2015/VERSIONS-deponia2.md`) |
| Fonts | Deponia 4 has one TrueType font (`SourceHanSansCN-Medium.otf`), Deponia 1 twelve; `tests/vis/realdatatest.cpp` checks for 12 |
| Volumes | Deponia 4: 168 scene, 328 character and 66 video volumes; Deponia 1: 74, 84, 42 |

## What is the same (checked, no merge work)

- the 194 `T*` classes and their methods (Deponia 4's 214 include 20 helper classes whose members Deponia 1 inlines), the XML name table, the record schema;
- the order of engine calls of every function that both define (51 of 2,923 functions differ for Deponia 1, none a logic difference; devirtualized calls, sort comparators, `x_assert`, `toUTF`);
- the numbers (1,028 against 1,030 distinct constants in `T*` code; the rest are assert line numbers and `-O0` case labels), the texts (1,758 against 1,739 literals; standard library exception texts and format helpers), the floating point constants, the order of the field ids written by the constructors read;
- the line numbers of the asserts in 38 of the 39 source files that have them;
- the class layouts as far as the 1,651 methods that ran in the emulator on random objects use them (a moved member shows as a difference; only `TFreetypeFont` and `TGText` did).

## Not checked

Conditions in functions the emulator could not run (718 of the 2,369 candidates: those needing a real `wxString`, `TVisObjRef` or object graph), the build number of Deponia 4's engine, the details of
`TGraphicsOGL`'s other methods, the shaders in the data, and anything that only shows in play (`src/vis-5.0.1-2017` has been run on the data up to the end of loading, not played).

## What the merge did, row by row

| # | Done |
|---|---|
| 1 | `TFreetypeFont::layoutShaped` (2019) and `layoutPlain` (2017); `RenderString` calls the one of the font's `_shaping`, which is set from `g_engineBuild` when the font is made |
| 2 | `glyph()` takes an index of the face (2019) or the character (2017, `FT_Load_Char`); the key of `_glyphs` is the one or the other, a font never uses both |
| 3 | `TCFont::TCFont`: 2019 measures "abc" and sets `_spacingFlag`; 2017 calls `SetSpacing()` only. Not Deponia 1's behaviour for both as the table proposed: the 2017 text path is the original's, and `tests/vis/ftfonttest.cpp` (which selects the 2017 build) tests it. NOTE: the 2019 path sets `_spacingFlag` but nothing reads it, so the "lock" that the original has after the measure is not implemented there (found while merging; not changed) |
| 4 | `TFreetypeFont::StringLength`: the space branch is taken when the build is 2019, or the space has no advance (2017) |
| 5 | not merged as a difference: the reconstruction ignores the `GLCharBuffer` argument, so the 2019 signatures (with the buffer, `nullptr` by default) stay for both builds, and `TGText` keeps its `_buffers` |
| 6, 7 | `outline.bin` and the empty `EnableMipmaps`/`SetEmptyTexture` stay as the 2019 tree has them (a GL backend loads the shaders the data names) |
| 8, 9, 10, 11 | no behaviour; the 2019 tree's code is kept (`logexpanded`, inline SDK accessors; HarfBuzz is linked for both) |
| Password | the 2019 default (`passw` in `AppGlobals.cpp`) stays; `deponia1.bat` and `deponia4.bat` pass `-p` |
| `string.dump` | already in both: the 2019 tree had taken the token replacement of `InitLua` (`visLua.cpp`) and has `scriptingutils.cpp`'s traversal without `lua_dump` |
| GL backend | `graphicslib/glBackend.*`, `builtinShaders.*`, `TSdlGraphics` (the OpenGL renderer asked for first, `AfterDrawScene` runs the passes, `matrix1` applied to pictures, `DEPONIA_LUA`) came over unchanged and are on for every game; the 2019 tree's `DEPONIA_ACTIONS` stays |
| `luaSystem.cpp` | both sets of `steam` stubs (`getMotionData`, `showBindingPanel` from 2017) |
| `AppFunctions.cpp` | `SDL_GL_SetSwapInterval(1)` is gone: SDL's renderer sets the interval (2017); the log line of the engine version has the date of the build in use |

