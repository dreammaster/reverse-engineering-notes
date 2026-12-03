# Engine 4.2.5: the games and where they differ from the 5.0.1 tree

The matrix of all the builds is in [`/VERSIONS.md`](../../VERSIONS.md). This engine has one build (4.2.5 / 1185, 6 Dec 2015, one executable for every game of it) and no code of its own yet:
its games run in the reconstruction of `../vis-5.0.1-2017` (`deponia2.bat`, `deponia3.bat`, `whisperedworldse.bat`), which upgrades the project format 0xB2 of their data to the 0xBA it reads.

| Game | Executable | Details |
|---|---|---|
| Deponia 2 (Chaos on Deponia), Linux GOG 3.3.2351 | `Deponia2`, sha1 `6d2042d8c5a2` | [`VERSIONS-deponia2.md`](VERSIONS-deponia2.md) (also: the comparison of the executable with Deponia 1 and 4) |
| Deponia 3 (Goodbye Deponia), Linux GOG 3.3.3335 | `Deponia3` = Deponia 2's executable, 34 bytes different | [`VERSIONS-deponia3.md`](VERSIONS-deponia3.md) |
| The Whispered World Special Edition, Linux GOG 3.2.0419 | `TWWSE` = Deponia 2's executable, 34 bytes different | [`VERSIONS-whisperedworldse.md`](VERSIONS-whisperedworldse.md): plays through the start in the 5.0.1 player, no tree of its own needed |

What the 5.0.1 tree does for the older engine (all games above):

- It takes the 2019 build's behaviour (`g_engineBuild`, see its `VERSIONS.md`): the text path is the 2019 one although 4.2.5 has no HarfBuzz; no screen has looked wrong.
- `graphics.setDrawFunc` (4.2.5 only, used by the scripts' advertisement banner) is registered for every game: `luaGraphics.cpp`, `drawLua` in `AppGlobals`, run by `TMasterControl::Draw`.
- The data's three-pass differences to the newer builds (32 fields and 3 record classes that Deponia 2's data does not have) need nothing: a missing field keeps its default (`VERSIONS-deponia2.md`).
- Not done: the movies that are not VP8 + Vorbis (The Whispered World SE has Theora and H.264/AAC ones), and the Lua `controller`/hook API that the older engine lacks (not an issue: its scripts do not call it).
