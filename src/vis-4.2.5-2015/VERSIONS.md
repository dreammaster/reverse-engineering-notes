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
- The movies that are not VP8 + Vorbis (The Whispered World SE has Theora and H.264/AAC ones) play in the 5.0.1 player since 3 Dec 2026 (`TMovieCodecs`).
- Not done: the Lua `controller`/hook API that the older engine lacks (not an issue: its scripts do not call it).

## Edna & Harvey: Harvey's New Eyes runs in the 5.0.1 player (4 Dec 2026)

The Linux installer (GOG 2.0.0.1, game version 3.0.0442) was unpacked to `...\Visionnaire\EdnaHarveysNewEyes-Linux` (363 files, installer deleted after every file was checked against its archive). Its
executable `harvey` is engine 4.2.5 / 1185 (as Deponia 2); the password of `data.vis` (VIS3, 1,696 entries) is `C88EuCDBXvEwKh`, a **wide** string (`tools/find_vis_password.py`; it takes
minutes on the 38 MB executable). In the 5.0.1 player (`renderscene`, `GAME_PASSW=C88EuCDBXvEwKh`): the language select (`sys_language_select`), then `sys_main_menu` (78 objects), then New Game
plays a movie and reaches `1015 - Schulteich` (Edna in the garden, the box "Do you want to play the tutorial?"; 1,500 frames with random clicks). One Lua error at start, not looked at:
`[string "(30,129)"]:104: unexpected symbol near '<byte>'` (a script of the project that has a character the engine's text conversion does not give Lua as the original does).
- Savegames (31 Dec 2026): the engine constructs its project with version **0xB2** (not the 0xBA of 5.0.1) and a lookup table of **0x31A** ids; a savegame has 174 fields in 14 tables. A savegame that names a higher id does not load. See [`SAVEGAMES.md`](../visionnaire/SAVEGAMES.md).
