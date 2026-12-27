# The Whispered World (2009, Windows, Steam): the oldest build, run in this tree as `EngineBuild::k2009`

Looked at 3 Dec 2026: `D:\Games\ScummVM\Dev\games\Visionnaire\WhisperedWorld-Windows` (Steam, `TWW.exe` of 20 Jul 2009, the README update of 24 Mar 2010). Each statement says whether it rests on the
executable (E), the data (D) or a run of the reconstruction (R). The matrix of all builds is in [`/VERSIONS.md`](../../VERSIONS.md) (the paragraphs "The Whispered World (2009), the Lua API" and "the data").

**This build is older than every release of the other trees** (it has no "Engine Version" string, no mangled symbols, Lua 5.1.2, MSVC 7.10) **but its data model is the one of the later engines with
fewer fields, so the 5.0.1 player runs it with a few places that test `g_engineBuild == EngineBuild::k2009`** (set by the container, never by the name of the game). `/CLAUDE.md` asks for a tree of its own for
a release of its own; this one has been kept as a build of this tree because nearly all of the code is shared and a copy would only have to be merged back. (If a tree is wanted, the places below are what to
carry into it.)

## What the data is (D, E)

| | |
|---|---|
| Executable | `TWW.exe`, 3.4 MB, wrapped by **SteamStub 2.1 (x86)**; unwrapped with Steamless (not kept in the repo) to `build/tww/TWW.unpacked.exe`; IDA database `ida/tww/TWWU.idb` |
| Containers | `data.vis`, `scenes/scene.vsNNN` (79), `characters/character.vcNNN` (42): **`VIS3` with a little endian count and entries**, the key is the MD5 of the **UTF-16** password `VSADV3PL` |
| Project | the last entry of `data.vis` (index 3008, flags 3: XOR with the key, then zlib), **XML**, root `T52`, `T17="127"` (version 0x7F), 58 MB |
| Names | `T<id>`, and **every id of 52 and up is 48 less than in the later engines** (`TXMLNames::GetNrByUtf8Name`) |
| Pictures | PNG (flags 0: stored as they are, 512 of them in `data.vis`) |
| Sound | Ogg **Vorbis**, 44100 Hz (flags 0) |
| Movies | `videos/video.vvNNN` (20): **not a container**, one Ogg file each, **Theora video and Vorbis audio**, the first 0x12C bytes XORed with the key of the UTF-16 password **`MPGV3VIS`** (a wide string of the executable: the MD5 that gives the digits `fe32af6405d4c825` that the first bytes of the files show was found by hashing all the strings of the executable) |
| Lua | Lua 5.1.2; nine global functions and 98 constants, a subset of Deponia 1's; the scripts name a field by its XML name: `MusicValue:setValue(T280, MusicVolume)` |

## What was changed in the tree (R unless said)

| What | Where |
|---|---|
| The directory of a container is tried with a big endian count and the narrow key, then (`g_engineBuild = k2009`) with a little endian count and the UTF-16 key | `baselib/composedfile.cpp` `InitEntries`, `TMemoryBuffer::Decrypt` |
| The XML project: the entry is compressed as a whole (flag 1), so it is inflated before it is parsed | `datastruct/xmlProjectReader.cpp`, `TFile::GetUncompressedLength` |
| `T<id>` of 52 and up is the id + 48 | `TXMLNames.cpp` |
| The project is read once (a second read of the XML tables would duplicate the objects); `UpdateVersion` is given the version of the first read | `gameControl.cpp` `PreLoad` (`g_projectVersion`), `visionaireGame.cpp` `LoadDataGame` |
| **That one read is a whole one** (`type` all, not the preload): without it the parents were never set up (every character had no scene, so Ben and Grandpa were nowhere), the links were never sorted (**the parts of every action ran in the order of the file**) and the fields of older formats were dropped before `UpdateVersion` read them (the 5 "empty field" lines; the game's "holding the left button" action was then thrown away, so there was no verb menu) (24 Dec 2026) | `datastruct/visionaire.cpp` `Load` |
| Every table is read, whatever comes first: the project starts with the **Fonts** (table 3), which the first-table rule (Loadings) skipped, so no subtitles were drawn (24 Dec 2026) | `datastruct/xmlProjectReader.cpp` `openTable` |
| `fixa6` read the sound of a text language with the wrong accessor (a path, not a string): 26,245 "Cannot find field" lines, and no sound; `fix99` reads two fields that the files of that age do not have | `visionaireGameUpgrade.cpp` |
| The Lua globals `T<id>` (the ids of the 2009 build) for the fields | `vscommon/scripting/luaGlobals.cpp` `SetField` |
| **PNG pictures** (libpng is not linked: the decoder of `src/vis-5.3-2024/TPicturePNG.cpp`, which is the same code, with the header decryption of this tree's WebP reader) | `TPicturePNG.cpp`, `TPictureFormat.h`; test `pngtest` |
| **Ogg Vorbis sounds** (the source of 5.3, `AudioDataSourceOggVorbis`) and **resampling** of a sound that is not at the mixer's 48000 Hz (linear) | `soundengine/audioDataSource.*`, `TSoundStreams.cpp` |
| **Ogg movies**: `TMatroskaFile::Open` reads an Ogg file (Theora, Vorbis) into the same tracks and blocks as a Matroska file (the times of the pictures from their number and the frame rate, of the audio from the pages' positions; a packet split in two pages is joined), unscrambling the header in memory (the file in the game's folder is not written) | `baselib/matroskaOgg.cpp`; test `oggtest` |

**A warning that cost two files.** `TMovie::PlayCutScene` / `Finish` of the original scramble and unscramble the header of a movie **in the file** with the key `VIS4MOVPWS` (`DecryptComposedFile`, `EncryptComposedFile`); with the 2009 files, whose key is
`MPGV3VIS`, a run that played the logo movies and skipped them left `video.vv015` and `video.vv018` with their first 0x12C bytes XORed with the key of `VIS4MOVPWS` (UTF-16 MD5, first 16 hex digits `86a989180fca21fe`): the files then
do not open. Under `k2009` `TMovie.cpp` does not touch the file now (the Ogg reader unscrambles in memory). Repair of a damaged file: XOR its first 0x12C bytes again with `86a989180fca21fe` (repeated); the right file starts with
the bytes `29 02 54 61` (`OggS` XORed with `fe32af6405d4c825`).

## What runs (R, `renderscene` and `movieplayertest` in the game folder with `GAME_PASSW=VSADV3PL`)

- The data loads: 3,009 entries, the project of 58 MB in 4.7 s, 79 scenes, 42 characters, 14 scripts; `LoadAndInitGame`, the interfaces and the scripts load; the `GetVolume` script runs (no Lua error).
- The start: the two logo movies (Viva Media, Daedalic; Theora, skippable) play; then the **title screen** is drawn with the picture font ("Continue Game / New Game / Load / Save / Options / Quit Game", the logo, the Viva Media and Daedalic
  marks); the music (`Adventure_Dateien/Musik/maintheme.ogg`, Vorbis 44.1 kHz) opens and plays.
- A click on New Game plays the **intro movie** (the storybook: the moon over the trees is in the frames); this one is not skippable by a key, and ends only after its length (`Intro.ogv`, `video.vv019`, 146 s; the 288 s of `video.vv001` are
  `IngameCredits.ogv`, taken for the intro in an earlier note). `renderscene` `RENDER_SKIP=frame,...` presses a key at those frames, `RENDER_SCENE_FRAME=n` moves the frame at which `RENDER_SCENE` goes to a scene.
- All 20 movie volumes open and give a picture after a seek to the middle (`MOVIETEST_ALL=1 movieplayertest`: 1024x768 or 1024x576, 2.3 to 288.9 s).

## What plays past the intro (4 and 20 Dec 2026, R)

- New Game (the click goes through `ProcessMessage()`, see `renderscene` `RENDER_CLICK`) loads the autosave that `GoToStart` made, plays the **intro movie to its end** (about 1,400 frames of the test player: not skippable, as `skippable` is
  false in the data) and then goes on to **`1001_wagen`**: Sadwick in his caravan (the bed, the stove, the lamp, the bear rug), 13 objects drawn.
- **What stopped it before** (and the one change in the tree): the game stayed in `1000_black`, the log said "'Change scene' action part of action 'GoToStart' ... was not executed because scene is currently faded". The scene action of `1000_black`
  (`Aktion` 77693) starts `GoToStart`; with the autosave loaded, the scene was shown **with a fade** (`TGameControl::Load` -> `ShowScene(scene, true, true)`), the fade loop updates the game (the build has the effect 1 and the delay 0 here) and
  the action ran inside it, with the flag of the scene control set, so the "Change scene" of `GoToStart` was refused. The 2009 executable has the same refusal (case 10 of `sub_401510`, the flag at +0x36C of the scene control, set at the start of
  `sub_4369E0` and cleared at its end) and its `FadeIn` (`sub_5452F0`) updates the game as well (signal 0x100C, which calls the virtual `Update()` of the game control, `sub_4474A0`, which continues the running actions), so it cannot have run the
  action in a fade: `TGameControl::Load` now shows the scene **without the fade** under `k2009` (a WORKAROUND in `gameControl.cpp`: that the 2009 load has no fade is the explanation that fits, it was not read from its `Load()`). The other
  way, to let "Change scene" run during the fade (tried), also reaches `1001_wagen` but changes scenes inside the change of scene.
- The 2009 `Update()` (`sub_4474A0`) calls the continuing of the actions without a condition and the deleting of the finished ones only when the scene control is not fading (`sub_408470`, `sub_408270`; E). `Update()` does the same under `k2009`
  now (25 Dec 2026).
- The picture is drawn 1024x768 at the top left of the 1920x1080 test frame (the game's own window size), not scaled to the frame.
- A run of `renderscene` leaves `userdata_local` (autosave) in the game's folder; delete it between runs: with the old autosave a run starts from the state it had.

## The first chapter's start, played (24 Dec 2026, R; movies off with `RENDER_NOMOVIES=1`)

- New Game: the wake-up cutscene `cutscene_C01` in `1001_wagen` (all its lines, spoken and subtitled; about 270 frames of the test player, during which input does nothing).
- **The verb menu** opens on a held left button (the game's "holding" action, 49, shows the interface "Sadwick - Interface": eye, hand, mouth); releasing on a symbol runs it. The eye on the door: Sadwick walks over and comments. The hand opens the door. **A right click opens the inventory.**
- The exit is active only while the door is open (condition `Tür_offen`; the clickable part is the strip below the open door). Through it: `cutscene_C07`, the scene **`1003_platz`**, `cutscene_C06` (Ben and Grandpa are there).
- **A dialog with choices**: the mouth on Ben: his lines, Sadwick's, and four choices on the scroll at the bottom.
- **Save and load** (slot 3 in the same run): the position of the character and the state of the door come back.
- Test recipe (frames as counted by `renderscene`, from the game folder, `GAME_PASSW=VSADV3PL`):
  `RENDER_CLICK=150:540:450,450:150:350:m,470:150:350:h,520:173:363:m,550:173:363:u,750:110:645:m,770:110:645,1220:585:450:m,1250:585:450:h,1330:563:463:m,1360:563:463:u`.
  `:h` holds the left button (the message the main loop sends after the game's hold time of 150 ms), `:u` releases it, `:m` only moves, `:r` is the right button. The menu and the walks run on the wall clock, so leave a margin between the steps.
- Harness options added for this: `RENDER_NOMOVIES`, `RENDER_POS`, `RENDER_SAVE=frame:slot`, `RENDER_LOAD=frame:slot`, `RENDER_RUNNING=frame` (the running actions in each of 40 frames), `RENDER_DUMP` (object areas, the characters' start scenes), `RENDER_COMMANDS` (the script commands the game uses), `RENDER_SWEEP=frame:length` (every scene in turn).
- Script commands: of those the project uses only 6 (End If, a marker) and 130 ("keep the scene in memory", a hint for loading) have no handler.
- **All 79 scenes** can be entered and draw their picture (`RENDER_SWEEP=10:8`, one run): no asserts, no empty fields, no missing files. The pictures were looked at, not played. The sweep jumps from scene to scene, so what one scene's actions leave behind
  (the German text of the dice scene) stays over the ones after it.
- The engine tests (14 of them, `containertest` ... `datatest`) pass with these changes; both changes apply to `k2009` only.
- "Invalid polygon for object" in the log is harmless: 527 of the project's 1,912 object polygons end with a separator, which the check counts as a last part with no points (one polygon really has a part of fewer than 3 points). The polygons are built the same.

## Items, Spot's menu, the map, fades, menus and keys (25 Dec 2026, R; movies off unless said)

- **Items**: the bear claw is picked up (hand), is listed in the inventory, goes on the cursor with a left click, and used on the stove Sadwick comments and keeps it. Combining items was not tried.
- **Spot's menu**: with Spot in the party (`1003_platz`, set up by the title screen's developer action 7605), pointing at the top right corner unrolls the scroll with its form icons; a click on the fire icon turns Spot into fire and the menu rolls up. The
  other forms were not tried.
- **The map** (`1004_map`): the Autumn Forest with two destinations, their names on hover, a click travels (`cutscene_C05a`, then `1015_ufer`). Leaving `1003_platz` by the map's exit first runs `cutscene_C08a` (Ben calls Sadwick back), as the data says.
  Of the developer actions, 7608 (the map) does nothing from the title screen; it works when run in a loaded game.
- **Fades**: they drew black for one frame instead of fading. `DrawBox()` and `DrawLine()` multiplied their alpha by the top byte of the colour, and a fade's colour is 0. The originals take only red, green and blue from the colour (E:
  `Deponia_Linux.asm` and `Deponia4_Linux.asm`, `TGraphicsOGL::DrawBox` / `DrawLine`); corrected in both renderers, for every build. The effect 3 ("fade out and in") steps down to black and up again.
- **Menus**: Options (subtitles and voices switches, which turn the other on rather than leave both off; the three volume sliders), Continue Game, the Save screen (a click on a slot writes `savegame00.dat`), and Load from the title screen (the slot shows its
  picture and date, and the game comes back).
- **The F-keys and arrow keys did not work** (by the code, D; the letter keys have the same codes in both and matched already): the shortcuts are actions of the data (execution type: the key code, plus 10000 for its release) with the **key codes of SDL 1.2** (arrows 273 to 276, F1 to F12 282 to 293), and the tree matches SDL 2's. Under `k2009`
  `InitGameActions()` translates them, and the number pad's plus and minus count as the main ones (E: `sub_450F20`, the event loop). Tried after that: Escape, Space (markers on the objects while held), T (voices only), F1, F5, F8, F9 and F12 (quick save
  and load bring the character back), M (all volumes to zero), -, Q ("Quit Game?"), Up and Down (the save slots move by one: the scroll step of the two screens is -1, so Up goes to later slots). Not tried: +, Enter, the period, H.
- **The windowed player** (`SDL=1 tools/build.sh 5.0.1-2017`), with sound and movies (26 Dec 2026): the logo movies, the title screen, a click on New Game, the whole intro movie, the wake-up cutscene in `1001_wagen`, the verb menu and the eye on the
  door (spoken and subtitled). Its mix, recorded with SDL's disk driver (`SDL_AUDIODRIVER=disk`, `SDL_DISKAUDIOFILE=<file>`, 48000 Hz s16 stereo), was compared with the game's own files sample by sample: the intro's sound (correlation 1.000, no
  drift, gain 1.0, up to 144 s), the title music (stops at the click) and five wake-up lines (0.999 to 1.000, gain 1.0; those files reach full scale by themselves). On the real device Windows' level meter of the player's audio session shows the
  signal. Not judged: how it sounds to an ear, and whether the pictures of a movie keep step with its sound. From the game's folder, with `C:\mingw64\bin` on the path: `vis-5.0.1-2017_sdl.exe -w -p VSADV3PL data.vis`. It writes its saves to
  `userdata\` there.
- **Driving its window by posted messages**: SDL sends the game's pointer back to the real one when that is not over the window (`WM_MOUSELEAVE`), so the script slid the window under the real pointer for each click.
- Harness options added: `RENDER_RUN_FRAME=n` (the frame of `RENDER_RUN`), `RENDER_SWAPLOG=frame` (the brightness of every shown frame), `RENDER_FADE=effect:ms`, `:d` and `:u` after a key of `RENDER_KEYS` (held, let go), and `RENDER_POS` also lists what the
  character carries.

## Which button releases pick a dialog line and skip a spoken one (27 Dec 2026)

- **Every button going up does** (E). The loop (`sub_450F20`) makes the same messages as the later engines (a release after the hold time, 150 ms in this game's data, is a long click, not a click), but the game's `HandleMouseUp` (`sub_4438F0`) looks at
  the message only after the dialog: with a dialog shown it picks the highlighted line (`sub_426680`) whatever the message is, and with the cursor inactive it skips the line that is spoken (`sub_443640`). Deponia 1 takes only a click and a double
  click, and so did the reconstruction, so **a press held longer than 150 ms did nothing** (a double click, being quick, did). Under `k2009` a long click and a right click count too (`isClick()`, `gameControl.cpp`, here and in `src/visionnaire`).
- Seen in the user's save in `1003_platz` (R): Grandpa's "What do you know about the Autumn Forest?" stayed highlighted after a long click before the change, and is picked by a long click and a right click after it.
- **The test player's `RENDER_SAVE` and `RENDER_LOAD` slots are the autosaves** (`bookmarkNN.dat`, in `userdata_local\VisionaireStudio\renderscene\Savegames\`), not the slots of the menu (`savegameNN.dat`): to start from a player's save, copy it there as
  `bookmark02.dat` (`bookmark00` and `01` are overwritten by the game itself).

## Not done / not known

- Past the start of chapter 1 the puzzles and later chapters are untried (their scenes draw, see the sweep above).
- Whether `UpdateVersion`'s fixes (the project is version 0x7F, so those up to 0xBA apply) give what the 2009 engine did is not known. The five Lua constants that only this build has (`eIndividualAction`, `eActivateStandardCommand` ...) are not looked at.
- `config.ini` of the game's folder (the options of the original's launcher), and the other languages of the movies (the 2009 files have one audio track).
