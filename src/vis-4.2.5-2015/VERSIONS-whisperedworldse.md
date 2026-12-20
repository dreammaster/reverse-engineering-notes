# The Whispered World Special Edition (Linux, GOG) is engine 4.2.5

Looked at 3 Dec 2026: `D:\Games\ScummVM\Dev\games\Visionnaire\WhisperedWorldSE-Linux` (the GOG installer `the_whispered_world_special_edition_en_3_2_0419_16378.sh`, unpacked:
`data/noarch/game`). The question was whether the game needs a source tree of its own or runs in a tree that exists. **It needs none: it is engine 4.2.5, the build of
Deponia 2 and 3, and it plays in the reconstruction `src/vis-5.0.1-2017` the way they do.** Each statement says whether it rests on the executable (E), the data (D) or a run of the
reconstruction (R).

| | |
|---|---|
| Game version | 3.2.0419 (`version.txt`); the game's own log says 3.2.0418 (the string in the data) (D) |
| Executable | `TWWSE`, 22,364,946 bytes, sha1 `338a180e1e2e`: **Deponia 2's executable, 34 bytes different** (the build id and the password; `cmp -l` against `Deponia2`), with the same symbols (E) |
| Engine | 4.2.5, build 1185, built 6 Dec 2015 (as Deponia 2/3). The patch notes (`changes.txt`) agree: version 3.2.0418 of 21 Mar 2017 says "Engine Update to Visionaire 4.2.5" (D) |
| `data.vis` | 115,227,396 bytes, `VIS3`, **big endian** entry count 3,359 (the 2009 Windows build's is little endian, 3,009 entries): the container of the Deponia games (D) |
| Password | `KabPoomkPy96kY`, a wide string of the executable (`tools/find_vis_password.py`) (E, D) |
| Project format | **0xB2 = 178**, read from the file (a test program that calls `TVisionaire::Load` and prints its `outVersion`; the 4.2.5 format, as Deponia 2's); `TVisionaireGame::Load` upgrades it to 0xBA on loading, as for Deponia 2 and 3 (R) |
| Volumes | 84 `scenes/scene.vsNNN`, 45 `characters/character.vcNNN`, 21 `videos/video.vvNNN`; no interface or object volumes (the `GameInterfaceComposedFiles` and `GameObjectComposedFiles` are 0) (D, R) |
| Pictures | WebP (all 400 of the sample of `realdatatest` decode) (R) |
| Sound | Opus in Ogg: 60 of 60 opened by `realdatatest` (R) |
| Movies | Matroska, 21 volumes. 18 are **VP8 + Vorbis** and open with the reconstruction's player (`movieplayertest`, `MOVIETEST_ALL=1`); the other three (Theora, H.264 + AAC) open with the codecs added on 3 Dec 2026 (see below) (D, R) |
| Window / game name | `The Whispered World Special Edition`, window **1024x768** (R) |
| Languages | DE, EN, IT, ES, RU, PL (the language select lists them); voice scripts `voices_DE/EN/RU.lua` (D, R) |
| Fonts | none are TrueType (`freetype: 0 fonts made`); the text is drawn with picture fonts (R) |

## The reconstruction on the data (R)

All of it run with the reconstruction of `src/vis-5.0.1-2017` (there is no code in this tree: `python tools/tbuild.py ... --game 4.2.5` has no sources to build) from
the game folder with `GAME_PASSW=KabPoomkPy96kY`:

- `tests/vis/realdatatest.exe`: the directory is read (3,359 files), `PreLoad` and `LoadAndInitGame` succeed (`game name 'The Whispered World Special Edition'`), the interfaces and scripts load,
  the pictures give their sizes. The two failures of that test are its own expectations of Deponia 1's data (`1001_lightmap.webp#s#000#00002#` is a name the test builds; "12 TrueType fonts"), as for Deponia 2 and 3. The two messages every log has appear too:
  `assertion failed: ObjectsHash.size() == Objects.size()` and `table 21 not in sync`.
- `tests/vis/renderscene.exe` (headless, software backend; `RENDER_CLICK=frame:x:y,...`): the language select (six flags), a click on the check mark runs the start action (the game's
  `General Information` block is in the log), the title screen (`start_screen`: "Continue Game / New Game / Load / Save / Options / Quit Game", the crystal ball, the version 3.2.0419), a click on New Game
  plays the intro movie (`Intro.mkv`, VP8: decoded, the title card over the sleeping Sadwick is in the frames), then the first scene `1001_wagen` (Sadwick's wagon) with the question
  "Do you want to play the tutorial?" drawn correctly; "No" starts the game: Sadwick stands in the wagon and the interface is drawn, and 1,750 frames of random clicks (`RENDER_MONKEY`) give no Lua error and no new message. The data's own scripts run (`sys_language_select`, `sys_core`, the `EventHandler`, `GlobalFunctions`, `CrossAppPromotion` ...).
- `renderscene` draws the scene in the 1024x768 corner of its 1920x1080 frame: that backend's size is fixed, the SDL player's window follows the game (1024x768).

## What differs from the 5.0.1 engine, and what was done

1. **`graphics.setDrawFunc(code)` was missing** (R: the Lua error `attempt to call field 'setDrawFunc' (a nil value)` at line 86 of the script `CrossAppPromotion`, id 52, after every New Game, load or
   `sys_stopBanner`; Deponia 2 and 3 have the same script). The function is only in 4.2.5 (E: `graphics_setDrawFunc`, a table entry of `Deponia2`/`TWWSE`; the whole function
   is `drawLua.assign(luaL_checklstring(L, 1))`, a global `std::string drawLua`), and `TMasterControl::Draw` runs it after `TSceneControl::Draw`: `if (drawLua != "") { luaL_loadstring(L, drawLua); lua_pcall(L, 0, LUA_MULTRET, 0); }`.
   Added to `src/vis-5.0.1-2017` (`graphics_setDrawFunc` in `luaGraphics.cpp`, `drawLua` in `AppGlobals`, the call in `TMasterControl::Draw`). It is registered for every game,
   not under `g_engineBuild`: a game of the 5.0.x engines never calls it. The scripts of the three games (Deponia 2/3, The Whispered World SE) call it with `""` or `"drawBanner()"` (the
   advertisement banner of the main menu, which needs a server: with no network nothing is drawn).
2. **Three movies were not VP8 + Vorbis**: `video.vv013` (1024x768, 7 s) and `video.vv016` (1024x768, 7 s; the Daedalic logo, `daedalic_intro.mkv`) are **Theora** with no sound, `video.vv019`
   (`silence_trailer.mkv`, 1024x436, 101.7 s, the ending) is **H.264 + AAC** (D: the codec ids in the Matroska header). The original plays them with its ffmpeg 56. Not an engine difference:
   the player of `src/vis-5.0.1-2017` has decoders for them now (`TMovieCodecs.{h,cpp}`: libtheora, OpenH264 and FAAD2 from `third_party/`, 3 Dec 2026). Checked by a run (R): all 21 movies
   of the data (`videos/video.vv000`-`vv020`) open and show a picture after a seek to the middle (`MOVIETEST_ALL=1 movieplayertest`, which also plays the three of them in the real clock); the
   Theora movies give all of their 176 pictures; the H.264 one gives 3,048 pictures for 3,048 blocks in the order of display (its blocks are in decoding order, 1,119 of them with a time
   before the one before: the player keeps the sorted times and the decoder's own time for each picture) and its AAC track (101.7 s at 48000 Hz, 2 channels) decodes with no error but is
   **silent** (peak 1 in 32768: it is the "silence trailer"; so the sound path of H.264's movie is only known to work as far as its length and format go).
   H.264 needs the empty call at the end of the stream (the decoder holds the last access unit until then).
3. **`sys_setLightmap not found!` / `start_setLightmap not found!`** in the log: the script `setLightmap` calls `callAction("<scene id>_setLightmap")` for every scene and the system scenes have no such action (D). Looks like the original's own message; not looked at further.
4. Only the text path is not the engine's own: the player follows the 2019 build (HarfBuzz shaping on); 4.2.5 has no HarfBuzz. No text looked wrong in the screens checked (the title menu, the language select, the tutorial question).

## Not looked at

The Windows Steam build of the **Special Edition** (the data should be the same; its executable is not known to be wrapped), the macOS build, a play-through past the first scene, the savegames (`bookmark*.dat`) and the achievements.
The original 2009 Windows `TWW.exe` is another engine, older than every tree here, and Steam-DRM wrapped: see `/VERSIONS.md`.
