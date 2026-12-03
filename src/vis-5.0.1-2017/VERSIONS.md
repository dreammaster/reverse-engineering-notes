# Engine 5.0.1: the 2017 and the 2019 build in one tree

The matrix of all the builds is in [`/VERSIONS.md`](../../VERSIONS.md). This tree reconstructs engine 5.0.1 / build 1189 as it was built twice:

| Build | Built | Optimisation | Game | Details | Followed when |
|---|---|---|---|---|---|
| 2019 | 8 Feb 2019 | `-O2` | Deponia 1 (Linux, GOG 4.0.1386) | [`VERSIONS-deponia1.md`](VERSIONS-deponia1.md) | `g_engineBuild == EngineBuild::k2019`: the default, and every game that is not listed |
| 2017 | 6 Sep 2017 | `-O0` | Deponia 4 / Doomsday (Linux, GOG 1.2.0267) | [`VERSIONS-deponia4.md`](VERSIONS-deponia4.md) | `EngineBuild::k2017`: the game "Deponia 4", or `VIS_ENGINE_BUILD=2017` |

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
