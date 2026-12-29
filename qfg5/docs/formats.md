# Quest for Glory V (1998/99, GOG release) â€“ file formats

Everything here was derived from `QfG5.exe` (PE32, timestamp 1999-02-08, MSVC 6) and then
validated against the GOG install (`D:\GOG Games\Quest for Glory 5`) with the tools in `src/tools`.
Status legend: **verified** = parsed every file of that kind without error; **partial** = header only.

## Install layout

| Path | What |
|------|------|
| `QfG5.exe` | The engine ("G2"/"QG" C++ classes). Imports DirectDraw, DirectInput, DirectSound, DirectPlay (lobby), WinSock. |
| `QfG5.cfg` | 4 byte file `2E 0D 0A 1A`, read by `QGConfig_ctor` (sub_4B5D60). Meaning unknown. |
| `WDATA\QFG5.PRF` | Preferences, created on first run (dword version `0x12`). Not present in a fresh install. |
| `WData\Rooms\RoomNNN.dll` | Native x86 room scripts (see below). 65 files. |
| `DATA\*.SPK` | Resource archives (see below): `CDA` speech/animation, `CDN`, `HDN`, `HDNW` graphics/audio/data. |
| `DATA\Qgm\*.QGM`, `DATA\RGD\*.RGD` | Loose message-tree and region files. |
| `DATA\MOV\NN.MOV` | Cut scenes: ordinary QuickTime movies, played through `QuickTime.qts` (the QuickTime for Windows runtime, loaded by `QuickTime_Load`, sub_4EB800). |
| `IMPORTS\*.sav`, `Characters\` | Imported save games (text, see below) / saved characters. |
| `SierraNW.DLL`, `SNWValid.dll` | Sierra Network (SIGS) multiplayer DLLs; not shipped in the GOG install. |

## SPK archives â€“ **verified** (all four archives, 0 out of bounds, 0 overlaps)

Reader: `src/spk.cpp`; check with `spkdump check <file>`. Engine function: `QGFileInfo_ReadSpkIndexes` (sub_45C690).

```
u32 magic       0xFFAACCEE
u32 dataStart   0x90   (= 16 + 16*8)
u32 numTypes    16
u16 version     0x0200
u16 numbered    1 = records have a numeric id (CDN, HDN, HDNW); 0 = records have a name (CDA)
{ u32 type; u32 chunkOffset; } * numTypes     // 'type' is simply 0..15

chunk (at chunkOffset):
  u32 magic 0xFFEEFFEE
  u32 size        // including these 16 bytes
  u32 numRecords
  u32 reserved    // 0x00404643 in every file: a stale pointer, ignored
  numbered:  { u32 id;  u32 offset; u32 size; } * numRecords
  named:     { char name[]\0;  u32 offset; u32 size; } * numRecords
```

`offset` is an absolute file position of the resource inside the same `.SPK`. The key of a resource is
`(type, id)` â€“ ids repeat across types (CDN has 265 ids present in several types).
The engine keeps one list per type (0x1C bytes each, at `QGFileInfo+0x18`) and records which archive
(index into the sorted archive-name list) each record came from, so a resource can live in any of the
archives found in `DATA\`; later archives are expected to override earlier ones (not yet verified).

Records cover 99.7% of each file's bytes (the rest is the index).

### Resource types seen (first bytes of the data; meaning is a guess unless noted)

| Archive | Type | Count | Leading bytes | Notes |
|---------|------|------:|---------------|-------|
| HDNW | 12 | 1365 | `TRIM`(1159) / `VOX8`(206) as LE dwords | ANM animations, see "MDL / ANM" below |
| HDNW | 13 | 258 | `TRIM` (245) / `VOX8` (13) | MDL 3-D models, see below |
| HDNW | 14 | 5 | small ints | QGF fonts, see below |
| CDN  | 1  | 155 | small ints | per-room data (155 rooms/scenes) |
| CDN  | 2  | 996 | small ints | GRA graphics, see "GRA graphics" below (HDN type 2 = 36 more) |
| CDN  | 3  | 155 | `00 00 01 90` | ~450 KB each, background pictures? |
| CDN  | 4  | 155 | ASCII `QFG5` | 1192 bytes each, per-room header |
| CDN  | 5  | 122 | ASCII ` MGQ` | message trees (same format as `DATA\Qgm\*.QGM`) |
| CDN  | 6,7,8,15 | 111/111/155/30 | | 16-bit pixel data (`7FFF`) in type 8 |
| HDN  | 11 | 1132 | `RIFF` | WAVE audio, ordinary files |
| HDN  | 3  | 1 | `BM`  | one Windows BMP (3.6 MB) |
| HDN  | 2,5,6 | 36/6/1 | | |
| CDA  | 9  | 3894 | `8E 00 ..` | lip-sync tracks, see "Lip-sync tracks" below |
| CDA  | 10 | 3880 | `RIFF` | WAVE audio â€“ speech |

Names in CDA look like `s05k0104.001`; types 9 and 10 hold the same names with different extensions.

## Room DLLs â€“ **verified mapping** (`src/rooms.cpp`, `roomcheck`)

Room scripting is *not* bytecode: every `WDATA\ROOMS\ROOMnnn.DLL` is a native x86 DLL whose only export
is `Constructor`. `QGRoomDll_Load` (sub_49EB50) builds the filename from the room number after applying
this alias table, `LoadLibraryA`s it, and `QGRoomDll_GetConstructor` (sub_49ED10) resolves `Constructor`:

| Room numbers | DLL |
|---|---|
| 581-589 / 591-599 / 601-609 / 611-619 / 621-629 | first number of each range |
| 260-269 | 260 |
| 800,801 / 805,806 | 790 / 795 |
| 681 / 691 | 680 / 690 |
| 701-705 | 700 |
| 765 / 766 / 767 | 760 / 761 / 762 |
| everything else | itself |

The engine's own room-name table (115 rooms, `src/qfg5_rooms.h`) resolves to an existing DLL for 109 rooms. The
six that do not (631-634 "Tinos/Naxos Interior 10/11", 706 "Combat Inland Far West", 707 "Combat Inland North")
have no DLL in the GOG data â€“ probably cut content. (The exe's own table also has a typo: two entries say 603.)

A room DLL imports only `KERNEL32`. `Constructor(Engine *)` stores the engine pointer in a global, allocates a
0xC8 byte room object from its own `GlobalAlloc` based heap and returns it; all game services are reached through
the engine object / its vtables. Each DLL is 60-110 KB. Re-implementing the game means re-implementing these
65 DLLs as C++ (one per room) on top of an engine API that still has to be recovered.

## Game flags â€“ **extracted**, index order assumed

`src/qfg5_flags.h` (generated by `tools/gen_tables.py`) has all 727 named boolean flags (`f...` story flags,
then 136 puzzle flags `pf...`) and the 3 integer variables (`vMonster1..3`), taken from the exe's debug name table at
`0x5573D8` (32 byte slots). The flag number is assumed to equal the slot index. The engine side is confirmed: flag *n* is bit `n & 31` of the dword at
`g_game + 0x90 + (n >> 5) * 4` (script step types 0x3D-0x3F, `QGHeroChar_UseSkill`); that the slot index is the same *n* is still an assumption.

## Saved games

`.SAV` files are plain text (see `IMPORTS\Paladin.sav`: ` palad1.sav \nPaladin\n 050 050 057 2 d 5 5 356 ...` â€“
hex numbers separated by spaces). Extensions the engine knows: `.SAV` `.CH5` (character) `.MP5` (multiplayer)
`.QG5`; `DATA\Autosave.QG5` is written by `QG_Autosave`. Not yet decoded.

## Message trees (QGM) â€“ **verified** (`src/qgm.cpp`, `qgmdump`, `tools/qgm.py`)

Type 5 resources of `CDN.SPK` (122 trees: rooms and conversations, ids = room numbers) and `HDN.SPK` (6 trees: 0, 101, 160, 162,
**199 = shared tree loaded by 51 of 65 rooms**, 997) and the loose `DATA\Qgm\*.QGM` files (160, 161, 163, 225, 250, 525, 997; same
format, presumably localised/override versions). All 128 resources + 7 files parse with no leftover bytes. Loader: `sub_4D5AD0`
(called from `QGMessageTree_ctor` via `sub_4D5A40`, "Bad message file." on failure); header comment in `src/qgm.h`.

```
u32 ' MGQ'  u32 version(3|4)  u32 count  u16 unknown  u16 treeId            (16 bytes; treeId = the resource id)
count * { u16 noun,verb,cond,seq  u16 mode  u16 subCount  u16 nameCount  u16 flags  u32 id  u32 textLen  u32 hasName
          [char name[13]]  char voiceNames[nameCount][13]  u8 text[textLen]  u32 trailer }
```

* The key `(noun, verb, cond, seq)` is what `QGMessageTree_GetValue/FindNode` and `QGGame_Say` look up; `GetValue` returns the node's text.
  Conventions seen: `verb 4, cond 1, seq 1` in the shared tree 199 is the **display name** of noun *n* (nouns = characters/items; e.g. `GetValue(0x1B, 4, 1, 1)` at room init).
  Room trees hold look/talk lines: `verb 1, cond 0` = description text of noun *n* (Room791 loads trees 791, 792, 199).
* `flags & 4`: text is obfuscated: per dword `x ^= 0x0F1ACC1D; x = ror(x, 15)`, trailing 1-3 bytes are bitwise inverted (version 3 files mask `flags &= 1`, so their text is plain).
  Text is Windows-1252, NUL-terminated inside `textLen`.
* `mode` (`+0xC` of the node): 0/1 sequential, 2 random choice among the `subCount` sub-messages (`QGMessageTree_NextIndex`).
* `treeId` (header offset 14) **equals the resource id** of the tree (HDN trees report 0, 101, 160, ...). It is stored at `QGMessageTree+0xC`
  and feeds `sub_4D6130(buf, noun, verb, cond, seq)`, which builds the voice file name
  `<prefix><treeId: 3 base-36 digits><noun: 2><verb: 2>.<cond: 2><seq: 1>` (base 36 = `0-9a-z`, lookup in `CDA.SPK` is case-insensitive).
  Prefix `s` selects the lip-sync/animation track (CDA type 9: 3750 of its 3894 names are produced by some tree node), prefix `a` the speech
  WAV (CDA type 10: 3745 of 3880 names). The 144/135 unmatched names are not derivable from the trees (probably retired lines).
  `qgm_voice_name()` / `tools/qgm.py` implement the builder.
* `voiceNames` (per node, upper case, `A`-prefixed) are variant names stored in the tree (e.g. `A04J0108.021`, `.031`: the `cond` digits and
  `seq` vary per sub-message); only about a third (1703 of 5279) exist in `CDA.SPK`, so the engine must tolerate missing voice files.
* What is recorded: mostly character dialogue. Of 2824 look lines (verb 1) 2 have a WAV and of 1382 act lines (verb 4) 13, so scenery
  descriptions are text only in the game; 941 of 3757 verb 8 lines have one.
* Message text is game content: `qgmdump --text` prints it but nothing here is committed.

## Lip-sync tracks (CDA.SPK type 9) â€“ **verified** (`tools/cda_sync.py`, all 3894 parse, no leftover bytes)

One track per speech line (`sâ€¦` name = the `aâ€¦` WAV with the first letter changed). All fields are u16 little endian:

```
0x008E                                   marker (every track)
{ time, viseme } * n                     viseme keyframes, time ascending, viseme 0..14
0xFFFF                                   terminator
'{{' (7B 7B)
{ char phoneme[2], u16 time } * n        same count n as the viseme list
'}}' (7D 7D)
```

* Phonemes are two ASCII characters in an ARPAbet-like set (54 distinct: `IY T  W  N  IH R  S  A0 AH L  AE D  EH M  AY UW DH K  ...`, `/H` breath, `? `
  marker, space padded); there is exactly one viseme per phoneme and the mapping is a fixed table (`IY`/`IH` 7, `T `/`N `/`D ` 10, `W ` 4,
  `R ` 3, `S ` 9, `AH` 6, `L ` 13, `AE`/`EH` 5, `M ` 2; `A0` is mostly 0 = mouth closed). So the engine drives the mouth from the viseme list.
* Time units: viseme times are about 1/240 s (last key <= WAV length for 3718 of 3847 tracks); phoneme times are about 4x coarser
  (ratio vis/phoneme 3.8-4.2, likely 1/60 s, but only 2725 fit the WAV length so the phoneme unit is not pinned down).

## SPK resource type names (corrected) – **verified**

The earlier table of "guessed" meanings is superseded. The engine looks resources up by a 3-letter name (table `0x555E68`, 12 bytes
per entry, lower case; `sub_45C230`), and the SPK type index is the position in that table:

| SPK type | Name | Content |
|---:|---|---|
| 1 | FTR | small per-room tables (unknown) |
| 2 | GRA | 2-D paletted graphics / sprites (QGGraphic), decoded below |
| 3 | IMG | room panorama (360 degree cylinder strip), decoded below |
| 4 | NOD | room node header `QFG5` (1192 bytes) incl. the room palette |
| 5 | QGM | message trees |
| 6 | RGD | region data (CDN 111 records) |
| 7 | ROM | 16 byte records |
| 8 | ZZZ | 16-bit per-room map (probably depth / z-buffer, 155 records) |
| 9 | SNC | lip-sync tracks, see "Lip-sync tracks" above (`src/lipsync.h`) |
| 10 | AUD | speech WAV |
| 11 | WAV | sound WAV |
| 12 | ANM | animations (`TRIM`/`VOX8`) |
| 13 | MDL | 3-D models |
| 14 | QGF | fonts (5 records), see "QGF fonts" below |
| 15 | STR | strings (30 records) |

(`ReadResource`, sub_4B68F0, takes a *different* enum, the order of the file-name prefix table at `0x55DAF0`:
MDL ANM ROM NOD IMG ZZZ GRA QGM FTR WAV RGD MOV QGF STR AUD SNC; it is mapped to the type via the name.)
Tools: `tools/spk.py` (Python reader), `tools/pe.py` (read exe bytes by virtual address).

## GRA graphics (type 2) – **verified** (`tools/gra.py`, QGGraphic sub_4623F0/4625F0/4628E0)

```
u32 mode        0 raw, 1 raw with depth, 2 RLE, 3 RLE with transparency (index 0xFF), 4 RLE over a saved background
u32 numFrames
u16 palette[256]            RGB555 (the engine converts to 565 when the display is 565)
u32 frameOff[numFrames]     at 0x208
frame: i32 x, y, w, h; u32 numSub; u32 a; u32 b; u32 subOff[numSub]   (subOff relative to the frame start)
```
Raw rows are `w` rounded up to 4. In mode 1 each pixel is two bytes, the palette index and its depth on the scale of the room's ZZZ map: these graphics are
pieces of scenery (a table, a door) that characters can stand behind. Room graphics are stored by columns, so a "row" is a column of the picture. RLE rows: `s8 n`; `n>0` run of `n` copies of the next byte; `n<0` `-n` literal bytes; `0` ends the row.
Decoded 100000 = the 640x480 UI frame, 100020 = 4 frames x 15 sub-frames of an 80x64 portrait.

## IMG panoramas (type 3) + NOD (type 4) – **verified** (`tools/img.py`)

Each room is a 360 degree pre-rendered cylinder. IMG: 0x40 byte header (first 16 bytes big-endian, rest a LE copy: `width@0x20`=400,
`height@0x24`=4000 or the room's circumference), then `height` RLE rows of `width` pixels (GRA mode 2 coding, `sub_432E80`), i.e. the
image is stored **transposed** (row = one column of the panorama). Colours come from the NOD palette: `NOD+0xA8`, 256 x RGBA8 -> RGB555
(`sub_49C550`). NOD starts with `QFG5` and big-endian fields; doubles at `+0x98/+0xA0` (angle range) are read by the panorama class.
All 4000 rows of room 2000 decode with no leftover bytes.

## NOD header layout (type 4) – **partly verified** (`sub_49C550`, panorama class ctor; all 155 parse)

1192 bytes: `'QFG5'`, big-endian `u32 size` (0x4A8, or 0xA8 in some), then a 0x50 byte block `B` (offsets 0x08..0x57) stored **big-endian**
and, byte-swapped to little endian, copied at `0x58..0xA7` (the engine reads the LE copy; a port should read the LE copy). Palette at `0xA8`.
Fields of the LE copy (offsets relative to 0x58):

| Off | Type | Meaning |
|---|---|---|
| 0x00 | u32 | room-set number (resource id / 10, e.g. 200 for 2000-2002) |
| 0x04 | u32 | node index inside the set; resource id = `set*10 + index` (`sub_49C550`: `[0x5C] + [0x58]*10`) |
| 0x08, 0x0C | u32 | flags (0..9, 0/2/3 / 0..1): unknown |
| 0x18 | u32 | 1 in most NODs (maybe "has depth map"); 0x14 is 1 for few |
| 0x20, 0x28, 0x30 | f64 | camera position x, y, z in world units (e.g. 2000: -25.33, 12.83, 6.07) |
| 0x38 | f64 | 200/160/225/...: unknown depth parameter |
| 0x40 | f64 | 66 for most (22..500): near depth |
| 0x48 | f64 | 100..1000: far depth (the panorama class stores `1/(far-near)`, `[esi+0x18]`) |

`NOD+0x60` (the little-endian copy at `+0x08`) is the number of room overlay sprites `sub_49C550` loads and draws with the view (see "Room overlay sprites").

IMG header (0x40 bytes): BE `u32 width=400, columns, firstColumn, circumference(4000)`, BE doubles at `0x10/0x18` (start/end angle, e.g. 3pi/2 and
-pi/2), then the LE copy (`width@0x20`, `columns@0x24`, ...). A room with fewer than 4000 columns covers only an arc of the
4000-column cylinder (2001: 1435 columns starting at column 3816).

## ZZZ depth maps (type 8) – **verified** (`tools/zzz.py`, sub_432F20)

One byte of depth per panorama pixel (bright = far; sky = 255-ish). Stream = `s8 n` (`n>0` run of `n` copies of the next byte, `n<0` `-n`
literals, `0` end) decoding to exactly `400 * columns` bytes (checked for 2000, 2001, 2002, 2100, 2400, 4200); element `k` belongs to
panorama pixel `x = k % columns`, `y = k / columns`. The engine writes each byte duplicated into a 16-bit surface (`v * 0x0101`), which it
then compares per pixel to the depth of 3-D objects to hide them behind scenery.

## C++ decoders – `src/gfx.h`, `src/gfx.cpp`, `gfxdump`

`gra_decode`, `nod_parse`, `img_decode`, `zzz_decode` (bounds checked, no exceptions) plus the `gfxdump` tool
(`gfxdump gra|pano|zzz|nod <CDN.SPK> <id> out.png`, writes PNG without zlib). Checked against the Python tools pixel for pixel
(panorama differs only by the RGB555 quantisation, max 7/255); all 155 panoramas + depth maps of CDN.SPK decode.

Findings from the sweep:
* RLE rows/columns may be **one pixel too long**: the engine writes rows linearly and the next row overwrites the extra pixel, so decoders must
  truncate instead of failing (seen in IMG rooms 2100, 3400, 3500, 5501).
* **Column-major GRA**: room overlay sprites (ids >= 200000 = `room*1000 + n`; frame `x,y` are positions on the panorama, e.g. 3548,149) store
  `w` runs of `h` pixels instead of `h` runs of `w` (same convention as IMG). Header `w`/`h` stay the visible size. The sub-frame table of such
  a sprite may start inside the previous sub-frame's stream (sub 0 = all transparent mask columns).
* Frames can be empty (`w == 0`, no sub-frames).

## MDL models (type 13, HDNW) – **verified** (`tools/mdl.py`; 242 `TRIM` models, 1837 parts, every part tiles exactly)

A model is a set of rigid **parts** (hero: 23 = feet, boots, legs, face variants, hands, sleeves, torso, pelvis...) with one shared
palette and textures attached to the first/root part. All little endian.

```
u32 'TRIM' (bytes "MIRT")   u32 hdrSize   u32 modelId   char name[16]
u32 numParts@0x1C   u32 @0x20 (1/2)   u32 @0x24 (id*100)   u32 @0x28
palette: 256 x 4 bytes at 0x2C  (byte 0 pad, bytes 1..3 = R,G,B)       // hero atlas renders correctly
u32 partOffset[numParts]  ending exactly at hdrSize

part (offsets relative to the part start):
  0x00 char name[24]
  0x18 f32 bboxMin[3]; f32 bboxSize[3]; f32 halfSize diag matrix[9]; f32 bboxCenter[3]      (no transform: parts are in one rest-pose space,
       a part's real placement comes from the ANM)
  0x60 u32 nVerts, nUVs, nFaces, offVerts, offUVs, offFaces, offNormals       (offVerts is 0x7C)
  offVerts    nVerts * f32[3]
  offUVs      nUVs   * f32[2]
  offFaces    nFaces * { u32 v[3]; u32 uv[3]; u32 material; f32 normal[3] }   (40 bytes, uv indexes are per face corner)
  offNormals  nVerts * i32[4]    per-vertex normal * 64 (fixed point) + pad
  then, in the root part only, a texture block:
     u32 K = 4 * numTextures;  numTextures-1 u32 offsets (from the block start) of textures 2..n
     per texture: f32 width, f32 height, u32 log2w, log2h, wmask, hmask (24 bytes) + width*height palette indexes
```
Older parts (`offVerts == 0x78`, 4 models in 652 "TWO_ARMS") have a 6-entry table and no normals section. Textures seen: 512x256 (hero atlas), 256x256,
128x512, 48x48 (non power of two: use the float size), up to 4 per part.
Models are static meshes in a common rest pose; faces are small triangles (hero 2293 faces, with 3 alternate `face2`/`uppertorso`/`pelvis`
parts that are probably expression / level-of-detail variants: only one of each name is drawn).
Not yet decoded: the `VOX8` models stored in type 13 (13 of them, header 0x4xx, e.g. ROACH), 3 `TRIM` models with a different header (660-662), the
meaning of header fields at 0x20-0x28.

A face's `material` is the number of its texture among the model's (a statue's stone parts name the second). The `int` at 0x10 of a part, inside
the space for its name, is the part's number, which is what the engine's calls to hide and show parts give ([classes.md](classes.md), "Props").

## ANM animations (type 12, HDNW) – **verified** (`tools/anm.py`; all 1365 resources, size = 0x24 + parts*frames*56)

```
u32 magic ('TRIM' 1159 files or 'VOX8' 206 files, same layout)   u32 hdrSize = 0x24   char name[16] ("THROW01", "DIE02", "BLOCK03")
u32 numParts@0x18   u32 numFrames@0x1C   u32 @0x20 (0x42 in all samples)
numFrames * numParts * record(56 bytes), frame major, record k drives model part k:
   u32 flags (1)   u32 aux (0)   f32 translation[3]   f32 matrix[9] (row major, includes the model scale 1.3)
   worldPoint = matrix * vertex + translation
```
Validated by applying `ANM 1000` frame 0 (`THROW01`, 24 frames) to model 10 (hero): the foot ends at z ~ 3 and the figure stands upright
(`tools/mdl_view.py` renders textures and wireframes). Resource ids: `1000+` are hero animations (23 parts), the ANM part count must match
the model's. Frame timing, looping and blending are engine side (not yet analysed); `x` at 0x20 may be a frame rate or duration.

## C++ model readers and the scene renderer – `src/model.*`, `scene`, `modelcheck`

* `mdl_parse` / `anm_parse` (`src/model.h`): bounds checked ports of `tools/mdl.py` / `tools/anm.py`. `modelcheck HDNW.SPK` parses everything:
  242 MDL (16 rejected: 13 `VOX8` + 3 odd headers), 1837 parts, 152641 faces, 310 textures, 1365 ANM, 29534 frames - identical to the Python tools.
  Untextured models (ROACH, `nuv == 0`) keep face uv index 0. File magics are the dwords `TRIM`/`VOX8`, i.e. the bytes `MIRT` / `8XOV`.
* **Texture mapping (verified visually): texel = `(u * w, v * h)` with v NOT flipped** (a flipped v samples the empty atlas background on
  sleeves, trousers and chest). Palette index = texture byte, colours from the model palette. One texture per model is enough for the hero (512x256 atlas on the root part).
* `scene HDNW.SPK CDN.SPK modelId animId frame roomId out.png [heroX heroY [yawDeg [headingDeg [zoom [unitsPerFoot]]]]]` poses every part with the ANM
  frame (`world = M*v + t`), draws the first part of each name (the alternate `face2`/`uppertorso`/`pelvis` parts are skipped), and rasterises
  perspective-correct textured, shaded triangles with a z-buffer into the 640x416 game view of the room, through the recovered panorama camera (below).
  Example: `scene ... 10 1000 0 2000 out.png` puts the hero 25 ft in front of the room 2000 camera, standing on the floor.
* Not done: occlusion with the ZZZ depth map, animation timing.

## Panorama camera – **derived from the engine, partly validated** (`src/pano.h`, `src/pano.cpp`)

The room view object is built by `sub_49C550` (panorama class ctor) -> `sub_41B770` (view state), `sub_41BEE0` (per screen column tables, 16.16 fixed point,
`acos`/`tan`) and `sub_41C160` (per-frame draw). The 3-D objects are drawn with the same pinhole camera, so one model describes both.

* IMG = cylinder, **636.62 columns (= px) per radian** for every room (`4000 / 2pi`), 400 rows, **horizon at row 200**. Absolute column `C` (file column + `firstColumn`)
  looks along world azimuth `C / 636.62 - pi/2` (`atan2(dy, dx)`; **screen right = increasing azimuth**, i.e. the world is mirrored vs. a right-handed top view). Verified with RGD entry points (see RGD). The IMG header doubles at +0x30/+0x38 (LE copy) are the azimuths of the first and last file column
  (checked: `a0 = 3pi/2 - firstColumn*2pi/4000` for 7 rooms with partial arcs). Column 1000 = azimuth 0 (+x).
* The game view is **640x416** (`g_app+0x120..0x12C` = 0,0,640,416; the bottom 64 pixels are UI), zoom `F = 1` (view object `+0x88`).
* Per screen column `x`: `xi = (x - vw/2)/(vw/2)`, `tan(theta) = xi / (A*F)`, `A = vh*K/vw`, `K = 4/(3 sin(pi/8)) = 3.4846` (`dbl_566568`, from the init functions at
  `.data:0x522030..` with `dbl_566578 = pi`), so `A = 2.265`, **half horizontal FOV = 23.8 degrees**. Panorama column = `heading_column + theta * 636.62`.
  Vertical: panorama row = `200 + eta * 200 * cos(theta) / F` with `eta = (y - vh/2)/(vh/2)`.
* Inverse (world point -> screen), as implemented by `PanoCamera::project`: `theta = atan2(dy, dx) - heading`, `depth = rho * cos(theta)`,
  `x = vw/2 + (vw/2) A F tan(theta)`, `y = vh/2 - (vh/2) (636.62 F / 200) * dz / depth` (focal lengths 725 px horizontal, 662 px vertical).
* Units: NOD camera position is in **feet** (z 6.07 = eye height of the 6.5 ft hero, whose model is in inches: ANM matrices include the 1.3 scale, 12 model units = 1 ft).
* Validated: (1) ZZZ bytes on flat ground grow linearly with the predicted distance `rho = 636.62 * camZ / (row - 200)` inside a room, e.g. rooms 2600 and 3000 give
  `Z / rho = 3.9-4.0` (~ 255/66, near = 66); (2) the hero model placed 25 ft away stands on the floor with a plausible size in rooms 2000, 2200 and 2600.
* Not verified: heading/handedness against room scripts (needs the RGD entry points and orientations), the exact ZZZ-byte-to-distance scale per room (the NOD doubles 0x38/0x40/0x48
  look related: `1 / (far - near)` is stored by the panorama class at `+0x18`), camera sway (`sub_41BAB0(4.0, 2.0, 0.0625)` sets a sine table), and zoom changes.

## RGD (CDN type 6) – header and entry points decoded (`src/rgd.h`, `src/rgd.cpp`, `rgddump`)

One file per room *set* (id 200 = panoramas 2000-2009; the panorama id is `set*10 + n`, the NOD records the same). All 111 files parse. Loader: `sub_485B70`; entry lookup `sub_48AFE0` ("... is greater than the number of entry points").
Header = 24 u32 (`hdr[i]` at byte `4*i`):

| word | meaning |
|---|---|
| 2 | region count; **region records** (72 bytes each) at `hdr[3]` |
| 6 | offset of the **entry-point table**: u32 count, then per entry 16 bytes at `off+8+16*i`: f64 orientation (radians), u32 position index, u32 region |
| 11 / 12 | count / offset of the **edge table**, 24 bytes each: f64 0.8, u32 vertex A, u32 vertex B (point indices), u32 offset of the neighbour record, u32 (0, 1, 2, 65537) |
| 13 / 14 | count / offset of the **point table**: 2 x f64 (x, y) world feet |
| 10 | 92 = start of the region polygon blob (up to `hdr[12]`) |
| 15 / 16 | count / offset of the **position table**: 3 x f64 |
| 8 | offset of a table `{u32 count; u32 0..count-1}` (identity list of regions, 202556) ends at the neighbour records (`hdr[8]+4+4*count` = first neighbour record) |
| 4 / 5 | offset of the **trigger table** (u32 count, u32 offset per record); 5 = the first record (see *Triggers* below) |
| 7, 17-22 | other tables not decoded (19-21: three 3600-byte tables) |

**Region record** (72 bytes): f64 A, f64 B (plane constants of the floor and the ceiling), f64 0.3 (step height), f64 0.8 (agent radius?), f64 0.342 (= sin 20 deg, max slope),
f64 ~0 (-3e-5), u32 **plane index** (into the position table: the unit plane normal `n`), u32 vertex count, u32 offset of its polygon in the blob, u32 own index, u32 flags, u32 flags (copy).
`flags` (record +0x40, the word the engine's `EnableRegion`/`DisableRegion`/`SetRegionFlag` slots modify): **bit 0 = enabled** (`Enable` sets it and clears 0x1000, `Disable` clears 0x1001, `SetRegionFlag` sets 0x1000);
bit 1 is tested by the nav code that walks the link list in the extra block (`sub_488500`, `sub_488B30`), bit 4 by `sub_48B450`. Values seen: 0x61 (990 regions in set 200), 0x64, 0x51, 0x66, 0x62.
Validated with the room-DLL traces: of 56 `EnableRegion(index)` calls the rooms make in `Init`, 39 hit regions whose bit 0 is clear in the RGD (e.g. rooms 210, 230, 240, 440, 450, 720: all of them), i.e. regions that start disabled
and are opened by scripts (doors, quest areas); index = position in the region table. The **polygon** is `u32 n; u32 edge[n]` (indices into the edge table);
vertex `i` of the polygon is the start vertex of edge `i`, and edge `i` leads to the **neighbour** record at its offset: `u32 count (1 or 0xFFFFFFFF for none); u32 region`
(adjacency graph for path finding). So regions are the walk mesh: 3-4 sided polygons in (x,y) with a floor height; the engine standing position is inside one region.
**Validated:** with `rgd_find_region` (point in polygon), all 69 entry points of set 200 lie inside their own region, and 2499 of 2628 entries over all 111 files (95 %; the rest sit on overlapping
levels or edges - region choice needs the z hint).

### Triggers, exits and room changes

The table at `hdr[4]` is `u32 n; u32 offset[n]`; each record is `u32 type, a, b, c, d, nv; u32 position[nv]` (indices into the position table), a polygon the walking
character crosses (`sub_492E70`, crossing test `sub_48F2A0`). Flat polygons lie on the floor, upright ones stand in doorways.

| type | meaning | fields |
|---|---|---|
| 0 | **exit** | destination room `a` (again in `d`), view `b` (panorama `a*10+b`), entry point `c` in the destination room's RGD. Room 900 has no files: the world map |
| 1 | **view switch** | view `b` of the same room. A pair of neighbouring polygons switches back and forth; each room has them for all of its views |
| 2 | **room script** | calls the room object's vtable +0x24 with (character, `c`/`d` = id) - doors, quest spots, scripted exits |

Two records have type -1 and are skipped. In all 111 files: 54 exits (35 to rooms, every one with an existing panorama and entry index; 19 to the world map), 86 view
switches, 178 script triggers.

Most doors and building entrances are not exit polygons: the room's code changes rooms. The engine method is **ChangeRoom**, vtable slot +0x38
`(const int dest[3] = {room, view, entry}, mode)`, which (like an exit trigger) sets the flag `g_app+0xC4`, mode `+0xCC` and the destination
`+0xD0..+0xD8`; the change happens at the next frame. The rooms rarely call it directly: they add **script step 0x41** with `QGScript_AppCall`
(script slot +0x15C: `time, delay, room, view, entry, mode`), which calls it when the hero has walked to the door.

`tools/room_exits.py` reads those calls out of all room DLLs (63 distinct exits from 38 rooms, `docs/room_exits.tsv`) and joins them with the
trace host probes (`docs/room_trigger_probe.tsv`, `docs/room_click_probe.tsv`) to learn which trigger spot or noun leads there (36 known; the
rest depend on story state, a carried item, or a chain of dialog choices). `roomwin` offers both.

Positions are world points in feet (the same coordinate system as the NOD camera); the first ones in room 200 are unit-length vectors (directions) rather than points.
**Camera validation:** projecting the 67 entry points of room 200 through the panorama camera and sweeping azimuth sign/offset, the ZZZ depth of the projected ground pixel divided by the
distance is tightest (IQR 8 %) for `azimuth = pi - atan2(dy, dx)`, i.e. column = `(atan2(dy,dx) + pi/2) * 636.62`: x-mirrored relative to the first guess, which `PanoCamera` now uses.
The same sweep for other room sets is less sharp (set/panorama pairing: a set holds several panoramas with different cameras - use the panorama's own NOD camera and that NOD's index).
`tools/rgd_overlay.py set pano out.png` draws the entry points onto a panorama.

`meshview CDN.SPK panoId out.png [maxFeet]` draws the walk mesh of a room over the full panorama strip (fill = flags: green enabled, orange starts disabled, blue linked; white outline, red = edge without neighbour, yellow crosses = entry points).
For room 2000 the regions hug the plaza floor, the bridge and the stair flights , confirming the camera model, the (x, y, floorZ) interpretation and the polygon decode
together; the streaks above the horizon are regions on elevated floors (stairs, balconies, rooftops) seen from the low camera.

### ANM frame time (new)
Header word `+0x20` of an ANM is the **duration of one frame in milliseconds**: 66 (978 files), 33 (326), 50 (53), 100 (6), 333 (1), 1000 (1) - i.e. 15 / 30 / 20 / 10 fps. (The earlier "0x42" note was this value.)
The animations are **in place**: the pelvis/root translation oscillates but has no net drift (hero WALK, 31 frames x 33 ms = 1.02 s). The engine moves the character along the nav path itself and scales the speed from the
animation (`sub_424170`: `vtbl[0xCC]() / [this+0x428] * [this+0x430]`, not yet decoded). `anm_ground_speed()` (src/model.cpp) estimates the ground speed from the boot parts while they touch the floor:
hero WALK ~7.1 ft/s (plausible); the run cycles give inconsistent numbers (3.9 / 14.0 ft/s) because of flight phases, so only walk cycles should be trusted. `animspeed HDNW.SPK model anim...` prints it.

### RGD regions are planes (corrected)
A region is a polygon in (x, y) lying on a **plane**: the normal is `positions[planeIndex]` (record word `+0x30`; the first entries of the position table are unit vectors, which is what they were), the floor is
`z = (A - nx*x - ny*y) / nz` and the ceiling `z = (B - nx*x - ny*y) / nz` with `A = floorZ`, `B = ceilZ` of the record. For flat regions `n = (0,0,1)` and `A` is the height; sloped regions (stairs, ramps) have the
height gap that earlier looked like inconsistent floors. **Verified:** for all 69 entry points of set 200 the plane height at the entry's (x, y) equals the entry's z to 1e-4 (`RgdRegion::floorAt`).
`Nav::findRegion` now ports the engine's FindRegion (`sub_4864F0`, nav vtbl +0x0C): regions are tried from the last to the first, regions with the temporary flag 0x1000 are skipped (and disabled ones when
`onlyEnabled`), the first polygon containing (x, y) whose floor is less than `maxStep` above z (and z below the ceiling) wins; otherwise the nearest region (boundary distance / height gap) and the snapped position are returned.
With it, 2584 of 2628 entry points resolve to their own region (was 2501) and 2301 are reachable from entry 0 with all regions enabled (was 2142).

## Renderer (`src/render.h/.cpp`, tools `scene`, `walkdemo`, `zcalib`)
`Renderer` composes a 640x416 game view: panorama background through `PanoCamera`, a per-pixel depth buffer built from the ZZZ map, and depth-tested textured models (`drawModel(model, anim, frame, feetPos, yaw)`).
* ZZZ byte -> distance: **hypothesis `rho = byte * NOD.unknown38 / 255` feet** (horizontal distance from the camera), converted to view-axis depth `rho * cos(theta)` per column. Evidence: in rooms 2000 and 2100 the hero is hidden correctly by a plant, a stair rail, a bench, a bridge parapet and reeds,
  and not clipped on open floor; `zcalib` (floor-row ratio of ZZZ byte to ground distance) is too noisy (rooms differ 0.8 - 3.0) to prove the scale per room, so `Renderer::setDepthScale` / `DEPTHSCALE=` in `scene` allow experiments.
  A model may sink 0.75 ft into the background so feet on the floor are not clipped.
* Panorama column lookup wraps modulo the circumference (a missing column showed as a dark seam at azimuth 0 otherwise).
* `walkdemo HDNW.SPK CDN.SPK panoId entryA entryB prefix [frames [animName]]` walks the hero along `Nav::findPath` at the walk animation's ground speed (7.06 ft/s, anim 1023 `WALK`, 31 frames at 33 ms) and writes PNG frames with the camera
  following the hero. Verified visually on room 2000 (entry 0 -> 7: past a bench, up the bridge).
* Not done yet: overlay sprites (GRA ids >= 200000, with the per-pixel depth question), shading via the engine's LUTs, shadows, more than one model, animation blending, the UI layer.

### Room overlay sprites (verified placement, `Renderer::setOverlay`, `overlaylist`)
* Id scheme: GRA ids `set*1000 + 100*panoIndex + k` (set 200: panoramas 2000-2002; `sub_49C550` builds `QGGraphic`s with id `k + 100*index` for k below the count in the NOD). `overlaylist CDN.SPK from to` lists them
  (`COMPARE=<panoId>`, `SEARCH=1`, `WIDE=1`, `CROP=out.png` compare an overlay with the panorama).
* **Placement: the header x is mirrored within the columns the panorama image has.** With `cols`, `firstColumn` and `circumference` from the IMG header, the patch starts at image column
  `cols - ((x - firstColumn) mod circumference) - w` (for a full circle that is `circumference - x - w`); y is the panorama row. Found by searching every column offset for the best colour match:
  16 patches of full and partial panoramas all fit this exactly, and the engine-loaded flags, fires, torches, rivers and waterfall then sit on their picture. Content is not mirrored.
  Column-major decode; mode 0 is raw and opaque, mode 3 has index 0xFF transparent. Each sprite has its own palette.
* The low ids (k = 0..5 of panorama 0: 200000-200002 have 8-9 sub-frames at 100-125 ms = **animated water / waterfall patches**, 200003-200005 single patches) are painted into the panorama; `Renderer` composites them into its background
  (so the ZZZ depth is unchanged) and `walkdemo` animates them by `sub = t / delay`.
* **The high ids are state variants created by room scripts** (verified visually, `OVERLAYS=200098,200099,200096 scene ...`): with the mirrored placement they are the same picture as the panorama in the places they cover, except for the changed object -
  200096/200098/200099 turn the open market stall of room 2000 into the **closed stall with drawn curtains** (25-47 % of their pixels equal the panorama, the rest is the changed stall).
* How the engine uses them (Room210/Room200 disassembly): the room calls `game->NewQGGraphic(id)` (QGGame slot +0x14, returns a QGGraphic) and keeps the object in a member; to show it, `viewer = [[g_app+0x54]+0xBC]+0x24` (the panorama view built by sub_49C550),
  `viewer->slot[+0x1C](graphic)` (sub_49EA80: add to the view's graphic list) and `graphic->slot[+0x14](1)` (sub_4628E0: draw the graphic; `Draw(1)`); cleanup calls `graphic->slot[0](1)` (destructor). The low ids (200000-200005 etc.) are created the same way
  (Room200 at 0x100026xx: `NewQGGraphic(0x30D40..0x30D42)`, and 200097-200099 only in one state branch, `edi == 0x136`). NOD+0x60 is the count of overlays the viewer itself instantiates at load (`id = k + 100 * index`).
  So the "script step" is not a QGScript step: it is a direct room-code call of two engine objects; a faithful port needs a `RoomHost` API with `newGraphic(id)`, `viewAddGraphic(g)` and `graphicDraw(g, on)` that the Renderer maps to `setOverlay`/`clearOverlays`.
* 389 sprites have several sub-frames; the headers count 46 of them (the ambient ones: `+0x14` of the frame header is the delay in ms). Others are made by room code or are state changes, and many may be
  unused (rooms 580-620 have matching water sprites that no DLL names, next to the scrolling `NewQGEffect` water). `roomwin` animates the 46 and the market water 200000-200002.
* Rippling water is a different thing: `NewQGEffect` slot +0x200 (next section). Its graphics are masks, not pictures.

### Rippling water (`src/water.*`, `tools/room_water.py`) - **traced** (ctor sub_440FA0, draw sub_441290)
* `NewQGEffect(maskId, angle, height, length, speed)` (slot +0x200: an int and four doubles). The mask is a room graphic (mode 0, one frame, column-major, placed like the overlays)
  whose bytes are the strength 0..255 of the movement; `(maskId / 100) % 10` picks the panorama view. 70 effects on 23 views (`docs/room_water.tsv`): height 2-5 pixels, length 16-40 pixels,
  0.2-1.5 waves per second; angle 0 (waves along x) except rooms 730/735 (pi/2).
* Each frame, for every mask pixel with strength c > 0: `s = (near[z] * c) >> 8`, `i = bits 16-23 of (t * speed * 2^24 - x * (2^24/length) cos a - y * (2^24/length) sin a)`,
  the background pixel is fetched from `(x + ((height * 65536 * wave[i] * cos a) * s >> 24), y + (... sin a ...))`, t in ms, wave = a 256 entry sine from the particle system.
  `near[z] = max(0, floor((1 - z * NOD.unknown38 / 128000) * 256))` with z the ZZZ byte: distant water moves less. The engine draws into a buffer and copies it back.
* The engine skips the effect at low detail (`g_config+0xD0 <= 0x21`). Effects created outside `Init()`, or after it stops in the trace host, are not in the table.

### Room-host graphics API (`Game::newGraphic/viewAddGraphic/graphicDraw/graphicSetSub/deleteGraphic`, `roomview.h`)
Mirrors what Room200/Room210 do with the engine: `NewQGGraphic(id)` -> handle, view `AddGraphic` (attached), `Draw(1)` (shown), destructor (`deleteGraphic`). `syncOverlays(game, GraphicCache, renderer)` maps every attached+shown graphic to
`Renderer::setOverlay(slot=handle-1, gra, sub)`, with sub = `(game clock - shown time) / frame delay` for animated ones. `roomdemo HDNW.SPK CDN.SPK 2000 out 58 200098 200099 200096` renders before / after / 500 ms later:
the open stall becomes the closed stall once the graphics are shown (verified visually, hero still depth-sorted in front).

### What shows the closed stall in Room200 (traced in the disassembly, `build/r200.dis`)
* Room200's init/update code (around 0x10001bac-0x10001cc0, and again for further groups) compares a double at `[game+0xF8]` with two constants in `.rdata`: **23400.0 and 64800.0 = 06:30 and 18:00 in seconds**,
  so `game+0xF8` is the **time of day in seconds**; combined with global flag bits (`[g+0xAC]` 0x1000000/0x2000000/0x4000000/0x8000000 = one per market stall, 0x800000 = a cut-scene/override bit) and the room member `[room+0x3C]` (the "closed" state), it decides whether the stall is closed. Outside opening hours the room enters the closed state.
* The routine at 0x100030A0 (called with a mode argument; 0 = apply) does the work for the closed state: it takes the view's region set (`[view+0xB8]`), marks the regions 0x32, 0x0E, 0x33, 0x34, 0x14, 0x42, 0x4F (the stall area) via `+0x2c = 1` (closes them for walking), then for each of the three graphics created at init
  (`[room+0x98] = 200098, [room+0x9C] = 200099, [room+0xAC] = 200097`) does `view->AddGraphic(g); g->slot+0xC(); g->Draw(1)` unless the member byte `[room+0x118]` is set, and sets `[room+0xDC] = 1`. The reverse path (opening the stall again, 0x100031E6) re-opens regions 0x50/0x51 and calls `g->slot+0x10` (hide) on all three, clearing `[room+0xDC]`.
* `edi = [esp+0x10]` seen in Init (0x136, 0x154, 0x140) is the **previous room number** (entry origin: rooms 310, 340, 320): only used to pick the entry point and which doors/NPCs to enable, not the stall.
* So in the port: `closedStall = (timeOfDay < 06:30 || timeOfDay >= 18:00)` (inverse direction of the compares not verified by running it) -> `newGraphic(200097/98/99)`, `viewAddGraphic`, `graphicDraw(true)` and close the nav regions above; reopening hides the graphics and clears the region bits. The graphic hide call (slot +0x10) is now `graphicDraw(h, false)` in the Game API.

### Room200Market (`src/room200.*`) and the game clock
`Game::timeOfDay()/setTimeOfDay()/timeScale` is the clock the room compares (seconds of day, default noon, advanced by `Game::update`; the original's game-seconds-per-real-second ratio is unknown, default 1).
`Room200Market::init/update` implements the traced behaviour: closed before 06:30 or from 18:00 -> graphics 200098/99/97 shown + regions 0x32,0x0E,0x33,0x34,0x14,0x42,0x4F closed; otherwise hidden and the regions reopened (plus 0x50/0x51).
`roomdemo` renders noon (open), 19:00 (closed), 06:00 (closed) and then runs the clock across 06:30 (open again); the state flips at the right moments. Only the 06:30/18:00 thresholds and the region lists are from the disassembly; the exact open/closed direction of the compares is inferred.

### Correction: the other Room200 flag-bit groups are NPC spawns, not stalls (traced 0x10001BAC-0x10002060)
There are four similar blocks, one per global flag bit in `[g_flags+0xAC]` (0x1000000, 0x2000000, 0x4000000, 0x8000000), each guarded by a room member (`[room+0x3C]`, `+0x40`, `+0x44`, `+0x48`) and by the override bit 0x800000.
Each runs only while its flag bit is **clear** and the time of day is inside the 06:30-18:00 window (`[game+0xF8]` vs 23400/64800) - or when the room is entered (`ebp` = init flag) - and then **spawns one NPC** once: `game->FindObject(n)` for object ids 0x0F, 0x10, 0x0E, 0x11
(with a per-NPC callback in the room DLL, 0x10005700 / 0x10005CD0 / ...), `game->slot+0xD4(id)` for characters 0x25, 0x26, 0x24, 0x27 (a QGCharacter at `[room+0x68/0x6C/..]`), a `NewQGFreeModel(0xF2, 0x17, ...)` prop for the second one, then sets the member (`+0x3C..+0x48 = 1`) so it is created only once.
So these bits are "this vendor/passer-by has been dealt with" flags, **not** stall flags: only the closed stall (graphics 200097-99, previous section) changes the picture. Characters 0x24-0x27 are the room's market NPCs; their models/dialogue are separate work (character spawns belong to the NPC layer, not to the overlay layer).
The earlier sentence "one per market stall" is wrong; the stall logic needs only the time window.

### NPC spawning: what the spawn call carries (Room200 trace, `roomtrace`)
`NewCharacterD4(objId, 0xD70306, slot, handler)` (QGGame slot +0xD4, `sub_47CEB0`): `objId` = the world object id (0x24-0x27 market NPCs, 0x46/0x47/0x68... further ones), arg 2 is a constant (0xD70306, the same for every room-spawned character - an engine
pointer/constant), **`slot` = the entry point index in the room's nav data** (0x03, 0x16, 0x04, 0x01 for 0x25/0x26/0x24/0x27: the NPC is placed at that RGD entry point via `g_navMgr`), `handler` = a function inside the room DLL (the NPC's script/event callback, e.g. 0x10005700) or 0.
The call then runs `sub_42E8A0` (QGCharacter construction) -> `sub_425AA0` (appearance setup) and adds the object to the scene (`sub_49F5E0`). The follow-up calls in the trace (`sub_42B540(tree, n)`, `sub_420930`, `sub_4207A0/sub_420730` ...) set the message-tree noun (dialogue identity) and flags.
**Not resolved: which model/animation an object id uses.** `sub_425AA0` reads an appearance object at `character+0x280` (built by `sub_438150`), and a byte table `byte_508470[id]` (ids 0x0A-0x72 -> small indexes; 0x24-0x27 map to 0, so it is not the model id). Finding where `+0x280` gets its model id (probably a per-object table or a character resource) is the next step before NPCs can be drawn.
Placement is already usable: `Nav` entry points (`rgd`) give the position for a spawn slot.

### Object id -> model: static attempt (negative result so far)
`sub_438150` maps a character's object id through `byte_509478[id]` to a **class record** (`off_556AA0[class]`, 64-bit doubles: speeds/physics limits such as 6.0, 1.0/1.25, 2.0; not a model id). Market NPCs 0x24, 0x25, 0x26, 0x27 are classes 4, 5, 6, 7 (0x2A-0x2D share class 9; 0x46-0x49 share class 40).
`byte_508470[id]` (used for `character+0x278 == 3`) is a different small table (0x24-0x27 -> 0). Neither holds the model or animation ids. HDNW has 242 MDL and 1365 ANM resources (models 10, 20, 21, 25, 26, 30-52...), so the model for object 0x24-0x27 must come from a table or an
animation-set loader not yet found (candidates: the code after `sub_4225F0` setting `character+0x278/+0x27C/+0x280`, or a resource-name lookup). Running the original spawn needs a fake QGGame/worldMgr/navMgr in `navtrace`; not done.

### Static trace of the character appearance path (result: animation state, not model ids)
* `sub_4225F0` (called from `QGCharacter_ExecuteCommand` and `sub_42A950`) is the **animation-state transition**: command value -> `byte_5083F0[cmd]` (or `dbl_508310` bytes) -> new state stored in `character+0x278/+0x27C/+0x280`. So `+0x280` is a state index, not an appearance object (this corrects the previous paragraph).
* `character+0x270` is a 0xE0-byte animation controller (`sub_4380C0`, vtable 0x509590) created by `sub_420550`; `sub_438150` binds the class record (`off_556AA0[class]`, speeds) and `dword_556C10[class]` (per-class state tables: small integers such as 1, 0x14, 0x15, -1, -4 = per-state animation slots).
* `byte_508470[id]` is the **monster number** table (`sub_41E100` prints "Invalid monster number" for ids > 0x6E or entries of 0); it is for monsters (ids 0x0A-0x72), not the market NPCs.
* None of these tables contain MDL/ANM resource ids, so the model/animation selection happens through a path not found statically (resource lookups go through the QGFileInfo per-type tables; the controller methods at vtable 0x509590 are the remaining candidates).
  The cheapest next evidence is dynamic: run the spawn in a harness and log the resource ids requested.

### How 3-D models are requested (static trace; the choke point for a future harness hook)
* The only code that reads MDL/ANM resources is `sub_41F200` (type 0 for tag `'MODL'` = 0x4D4F444C, type 1 for `'MINA'` = 0x414E494D), registered as a callback with the 3-D library object `g_sys_569618` in `QGApp_Run`. Everything else asks the library for `'MODL'` + id:
  `sub_4DEA80(id)` -> `sub_4DEE00` -> `sub_4DF660` (the 0x78-byte model-instance constructor). Callers of `sub_4DF660`: `sub_4148A0`/`sub_4551C0`/`sub_455870/940/A90` (UI: character sheet model viewer, `sub_4551C0(10, rect)` = hero model 10),
  `sub_480270` (**table lookup**, below) and `sub_4822C0(id)` (callers: spell/effect objects `sub_4833F0` with literal ids such as 0x0E; UI viewers with 0x320/0x2B6/0x2B7/0x2B9; `sub_4D7720/4D7500/4D7890` = QGFreeModel bodies).
* `sub_480270(key)` scans a **8-entry table at 0x55D070** (0x50-byte entries, key then model number): keys 10, 11 -> model 10 (hero, two variants), 20 -> 20, 25 -> 25, 115, 126, 127, 128 -> the same numbers (monster/boss models); an unknown key does nothing. It is reached through the vtable command handler `sub_47FDB0` (commands 1-3 of the 3-D object).
* Result: object ids 0x24-0x27 are **not** keys of that table, and no static caller computes a model id from an object id. The market NPC bodies must therefore be bound by a command sent to the character's 3-D object (`sub_47FDB0` vtable 0x50DA28) from code I have not located, or by data in the room callbacks (0x10005700 ...).
* Next evidence has to be dynamic (log `sub_4DEA80`'s id during a spawn) or come from the room DLL callback code; the harness needs a fake world manager first.

### RESOLVED: object id -> model and animations (convention found by matching part counts, confirmed visually)
**Model number = object id, and its animations are `id*100 .. id*100+99`** (the same convention as the hero: model 10, anims 1000-1099, 23 parts; model 25, anims 2500-2599, 19 parts). Evidence: `animlist HDNW.SPK <parts>` shows each model's animation block has exactly the model's part count
(model 36: 16 parts, anims 3600 WELCOME / 3601 SCRATCH; 37: 19 parts, ENDJUG1 / FOLD1 / JUGGLE4; 38: 18 parts, PLAY / END_SONG / FIDGET / ALARM / THANKS / PLAYTHNX; 39: 17 parts, CLAWS1 / DRINK1 / NOSERUB1 / WAG1 / WAG2).
Rendering them at the spawn entry points of Room200 (`npcdemo HDNW.SPK CDN.SPK 2000 out`; entry points 4, 3, 0x16, 1 with the entry orientation as yaw): object 0x24 = a robed vendor standing behind the stall counter, 0x26 = the musician sitting on the bench with his instrument; 0x25 is the juggler, 0x27 the animal (claws / drink / wag = a dog).
So `NewCharacterD4(0x24..0x27, ..., slot, handler)` needs no model table; the model and animation block follow from the object id. (The 8-entry table at 0x55D070 is only for the player-character variants and monsters.)
`animlist HDNW.SPK [parts]` lists every animation with its name, part count and frame count.

### Actors wired in (`Game::spawnActor/setActorPresent/playActorAnim/deleteActor`, `ActorCache`, `drawActors`)
`Room200Market::init` spawns the four market NPCs (objects 0x24-0x27 at entry slots 4, 3, 0x16, 1) and `apply` makes them present only inside opening hours (06:30-18:00), together with the open/closed stall graphics and regions.
`drawActors(game, ActorCache, renderer)` draws every present actor: model = object id, animation `objId*100` (first of its block; looping on the game clock), position and yaw from the nav entry point. `roomdemo` shows noon (vendor behind the open stall) vs 19:00 (curtains drawn, vendor gone).
Not done: the four global flag bits that dismiss each NPC permanently (`Room200Market::dismiss` stands in), per-NPC behaviour (the room callbacks 0x10005700 etc. handle dialogue events), choosing idle animations other than the first of each block, moving NPCs.

### First-visit casts (`tools/room_cast.py`, `docs/room_cast.tsv`, `src/roomcast.*`)
Running every room's `Init(0)` in the trace host with all story flags zero and the clock at noon gives 133 characters in 30 rooms:
`NewCharacterD4` (slot +0xD4, `NewCharacter` +0xDC) with the character id and an entry point, usually right after `GetValue(noun, 4, 1, 1)`
of tree 199 for the name. Seven rooms stop early in `Init()`, so later characters are missing there, and characters that a room brings in
by a script (a first-visit cutscene, as in room 220) are not listed. `roomwin` draws each in the sequence the room's setup leaves it in: `PostCmd1B`
(state, block) if the room posts one, else state 0 with the posture (net message 6) as block; net message 7 starts the fidget timer, and `+0x0C` on a character
moves it to another entry point. Objects with no class hold the first frame of animation `id * 100`. A sequence that plays once (speed 1, no loop entry)
stops at its last frame; whatever the room does after that is not run. The idle list rooms fill through character slot `+0x58` is not decoded.

### The Room200 flag bits (g_game+0xAC) mapped - they are "killed" bits
* `g_game+0xAC` is a session flag word (QGGame; other words at +0x90/+0x94 = the story flag bitfield set by scripts `SetFlag`, +0xA4, +0xB0, +0xC0, +0xC4). The rooms set these bits with plain `or` through the game pointer; the engine itself only clears 0x4 on a mode cleanup and sets 0x800000 on character command 0x45 (`sub_42D0E0`).
* **Setter = the NPC death handler.** Room200's shared NPC callback `0x10006D50` (the `handlerFn` of `NewCharacterD4`, stored at `character+0x324`) sends the NPC command `0x1A` (die) and then **Says the kill line** with verb 8 (kill): `Say(tree, noun, 8, cond, 0, 0, 0, -1, 0)`.
  Looking the keys up in the QGM trees (`qgmdump CDN.SPK --text`): 0x26 (`[room+0x6C]`, bit 0x2000000) `201/25/8/95` "You utterly destroy the poor, innocent musician."; 0x25 (`[room+0x68]`, 0x1000000) `201/1/8/95` "Your spell has extremely gruesome results.";
  0x27 (`[room+0x64]`, 0x8000000) `203/1/8/87` "You disintegrate this doggy."; 0x24 (`[room+0x130]`, 0x4000000) `Say(202, 8, 8, 84)` (the tree has `202/13/8/84` "You completely obliterate this kind Katta." - the vendor is a Katta (a cat person));
  any other character (`tree 200`, `6/8/6`): "You quickly murder this poor person." The trees are the room's `NewMessageTree` results: 0xC9=201 (musician/juggler), 0xCA=202 (vendor), 0xCB=203 (dog), 0xC8=200 (generic). The handler's return value 1 = handled.
* **Reader:** the Init/update blocks skip an NPC when its bit (or 0x800000) is set, so a killed market NPC never comes back for the rest of the session; the rooms never clear the bits.
  (The +0xB0 word gets 0x4000000/0x8000000 for events 0x0F / 0x44 in a second handler - not mapped.)
* Port: `Game::sessionFlagsAC/setSessionFlagsAC`, `Room200Market::killed(game, index)` (sets the bit, hides the actor; the death animation and the Say are not played yet), `Room200Market::killLine(index)` (the Say key), and the spawn condition `!closed && !(flags & (killed bit | 0x800000))`.
  `roomdemo` checks it: after killed(0x24) the vendor is not respawned at the next opening. (Earlier text called these "met" bits; that was a misreading before the Say keys were looked up.)

### Room Say API (`Game::say(tree, noun, verb, cond, onDone)`)
Room code's `QGGame_Say` (slot +0x134) is now available to ported rooms: it looks up the QGM key `noun/verb/cond/1` in a tree registered with `Game::addTree`, appends a `DialogLine` (text + voice file name such as `a05l0p08.2n1`, duration = `msPerChar * length + 500` ms)
and calls the optional `onDone` when the time is up (script Say steps and room Say share `Game::queueLine`; a missing key returns false and calls nothing, like the engine's "missing line" report).
`Room200Market::killed` uses it for the kill lines: the musician says `201/25/8/95` "You utterly destroy the poor, innocent musician." (voice `a05l0p08.2n1`) and the vendor `202/13/8/84` "You completely obliterate this kind Katta." (voice `a05m0d08.2c1`; the original handler asks for noun 8, which has no such key - port falls back to noun 13).

### Voices (CDA.SPK type 10, `VoiceBank`, `wavDurationMs`)
* CDA.SPK holds 3880 type-10 resources named exactly like the QGM voice file names (`a05k050g.001`, `a05l0108.0n1`, ...). Each is a **RIFF WAVE, MS-ADPCM** (format tag 2, mono, 22050 Hz, block align 0x200, `fact` chunk = sample count),
  e.g. `a05l0108.0n1` = 103634 samples = 4699 ms. Duration = `fact` samples / rate (fallback: data bytes / average byte rate).
* Only 3745 of the 13161 QGM lines have a recording; the rest (narrator lines such as the kill lines `a05l0p08.2n1`, `a05m0d08.2c1`) are text-only. `Game::voiceDurationMs` (set with `attachVoices(game, bank)`) gives the recorded duration + 300 ms for a spoken line (`DialogLine::hasVoice`);
  lines without a recording keep the `msPerChar` estimate. Example: the guard line `200/5/16/0` "Ohee, efhareesto. I cannot accept gifts while I am on duty." is voiced and lasts 4058 ms.
* `VoiceBank::read` returns the raw WAVE bytes (MS-ADPCM; decoding to PCM, which ScummVM's `Audio::makeADPCMStream(..., kADPCMMS)` already does, is not needed for timing).

### Character command 0x1A (die): the body bursts into its model parts
Path: the room callback (`Room200 0x10006D50`) builds `{0x1A, 0, 0, 0}` and calls the character's vtable slot +0x70 = `QGCharacter::ExecuteCommand` (0x422840). Codes < 0x100 first go through `sub_4225F0` (priority table `byte_5083F0`: 0x1A has priority **0x64**, the highest, so nothing interrupts a death; 0x19 is 0x63), then the virtual handler +0x44 (`sub_423C60`), which forwards the command to the animation controller at `character+0x270` (vtable `off_509590`, slot +0x14 = `sub_439BC0`, the controller's `Execute`). `sub_422FC0` (command finished) runs afterwards.
`sub_439BC0` case 26 (0x43A599), in order:
* the controller state (`+0x7C`) becomes **0x8000** (dead). From then on every later command is refused (the top of `sub_439BC0`), and the character's per-frame tick `sub_422480` deletes the character (virtual +0x2C with 1) once the controller's counter `+0x78` is 0.
* **effect 0xC8** is created at the body (`g_sys_5687A0` slot +0/+4; for object classes 0x53..0x55 the variant with the colour (0.1, 0.4, 1.0) - blue blood; everything else is red).
* **sound 0xEBBF** (60351, a `QGSound`) is played at the character's position at volume/pitch 1.5; the character's current sound (`+0x20`) is stopped first (or faded when `+0x70 < 0`).
* for every set bit of the model's part mask (`[controller+0x8C]+0x6C`, bits 31..0 = model parts) `sub_4386A0(part)` creates a **fragment object** (`sub_4B5710`, vtable `0x50EFD8`, 0x108 bytes) registered with the room (`sub_49F5E0`): a copy of the character that shows only that one model part (`sub_4B5920`: hide all parts, show part `+0xFC`).
Fragment set-up (`sub_4B5710`, "r(n)" = the engine's `rand(n)`, `g_app` slot +0xC): position = the character's, with height `z + 3.0 + 0.004 * r(255)`; heading = a random circle step, speed `0.015 - 0.0001 * r(63)` feet/ms; upward speed `0.02 - 0.00015 * r(127)` feet/ms; initial tumble `r(255)` circle steps; lifetime `5000 + r(2048)` ms; constants +0xE8 = 0.8, +0xF0 = 1, +0x90 = 0.01.
Fragment tick (`sub_4B5A30`): lifetime -= frame ms, removed when it runs out, or when `|vz| < 0.005` and the nav floor is within 0.05 feet; tumble advances by `0.02 * dt` (units of the 3-D library angle, assumed radians); physics step `sub_4B0B80` adds the nav region's gravity times dt to the vertical speed in the air (`navMgr+0x54 -> region*0x48 + 0x28`; see below), and once the fragment touches the floor it only slides along the floor plane with friction until it stops - no bounce (the 0.8 at fragment +0xE8 is never read); a trail of particles is emitted at the fragment (`g_sys_5687A0` +0x4C, or +0x50 with the green pair).
Port: `Game::killActor(handle)` (effect/sound reported through `effectHook(0xC8)`, `soundHook(0xEBBF)`, one `GameFragment` per model part from `partCount`), `Game::stepFragments` (region gravity, removed on landing), `drawFragments` + `Renderer::drawModel(..., onlyPart, tumble)` (the part tumbles about its own centroid; the pose is frozen at the moment of death). `Room200Market::killed` now calls it. `roomdemo ... 270` writes `*_kill0..3.png` (the musician, model 38 = 18 parts, bursting).
Not done: the particle trail and effect 0xC8 visuals, the death sound playback (only a hook), fragment-vs-wall collision, and the immediate pop of 3 feet is applied to the whole body at the moment of death exactly as the code does (visible at t=0 in the demo).

**Gravity found:** the nav manager's region array has the same 72-byte layout as the RGD region records, and the double at record **+0x28** (skipped by the first RGD decoder) is the region's gravity: **-3.2152e-05 feet/ms^2 (-32.15 ft/s^2)** in 33964 of 36385 regions over all RGDs, **0** in 2417 regions (rgds 420, 440, 450, 460, 790, 791, 795: weightless areas) and -1e-7 in four (690, 691). `RgdRegion::gravity`, `Nav::gravity(region)`. With it the demo fragments land after about 1.3 s and vanish.

### The effects particle system (`g_sys_5687A0`, built by `sub_49FCF0`): effect 0xC8 and the fragment trail
The object (0x1810 bytes, 37 virtual emitters `off_50E600`) owns a pool of **0x400 particles of 0x108 bytes** (`[+8]`, allocator `sub_49FE60(type)` returns 0 when the pool is full - emitters then just stop) and two 256-entry tables at +0x10 (sin) and +0x810 (cos), angle step `dbl_566580` = 2pi/256. Particle fields used here: `+0` active, `+4` type (0 = one pixel, 1 = line, 2 = round blob, 3/4 = ellipses), `+5` motion mode, `+6` fade mode (0 = constant), `+8` lifetime ms, `+0xC` start delay (-1 = running), `+0x10/0x18/0x20` colour R,G,B (doubles 0..1), `+0x28` position, `+0x40` velocity, `+0x58` acceleration, `+0xB0` alpha (1.0), `+0xB8` size (feet, 1.0), `+0xF0` depth, `+0xF8..0x104` screen box.
* Update (`sub_49FED0`, per frame, dt = `g_app+0x114` ms / `+0x118` as double): `life -= dt`; `vel += acc * dt`; `pos += vel * dt`; the screen box comes from the projected point (type 0: 1 pixel; type 2: radius `size * focal / depth`). Drawing (`sub_4A08A0`) writes the colour times alpha into the 16-bit frame buffer after a z-buffer test against the scene's depth (type 0 = one pixel, type 2 = depth-tested disc).
* **Burst** (slot +0 `sub_4A2360(pos, count)`; slot +4 `sub_4A26E0(pos, rgb, count)` is the same with a colour): `count/2` rounds of three particles at `pos`: two pixels (type 0) in the colour (default **0.8, 0, 0** = red) and one blob (type 2, colour 0.3 = 0.375 of it in the default; the coloured variant's blob factor is assumed) of radius `0.08 + 0.0005 * r(255)` feet. Each: direction `r(255)` steps of the 256-step circle, horizontal speed `r(255) * 4e-5` ft/ms, vertical speed `(r(511) - 256) * 4e-5`, acceleration `(0, 0, -2e-5)` ft/ms^2, lifetime `500 + r(255)` ms. Death calls it with count 0xC8 = 200 (so 300 pixels + 100 blobs); the centre is the body centre (original: height/2 of the model; the port uses +3 ft).
* **Trail** (slot +0x4C `sub_4A75A0(pos, &vel, dt/2)`, slot +0x50 `sub_4A7970` with a colour): called by every flying fragment every frame; `(dt/2)/2` rounds of two particles (pixel colour 0.8,0,0; blob 0.3,0,0, radius `0.08 + 0.0005 * r(255)`), at `pos - vel * r(31) * dt * 0.03` plus a jitter of `(r(31) - 15) * 0.01` ft per axis, velocity `(0, 0, -0.001)` ft/ms, no acceleration, lifetime `160 + r(511)` ms.
Port: `Game::spawnBurst/spawnTrail/stepParticles` (pool 1024), `Renderer::drawParticle`, `drawParticles`; `roomdemo` shows the red spray and trails (`*_kill*.png`). Not done: types 1/3/4 and the 30 other emitters, the fade/motion modes (+5/+6), and the 5/6-bit colour quantisation of the original's 16-bit frame buffer.


### Audio decoding (`src/audio.cpp`, `wavdump`)
Sound resources are RIFF WAVE files. The effects of HDN.SPK (type 11, 1132 files; e.g. the death sound 0xEBBF = id 60351, 22050 Hz mono 16-bit PCM, 4250 ms) are mostly plain PCM (format 1), a minority (and all voices, CDA.SPK type 10, 3880 files) are **Microsoft ADPCM** (format 2): mono 22050 Hz, 4 bits, block 512 bytes = 1012 samples, `cbSize` 32 with 7 coefficient pairs {256,0}{512,-256}{0,0}{192,64}{240,0}{460,-208}{392,-232} in the fmt chunk, plus a `fact` chunk with the sample count; two files are stereo.
`wavDecode` handles PCM 8/16 bit and MS-ADPCM (mono/stereo): per block a predictor index, delta, and the two previous samples (older first, which are the first two output samples); nibbles are high first (stereo: high = left, low = right); the step adapts by the usual table {230,230,230,230,307,409,512,614,768,614,512,409,307,230,230,230}/256 with a floor of 16. All 3880 voices and 1132 effects decode without error; the length equals the `fact` count for 2589 of 3880 voices, and is exactly one sample short for the other 1291 (the final partial block) - harmless; the output is truncated if the file ever holds more than `fact`. Decoded speech is speech-like (high/low-frequency energy ratio about 0.3, clean silences), e.g. `a05k050g.001` 3758 ms peak 27769.
`wavdump SPK type id|name out.wav` writes the decoded audio; `VoiceBank::decode(name, &PcmAudio)`. Playing it is left to the host (ScummVM: `Audio::makeRawStream` for the PCM; its own MS-ADPCM decoder `Audio::makeADPCMStream(..., kADPCMMS, ...)` can read the raw file).


### NPC idle animations (class tables and the idle timer)
Objects map to a class (`byte_509478[objId]`: 0x24..0x27 = 4..7); `off_556AA0[class]` is the class record and `dword_556C10[class]` the animation table: one chain pointer per controller state (0..24, null = none, terminator 0xFFFFFFFC). A chain is a list of blocks `{next, entryCount, anim, speed, startFrame, entries...}`; `anim` is the model-local animation index (= animation id - objId*100, e.g. 3701 -> 1), speed 1 forward / -1 backward / 0 hold, then entries `{frame, opcode, args}` (opcodes 0x3E8..0x403, e.g. 0x3E8 stop, 0x3E9 negate speed, 0x3F6 set value, 0x3FF play sound ids, 0x403 three args - interpreted by `sub_4395C0`, only partly decoded). `sub_43A9A0(state, block)` starts `block` of the state's chain (`sub_43AA20` walks `block` links).
Rest pose = state 0 (held at its start frame): vendor WELCOME f0, juggler FOLD1 f20, musician END_SONG f27 (second block loops it), dog CLAWS1 f0 / DRINK1. The vendor, musician and dog have no idle timer at all: they only hold the rest pose. The idle timer is in the character tick (`sub_421210`): when `[char+0x288]` counts up through 0 it posts command 6 (state 0x17 'active', block = rand(class record +0x94)) and sets the timer to `jitter([+0x294])`; when that counts down to 0 it posts command 7 (state 0x18 'end') and sets `-jitter([+0x298])`. Net message 7 (`sub_420930`) sets +0x298 (wait) and +0x294 (active); Room200 sends it only for the juggler: wait 0x80001388 = 5000 ms +-50%, active 0x66001770 = 6000 ms +-40% (`Time_ApplyJitter`: base = v & 0xFFFFFF, +-(v>>24)*base/256 scaled by rand(255)/256, sign from the low bit of a second rand). Juggler states: 0x17 = FOLD1 backward from frame 20 (with 0x403/0x3F6/0x3F0 entries), 0x18 = ENDJUG1 forward (stop at frame 20).
Port: `Game::setActorClass`, `setActorRest` (starts state 0 of the class sequences) and `setActorIdleCycle` + `stepIdle` (commands 6/7 start states 0x17/0x18) driven by `Game::stepSeq`. The musician and dog reaction sounds (0xEBBC/0xEBBD, 0xEAA1/0xEAA2) are in states 25 / 24, which only the dialogue commands start - not wired yet.

#### Sequence entry opcodes (`sub_4395C0`, switch on opcode - 0x3E8; entry = `{frame, opcode, args}`)
An entry fires when the playhead reaches its `frame` (forward: playhead >= frame, backward: <=; entries already passed are skipped, entries are consumed in list order and the list restarts with the block); `frame` values above the animation length are clamped to it. After the last entry the pointer wraps to the block's first entry.
| opcode | args | effect |
|---|---|---|
| 0x3E8 | - | stop: speed = 0 (the last frame stays) |
| 0x3E9 | - | reverse: speed = -speed |
| 0x3EA | - | character `+0x70` (region) = -1 |
| 0x3EB | - | character virtual `+0xDC` () |
| 0x3EC / 0x3ED | - | character virtual `+0xF0(0)` / `(1)` |
| 0x3EE | - | idle timer `+0x288` = 0 (fidget due now) |
| 0x3EF | - | idle timer = -jitter(`+0x298`) (restart the wait) |
| 0x3F0 | frame | jump the playhead to `frame` (clamped to length-1) |
| 0x3F1 | block | restart the chain at block `block` (`sub_43AA20`) |
| 0x3F2 | state | set the controller state (virtual `+4`) |
| 0x3F3 / 0x3F4 | n | model virtual `+0x28(n, 0)` / `(n, 1)` (model sub-state, e.g. dog 0x3F4 8) |
| 0x3F5 | - | not defined: fatal 'Undefined Special Frame Command' |
| 0x3F6 | ms | model frame delay (`model+0xC` sub-object `+0x20`) = ms (0x3C = 60) |
| 0x3F7 / 0x3F8 / 0x3FA | n | walk speeds `+0xA0` / `+0xA8` / `+0xC0` = n * 0.0001 (0 = default 0.0); 0x3F9 sets character `+0x88` likewise |
| 0x3FB..0x3FD | n | subtract n * dbl_509570 from the character's `+0x30` / `+0x38` / `+0x40` (x / y / z offset) |
| 0x3FE | n | call the controller callback `[+0x10](character, n)` (the room DLL's handler) |
| 0x3FF | count, ids... | play a sound: one of `ids[rand(count)]` at the character (`QGSound`) |
| 0x400 | state, block | switch to the table entry `state` (block -1 = current block) |
| 0x401 | cmd, arg | execute character command `{cmd, arg, 0, 0}` (virtual `+0x14`) |
| 0x402 | 0 / 1 | 0: set `+0x88` from the region gravity (`sqrt(dbl_509580 * gravity * height)`, height = arg*0.1 or the character's `+0x20`); 1: copy the class record's `+0x20/+0x24` to `+0xA0/+0xA4` (reading of the float code, unchecked) |
| 0x403 | anim, speed, start | switch to the next block in the chain playing `anim` at `speed` from frame `start` (-1 = keep the playhead) |
The playhead (`sub_438720`): `[+0x70]` is `frame << 16 | ms elapsed in the frame`, `[+0x78]` the speed. Each tick `dt * [+0x98]` (time scale) is consumed in steps of `frameDelay - elapsed` (frameDelay = the model animation's ms per frame, changed by 0x3F6): every step moves the frame by the speed, then calls the entry interpreter with the new frame (it can rewrite it); afterwards a frame >= length becomes length-1 with speed 0, a frame < 0 becomes 0 with speed 0 (so -1 is reached, and an entry at frame -1 fires, at the end of a backward animation). Entry list rules (`sub_4395C0`): the next entry fires when its frame equals the playhead; if it is ahead of the playhead in the direction of travel the interpreter waits, if it was passed it is skipped; after an entry the index advances and wraps to the restart point, and the loop ends when it comes back to the index it started from. 0x403 does not switch blocks: it plays another animation while the same entry list continues, and moves the restart point to just after itself (past the last entry the list stops). So an entry list is a timeline across several animations.
Juggler (decoded this way): state 0x17 = FOLD1 backward from frame 20 (unfold, 66 ms/frame), at its end ENDJUG1 backward from frame 15, at frame 10 JUGGLE4 forward from 0 at 60 ms/frame, jumping back to 0 at frame 11 (a 12-frame juggling loop) until command 7; state 0x18 = ENDJUG1 forward 0..15, then FOLD1 forward from 0, stop at frame 20 (rest). Vendor state 0x17 = SCRATCH forward, reversed at frame 21. Implemented in `src/npcseq.cpp` (tables in `npcseq_data.inc`, generated by `tools/npc_seq.py` for all 68 classes of `byte_509478`; a block is `{next, hasEntries, anim, speed, start, entries...}` with the two first words filled in at run time, the list of a state ends with -4, as does a class table; opcodes 0x3E8/0x3E9/0x3EE/0x3EF/0x3F0/0x3F1/0x3F6/0x3FF/0x403 are executed, the model/character hook opcodes are ignored).

#### PostCmd1B (script step type 0x00) starts a sequence
`QGScript` slot +0x40 = `QGScript_PostCmd1B(timeCode, delay, target, state, block)` adds an atom of type 0 with p48 = target character, p50 = controller state, p58 = block (-1 = current); the character command 0x1B passes `state | block << 16` (case 27 of `sub_439BC0` splits it) to `sub_43A9A0`. The atom stays pending until the sequence stops (speed 0). Room200's musician callback (0x10005CD0) uses state 25: block 0 start playing with sound 0xEBBC/0xEBBD, 1 stop playing (END_SONG forward), 2 PLAY loop, 3 start playing without sound (END_SONG backward, then PLAY loops), 4 ALARM with sound 0xECDC (slows to 150 ms/frame at frame 8, 50 ms at 24, stops at 33), 5 ALARM from frame 11, 6 THANKS (stops at frame 14), 7 PLAYTHNX; the DLL posts blocks 1, 3, 4, 6, 7 (with 500 ms delays) around its talk events 9 / 13 and verb events 0xE. The port: `Game::postSeq` (step type 0x00 in `Game::execute`) with completion from `stepSeq`; `roomdemo` runs ALARM -> THANKS -> start playing as a chained script (sound 0xECDC, ALARM 3.4 s, THANKS 0.9 s, END_SONG backward 1.8 s, then PLAY). The vendor's (state 20, 23) and dog's (23, 24) PostCmd1B sites were not found in Room200.dll - they may be started by other rooms' scripts or by the talk manager; not wired. Tables have 26 states (the musician's last state is 25).

#### Who starts the vendor's and dog's states (searched)
* Net message 6 (`sub_420730`, character vtable +0xE4) is `SetState(posture)`: `sub_4383B0` stores `[+0x7C]` and starts the character's stand animation with the posture as the *block* of the state-0 chain (`sub_43A9A0(idx, posture)`). Room200 sends it for the dog with 1, so the dog rests in block 1 = DRINK1 (frame 0), not CLAWS1; the port now does this (`Game::setActorPosture`). Other DLL users send it to the hero (`[0x1001797C + 0x10]`, postures 0/2/7).
* The idle timer `[+0x288]` is 0 by default and the tick skips it, so only a character configured with net message 7 (the juggler) ever fidgets. The vendor and dog have no timer.
* Room200.dll contains no PostCmd1B for the vendor or dog (its only state-posting sites are the musician's, state 25). A scan of all 65 room DLLs shows PostCmd1B sites with states 0x14 / 0x17 / 0x18 only in rooms 210, 220, 230, 280, 290, 420, 440, 480, 520, 565, 735 and 740, which spawn other characters; the vendor (0x24) and dog (0x27) are created only by Room200. So the vendor's states 20/23 and the dog's 23/24 are not reachable from the Room200 scripts and the shop's Say path (`QGGame_SayImpl`) only sets text and talk flags (`+0x2D0`), not an animation state. They are most likely unused leftovers of class tables shared with other uses of those objects (conversation / other game modes), and are left unwired.

#### The musician's event handler (callback 0x10005CD0) - `Room200Market::musicianEvent`
Events (`ebx`): <= 7 default (sets the speaker field to 0x25, returns 1), 0x13 returns 0, 9 = look, 13 = touch, 14 = verb event whose verb is the word at ctx+0xE. The lines are in tree 201, noun 25, verb = the event verb, cond 0: 25/1 "Delicate melodies waft ..." (event 9, via `QGGame` +0x128), 25/4 "You can look, but don't touch." (event 13), 25/9 "...thanks you with a smile and a song." (verb 9), 25/47 "Salla thanks you with a song." (verb 0x2F), 25/16 "...shakes her head to refuse your kind offer." (any other verb), 25/8/95 the kill line, 25/37 and 25/174 not referenced by this handler. Verbs 9 and 0x2F (gifts): count the gift (`QGGame+0x66C`; every 10th gift calls hero slot +0x80(50)), verb 9 plays sound 0x18B2A, then a 4-slot script (`NewScript(4)`, callback 0x10004ED0): with the note bubble (`room+0x11C`) already there PostCmd1B(0, 500 ms, musician, 25, 7) then chained block 2 (PLAYTHNX, then PLAY loop); without it the bubble is created (1500 ms) and THANKS (block 6) then block 3 (start playing) are posted. Verb 0x61 (money; hero slots +0xD8/+0x80/+0x68, flag 0x20 at QGGame+0xBC, counter 0x10017AA8, Says with noun 0x40 and conds 0x13/0x14/0x15) is not ported; `musicianEvent` returns false for it. The bubble graphic, the hero reward and the gift sound are hooks/stubs only.

#### The fruit seller's event handler (object 0x25, callback 0x10005700) - `Room200Market::jugglerEvent`
Object 0x25 (the 'juggler') is Marrak, the Katta fruit seller (tree 201, noun 23 = look text, noun 1 = his reactions, nouns 3/12/13/14/15 = greetings); `Room200.dll`'s NewCharacterD4 ties callbacks 0x10005700 -> 0x25, 0x10005CD0 -> 0x26 (musician) and 0x100063F0 -> 0x27. Events: <= 7 default (speaker field 0x1A), 9 look = Say(201, 23, 1, 0) (via +0x128), 13 talk, 14 verb (word at ctx+0xE). Talk picks the greeting state (room+0x100) from QGGame flag words: another conversation active ([QGGame+0x64]+8) = 5; flag A4 bit 0x20000 set and B0 bit 0x10000000 clear = 3; C0 bit 0x400 set, 0x800 clear and B0 bit 0x8000000 clear = 2; B0 bit 0x4000000 clear = 1; else 4. It then builds a script that locks controls, Says (verb 8): state 1 noun 3 cond 8 ("Welcome, welcome, stranger. I am Marrak..."), 2 noun 12 cond 0x42, 3 noun 13 cond 0x43, 4 noun 14 cond 0x48 if sound 0x18B40 is playing else 0x0D, 5 noun 15 cond 0x49 / 0x4A / 0x4B by hero type 10 / 20 / 25 (QGHeroChar +0x2C), unlocks, and runs callback 0x10006310 (the 'Ask about ...' menu page: 0x1D4EA / 0x1D4ED, not ported). Verbs: 0x11 (a fruit gift) plays sound 0x18B1E, Says 201/1/17/0 and the first time sets B0 bit 0x20000000 and calls hero slot +0x80(100); 0x17 (the balloon picture) once (C8 bit 0x100) bumps the player's lock counter and Says 201/1/23/0 with callback 0x1000A240 for the follow-up lines (seq 2-5, not ported); 0x61 (haggling/theft: hero +0x80(-100), counter 0x10017AA4, rolls hero +0x68(14, 0x10E) and (12, 0x15E), hero lines noun 0x40 conds 0xF/0x10/0x15, else 'Guards!' 201/23/8/28 and a script) is not ported; every other verb refuses with 201/1/8/1 (three variants, modes by sequence). The port's Story struct holds the flag words the handler reads.

#### The dog's event handler (object 0x27 = Wolfie, callback 0x100063F0) - `Room200Market::dogEvent`
Tree 203, noun 1. Events: 0x13 returns 0, <= 7 default (speaker field 0x19), 9 look = Say(203, 1, 1, 0) ("Wolfie is a Canine, sort of a cross between a human and a German Shepherd."), 13 talk, 14 verb (word at ctx+0xE). Talk picks one of seven greeting states (room +0x100): conversation active = 7; D8 bit 8 set, bits 0x400000 and 4 clear = 5; flag 98 bit 0x20 set and D8 bit 2 clear = 4; C0 bit 4 set and D8 bit 1 clear = 3; AC bit 0x40 set and D4 bit 0x80000000 clear = 2; D4 bit 0x40000000 clear = 1; else 6. Lines (verb 8): state 1 cond 3 (first meeting), 2 cond 0x12, 3 cond 0x19, 4 cond 0x21 if D8 bit 0x80 else 0x20, 5 cond 0x27, 6 cond 0x2E, 7 cond 0x36 / 0x37 / 0x38 by hero type 10 / 20 / 25; then the controls are unlocked and the menu callback 0x10006380 runs (not ported). Verbs: 0xF sets D8 bit 0x20 (first time: hero slot +0x80(50)), plays sound 0x18B1D and returns 1 so the default Say(203, 1, verb, 0) runs (the fruit-like gift line 1/15); 0x13 the same with D8 bit 0x10 and sound 0x18B20 (1/19, the fruit snack); 0x6E (the bird statue) if D8 bit 8 is clear UseSkill(0x243) on the hero and sound 0x18B32 (1/110), else the verb word is rewritten to 0xB9 and the default runs; 0x61 says the hero's line (noun 0x40 cond 0x15 of the hero tree, not ported); 0xC refuses with 203/1/12 ("I do not eat meat") and every other verb with 203/1/18 ("I do not need such a thing"). All lines were checked to exist in tree 203.

#### The vendor (object 0x24) has no handler
`Room200.dll` creates her with NewCharacterD4(0x24, ..., 4, **0**): no event callback. The Init blocks of all four NPCs additionally store the shared callback 0x10006D50 (the 'killed' handler, `Room200Market::killed`) in character `+0x324`; the other three get their own handler through NewCharacterD4 (0x10005700 fruit seller, 0x10005CD0 musician, 0x100063F0 dog). She is set up with `+0x38(tree 202, noun 8)` and an `[+0x68] = 0` field; her look text is 202/8/1/0 ("This attractive Katta lady has the beautifully expressive eyes..."), and the verb 8 lines for noun 8 (conds 41-66: bargaining, "You are a thief!") belong to the engine's trade code, which was not traced. `Room200Market::vendorEvent` says the look text (the default Say is inferred, not read from code).

#### Where the market's trading and menu code lives (partial decode)
The room's main event handler is `Room200.dll` 0x10003C00 (ret 8: event ctx, ...). Its jump tables (read from the DLL) split on the event type: 0x13 -> 0x10003C24, 0xD (talk) -> 0x10003C49 (the 'menu' check: `[this+0x94]` equals the ctx object -> opens the hero-speak dialog 0x1D4EA..0x1D4ED), 6 -> 0x100043AF, 0xE (verb) -> 0x100043DE, 9 (look) -> 0x100048DA, 7 -> 0x10004B4E; types 8, 0xA, 0xB, 0xC, 0xF-0x12 are ignored. Inside event 0xD the ctx word at +0xC (the *topic*) dispatches to: 0x50 -> 0x10003CCD (hero line 0x14/6), 0x51 -> 0x10003CFC, 0x4F -> 0x10003D2B (selects the NPC by room +0x100 state and says its 'cond 7 / verb 8' greeting through slot +0xF4 with the 0xC0000000 script time), 0x1D -> 0x10003F8E, 3 -> 0x10004052, 0x19 -> 0x1000415C, 0x2B/0x4C -> 0x10004266, and topics 0xE, 0x14, 0x1E, 0x1F, 0x20, 0x21, 0x41 -> 0x10004285 (the ask-about answers, using hero-speak noun 0x40/cond 0x14 and 0x19 lines); every other topic is ignored. Functions 0x1000803A..0x100088DD are the *availability filter* for the ask-about menu (each topic = three words at message +0xC/+0xE/+0x10 compared against the story flags) and 0x10009301..0x10009B3B build the menu pages (lines (tree, noun 1, verb 8, cond 0x18..0x2F, 0x50, 0x51), scripted through slot +0x124 and sounds 0x18B17-0x18B20, 0x18B59).
**Correction** (after decoding more): the vendor's lines (tree 202, noun 8, verb 8, conds 41-66) *are* spoken by `Room200.dll`; the earlier note that they belong to the engine's shop code (`sub_459980`, `sub_4CA120`, `sub_4D0930`) was a guess. Those exe routines are not the shop (`sub_4CA120` is an item-use handler switching on the key item ids). The vendor has no callback, so her events go to the room's generic handler: event 0xE with ctx type 0x4F is 'use an item on her' (verb = the item's name noun), valid only 06:30-18:00 (the two constants at 0x10013088 / 0x10013090 are 23400.0 and 64800.0 seconds, confirming the opening hours) unless room +0x68 is set, and not when game +0xAC bit 0x800000 is set. Verbs: 9 flower and 0x11 anchovies (first time each, flags C4 bit 0x40000 / 0x80000: hero slot +0x80(100)); 0x12 basket (+0x80(100), UseSkill 0xB1, a locked-controls script with an atom 0x6E not understood); 0xA-0x10 item refusals (202/8/verb/0); 0x61 (202/14/8/0x52, the pickpocket line); 0x34 jewelry and 0x86 shell open the *trade dialog* (`0x10009D90`); everything else says 202/8/8/0x2A. The trade dialog and the Ask-about pages are built with `QGGame` slot +0x80 = `QGMenuDlg` (0x94 bytes, ctor `sub_432FC0`, vtable 0x5092A8, `AddEntry` slot +0x20 with four ints per entry, `Show` slot +0x24): the room adds entries (the items the hero may trade: bead necklace, jewelry, 0x18B3C, 0x18B37 for 250, shell) and the dialog's own code (not decoded: `sub_434300`, `sub_433450`) does the interface and the price lines. `Room200Market::vendorEvent` ports the verb handling; the dialog is not ported.

#### The hero: experience, skills and puzzle points (`Hero`, `src/hero.cpp`)
Decoded from `QGHeroChar` (0x448 bytes). Verified by reading the code; the stat *names* of the indices are not known yet.
* `+0x08 + 4*stat` is the stat's level (0 = the stat does not exist for this hero), `+0x228 + 4*stat` its accumulated experience, `+0x3A8` a running total of experience handed out, `+0x3A0` the *skill total* ("learn by doing", cap 1000), `+0x160` the class word (low nibble: 1 fighter, 2 mage, 4 thief, 8 paladin; bits 0x10 / 0x20 / 0x28 further variants). The skill first-use bits live in the game's bitfield at `QGGame+0x90` (64 dwords).
* **Slot +0x78 `v078(stat, amount)`** (`Hero::awardStat`): amount is doubled; the total grows by (|amount| + 19) / 20; the experience grows by amount. While experience >= level: experience -= level, level += Random(5), capped at 500 (550 for the class's favourite stats: fighter 0 and 6, thief 1 and 8, mage 2 and 12, bit 0x10 stats 0 and 11, bit 0x20 stats 0 and 3, paladin 0, 3 and 5). While experience < 0: experience += level, level -= Random(5), floor 100. A stat whose level is 0 is ignored; stat 3 is frozen when `QGGame+0xBC` has bit 0x40000.
* **Slot +0x98 `UseSkill(id)`** (`Hero::useSkill`): looks the id up in `g_skillTable` (0x50F510, 189 entries {id, points, class mask}, in `src/hero_skills.inc`); an entry applies when the hero's class bits are a subset of its mask (so 0x243 / 579 is mage only). Only the first use counts: sets bit `id` in the QGGame+0x90 field, adds the points to the skill total, and awards stat 1 `points * 3`; skills 0xEA, 0xF5, 0x138, 0x14D and 0x203 count uses in `QGGame+0x594` (+10 points on the 1st, +40 on the 5th). A sound (0xEDCD) is played.
* **Slot +0x80 (n)** is *not* AddInventoryItem (the annotation was wrong): it is `AwardPoints`, which gives stat 5 an experience of 5 * n (doubled if negative) and then walks the milestone table at 0x510468 (20-byte entries {item id, threshold, flag bit, message words}: 250, 275, 300, 325 ... compared against hero `+0x1C`, setting/clearing a flag bit and adding/removing an inventory item). `+0x1C` is stat 5, Honor, and the table is the paladin's gifts (docs/combat.md), ported in `RoomEngine::paladinGifts`.
* The dog's handler now calls these: gifts 0xF / 0x13 award 50 points, the statue (verb 0x6E) uses skill 0x243.

#### The inventory (`Inventory`, `src/inventory.cpp`)
`QGGame+0x60` is a `QGInventory` (vtable 0x50D5D0). Its items are a linked list at `+8`; a node has the item id at `+0x14`, the count at `+0x18` (capped at 0xFFFF) and a *kind* at `+0x1C`. Slots: `+0x04 SetSlot(i, item, notify)` (what the hero wears, five slots at `+0x10..`), `+0x08 Unequip(item)`, `+0x1C MoveToOwner(item, owner)`, `+0x0C GetItemInfo(id)` (the item table), **`+0x10 AddItem(id, count, kind)`**, `+0x14` = AddItem plus the pickup sound 0xEB36, `+0x18 FindItem(id, kind)`. AddItem adds `count` to the stack with the same id and kind 0; a negative count removes, a stack that falls to 0 or below is deleted, ids >= 0x18C7C (key items) never stack; a positive count with no stack creates one at the tail of the list.
* **Other owners.** The kind of a stack is who keeps it: 0 the hero, 1 the chest in the inn's bedroom, 2 to 10 other stores. `MoveToOwner` relinks
  the stack, merging it with one of the same item; drachmas left with another owner are split into piles of 250. An item leaving the hero is taken
  off and dropped from the nine quick slots of the interface (`g_talkMgr+0xC7C`). It answers the number of a free quick slot for one coming back,
  else -1. The stack's own destructor deletes it. Rooms keep the pointers `FindItem` gives and write the count through them.
* **Container windows.** `QGGame+0x70 NewQGPage(owner, arg)` with an owner other than 0 makes a window on what that owner keeps (`sub_4769E0`,
  filled by `sub_477CD0`: key items left out); a click on an item moves it to the hero. The room registers a callback at the page's `+0x40` for
  when it is put away, and opens it with `QGGame+0x58`. Things go in by using them on the container in the room (the chest: room 300).
* **The item in hand** is asked of the interface: `QGGame+0x5C`, slot `+0x28` answers its stack or 0, `+0x2C` puts it away.
* **The item table** (`0x50ACA8`, 0x14 bytes, index = id - 0x18AED, 137 items 0x18AED..0x18B75, then key items from 0x18C7C) is in `src/inventory_items.inc`: word 0 type (1 misc, 2 weapon, 3 shield, 4 armour, 5 helm, 6 jewellery, 7 bow, 8 food, 9 pills, 10 key item) and flags; the second dword price (high word, drachmas) and power (low word); then the name noun (tree 101 in HDN.SPK: `noun 1 / verb <name> / cond 1` = the name, `cond 5` = the description, e.g. 0x18B32 = "Blackbird", price 1800), icon and an auxiliary id.
* **Money is an item**: `0x18B47` "Drachmas", its count is the purse.
* **Giving**: a verb event's verb is the *name noun* of the item used (flower 9, artichoke pizza 15, fruit 19, anchovies 17, blackbird 110, drachmas 47). **Correction**: what the earlier decode of the market handlers called a "sound" with ids 0x18B1D / 0x18B1E / 0x18B20 / 0x18B2A / 0x18B32 is `AddItem(id, -1)` on the inventory (0x18B1D artichoke pizza, 0x18B1E anchovies, 0x18B20 fruit, 0x18B2A flower, 0x18B32 blackbird): the given item is used up. The port now does exactly that, and the juggler's first fruit gift also awards 100 puzzle points.

#### The trade dialogs (`QGMenuDlg`) and the wares lists
`QGGame` slot +0x80 `(mode, owner context)` creates the 0x94 byte dialog; the room calls `+0x08(x?, modeWord)`, `+0x20 AddEntry(item, price, count, aux)` for each ware, `+0x0C(tree)` (owner), then adds a block of spoken lines through slot +0x124 (several alternatives per situation, picked at random, e.g. tree 202 noun 8 verb 8 conds 0x3A / 0x3C / 0x39 as greetings, 0x32 / 0x33 / 0x30 farewells, 0x42 / 0x41 / 0x3A for the other cases) and `+0x24 Show`. The mode word is 2 normally, 1 when game flag C8 bit 0x200 or A4 bit 0x20000 is set, 0 when both. The dialog's code (list drawing, item description pane `sub_433CE0` with the item table and text tree 101, input handling `sub_434F70`) is UI; **no haggling algorithm was found in it**: prices are fixed per entry.
* **The vendor sells** (`0x10009B40`): bead necklace 0x18B35 at 10, jewelry 0x18B42 at 40, good luck charm 0x18B3C at 200 (a single one, aux 0x4E; unless game flag 98 bit 0x4000), Hera's ring 0x18B37 at 500 (a single one; only if the hero does not own it and flags B0 bits 0xC0000000 and B4 bit 1 are clear).
* **The vendor buys** (`0x10009D90`, called with the item verb 0x34 jewelry / 0x86 shell or from the menu): only what the hero owns, at about half: bead necklace 5, jewelry 20, charm 100 (aux 0x1E4), Hera's ring 250, shell 1.
* **Wolfie sells** (`0x10009FD0`, owner = his context `+0x64`, mode from game flag B8 bit 4 and owning the balloon painting): amphora 0x18B11 at 20, map 0x18B45 at 50 (aux 0x28E), balloon painting 0x18B55 at 100 (aux 0x251), and the imitation blackbird 0x18B66 at 100 (aux 0x256) once D8 bit 8 is set and bit 0x400000 is clear.
Ported as `Room200Market::vendorBuyList / vendorSellList / dogWaresList`; the dialog itself (selection, paying with the drachmas item 0x18B47, the spoken variants) is not.

#### Money, and the trade dialog's transaction (`Inventory::pay`, `Room200Market::confirmTrade`)
**Correction to the previous section**: there is no *price negotiation* in the code that was read (the dialog's confirm, `sub_434380`, charges unit price x quantity). The haggling lines of tree 202 / 203 (conds 0x29-0x48) have not been found being used by any decoded code; they may belong to an unused or unported negotiation path.
* `QGGame+0x1DC GetMoney` = count of item 0x18B47 (the purse). `QGGame+0x1D8 Pay(amount, msg, sound)`: fails if amount > purse (message tree 160, noun 80, verb 4, cond 1: "You don't have enough money."), else plays sound 0xEB8C and `AddItem(0x18B47, -amount)`; a negative amount earns money. `QGGame+0x560` is the **bank account** ("purse and savings account").
* **Confirm** (`QGMenuDlg` `sub_434380`, owner mode at `[+0x84]+0xC` non-zero = buying): total = unit price (`+0x90`) * quantity (`+0x98`). Buying: purse + savings must cover it, else tree 160 noun 0x74 verb 0 (cond 0x6D when buying several: "You do not have enough drachmas in your purse and savings account ..."). Payment: the purse above 50 drachmas first, then the savings, then the rest of the purse. Then `AddItem(item, quantity)`, the entry's count (`+0x18`, -1 = unlimited) goes down, key items (>= 0x18C7C) call hero slot +0x88(id - 0x18C7C, 200), and the entry's aux (`+0x1C`): a skill id of the skill table (`sub_4C37B0`) calls `UseSkill`, anything else sets that bit in the game flag field. Selling: `Pay(-total)` and the item(s) are removed (not key items).
* The musician's drachma (verb 0x2F, from the room's generic handler) is `Pay(1)`; every 10th gift (counter `QGGame+0x66C` % 10 == 1) awards 50 puzzle points. A flower (verb 9) is `AddItem(0x18B2A, -1)`.

#### The room's message-line callback (conversation progress) and the trade dialog's code (final reading)
* **Trade dialog**: `sub_434F70` is not an input routine but the *constructor* of the derived `QGShopDlg` (vtable 0x5093E0); its other methods are mouse hit-testing (`sub_436150`: quantity +/- buttons, OK), the tooltip (`sub_436F00`) and the totals display (`sub_4366C0`). I read all of them for price logic: **there is none** - no offers, no counter-offers, no Random. The haggling lines of trees 202 / 203 (202 noun 8 verb 8 conds 0x29-0x42, 203 noun 1 verb 8 conds 0x3B-0x48) are not spoken by any decoded code.
* **The line callback `Room200.dll` 0x10008090** is stored in the +0x54 of the hero-choice page (`NewQGPage(tree 200, ...)` in the talk handler) and gets `(message node, phase)` (node: +0 tree, +0xC noun, +0xE verb, +0x10 cond). It was decoded by *running it*: `roomtrace` now has a probe mode (`QFG5_PROBE=<triples file> QFG5_PROBE_CB=8090 QFG5_PROBE_MODE=<phase> roomtrace.exe Room200.dll 0`) that calls a room callback for every `tree noun verb cond` under all-zero and all-ones game flags, prints the result and the changed game bytes, and bit-sweeps the flag that decides a changed result.
* **Phase 1 (a choice line is built / picked)** returns whether the line is *available* and, for the NPC trees, records progress (`Room200Market::lineChosen(tree, noun, verb, cond)`; conds are decimal as in the text dumps). Progress: juggler (201) cond 15 -> `QGGame+0xB0 |= 0x4000000`, 68 -> `0x8000000`, 69 -> `0x10000000`; vendor (202) cond 9 -> `+0xC4 |= 0x8000`, 18 -> `0x10000`, 26 -> `0x20000`; dog (203) cond 23 -> `+0xD4 |= 0x80000000`, 16 -> `0x40000000`, 30 / 37 / 44 -> `+0xD8 |= 1 / 2 / 4`. Availability (everything else is available):
  * hero's stand choices (the callback's 'hero tree' global `0x10017978` is tree **205**, not 200): the 'Steal ...' entries (noun 14 / 0x1E / 0x1F / 0x20 / 0x21 / 0x41 / 0x14, verb 4, cond 3) ask `[QGGame+0x80]->slot 0x94` (a `HasSize` style predicate, true in a running game); 'Pick the Lock' (noun 3, verb 4, cond 11) needs hero class bit 4 **or** the thief kit (item 0x18B28); noun 25 needs hero stat 13 > 0 or the kit. **Hero class bit 4 is the thief, bit 2 the mage** (the earlier guess had them swapped).
  * 'Make Thief Sign' (cond 79 vendor and dog, 91 juggler): hidden once its 'talked' bit in `+0xD0` is set (juggler 0x800000, vendor 0x10000000, dog 0x40000000), see phase 2.
  * dog: cond 48 'Tell about your Balloon' needs `+0x94` bit 0x400 and `+0x98` bit 0x20 clear; cond 52 'Ask about Invaders' needs `+0xC0` bit 0x400 and room-context `+8 == 0`; cond 53 'Ask about Rites of Rulership' needs `+0xC0` bit 0x400.
* **Phase 2 (a line has been said)** (`lineDone`): a 'Make Thief Sign' line (cond 0x4F, or 0x5B for the juggler) ends the conversation (game slots +0x140 / +0x148) and sets the NPC's 'talked' bit in `+0xD0` (values above), so it is not offered again. Phases 0 and 3 do nothing.
* Probe sweeps over hero class (1 / 2 / 4 / 8 / 0x14 / 0x28), stat 13 and the hero predicates confirm that only those lines change; flag presets (all 0 / all 1) change only the NPC lines above. The probe filter needs the trace text stripped (the roomtrace log shares stdout): a sweep script parses `tree/noun/verb/cond ... [n] ret=r`.

#### Sub-messages (seq 2..n): `QGMessageTree_NextIndex`
`QGGame_SayImpl` does not speak seq 1 by default: it first calls `tree->NextIndex(noun, verb, cond)` and speaks the node `(noun, verb, cond, seq)` for the returned seq. The state is per key, in the first node (seq 1): `+0xC` mode, `+0xE` count (= the file's subCount, equal to the number of seq nodes), `+0x2C8` cursor (set to 1 by the loader `sub_4D5AD0`). Each call returns the cursor and advances it: **mode 0** counts 1..count and then wraps to 0, so the call after the last line returns 0 (nothing is said: `sub_47DC00` resets the talk manager and runs `onDone` at once) before it starts over; **mode 1** loops 1..count; **mode 2** picks `Random(count) + 1`. The cursor lives in the tree object, i.e. for the room visit. Consequence worth checking against the real game: a single-line mode-0 key (10 923 of the 11 600 keys) alternates spoken / silent on repeated use; the decompile is unambiguous but I could not run the original to confirm it (`Game::lineCycling = false` restores 'always seq 1').
The juggler's balloon picture (verb 0x17) shows the use: it increments the player's `+0x58C`, Says 201/1/0x17/0 and the end callback `0x1000A240` clears the counter and opens his food stand (`0x10009770`): wares fruit 1, 0x18B17 5, pizza 10, 0x18B1A 15, 0x18B18 20 (unlimited) and the basket-quest item 0x18B59 for 100 (aux 0x4A, only if `+0xC8` bit 0x100 and `+0x98` bit 0x400 is clear); the dialog's close callback `0x10009A00` uses skill 0x25A when `+0x98` bit 0x400 and `+0xD8` bit 0x4000000 is clear. This replaces the earlier note that the picture has 'follow-up lines in seq 2-5': there are none, the extra seqs are alternates picked per Say.

## World map

The "overland" screen is where exits to room 900 lead (900 has no room files). Its data: a 2304x1600 8 bit Windows bitmap (HDN.SPK image 9000), the
outlines of the landmarks that can be looked at (CDN FTR 9000, in map pixels, not mirrored; the line is (noun, verb 1) of message tree 900,
`MapScreen_Click`), and the walk regions `overland.rgn` (HDN.SPK type 6 id 900): `s16 n`, then per region `u16 id, terrain, flags, npts` and `npts` x
`u16 x, y`. There are 82; the large ones are terrain, the small ones with flag bit 0 are the locations.

Where a location leads is code, not data: `MapScreen_Update` (`sub_4D0930`) switches on the number of the region the hero is in (`src/worldmap.cpp`
has the table). Most cases are a fixed room; some depend on story flags (region 76, the town, is room 750 until the hero has been there, then room
210 entry 4; 39 is room 550 or 551; 40 and 90 need a flag), region 65 opens a dialog (rooms 680/681), and room 730 is entered at view 1. The room
numbers 704 and 765..767 have no panoramas and use the DLLs of rooms 700 and 760..762. The table at 0x55FBF0 (`MapScreen_RoomPosition`) goes the
other way, room to map position, to place the hero on the map.

## STR (type 15) and ROM (type 7) - **decoded** (readers in `tools`-less Python snippets: layouts are trivial)

* **STR** (30 records, ids = panorama ids 2000, 2100, ...): `u32 count; { u32 row, u32 column } * count` (size = 4 + 8*count, verified for all
  30; 851 points; row < 400, column < 4000, i.e. a pixel of the panorama in its column-major buffer). Loaded by the panorama class constructor
  `sub_49C550` (ReadResource kind 0xD) into `+0x14C` (count) / `+0x154` (array) and used by `sub_49D560`, which rewrites those pixels of the
  decoded panorama (per RGB555 channel `31 - max(0, 23 - c)` after a callback, with an offset derived from `g_app+0x114`): a list of **light
  pixels** (windows, lamps, stars) whose brightness follows the time of day.
* **ROM** (111 records, ids = room numbers * 10): 16 bytes, `u32 viewCountBE-ish` (byte 3 = count 1-4), `u32 +4` (only room 200 has a value:
  `0x4B800000`), `u32 +8` = **number of panorama views of the room** (the loop count in `QGRoom_ctor`, which builds one `sub_49C550` view per entry with
  NOD id `room*10 + i`; 90 rooms have 1, 14 have 2, 5 have 3, 2 have 4), `u32 +0xC` (room 200: float 1.588, else 0).

## FTR (type 1) polygon lists - **layout verified** (`tools/ftr.py`: 155 records, 2965 polygons, 20236 points, every record consumed exactly)

Loader `sub_456A10(roomResourceId)` (called from the panorama class `sub_49C550` and `sub_4D36F0`), ReadResource kind 8, builds a list (vtbl `off_50A320`) of polygon objects
(`sub_456620`, 0x34 bytes: `+0x14` id, `+0x28` point array, `+0x10` count, `+0x18/+0x1C` min x/y and `+0x20/+0x24` max x/y bounding box, maintained
by `sub_4567A0` while points are added, `+0x30` flag):

```
s16 count
count * { s16 id;  s16 zero (always 0);  u16 flag (0 or 1);  s16 numPoints;  numPoints * { s16 x, s16 y } }
```

x is a panorama column (-239 .. 3997), y -42 .. 1558 (not limited to the 400 pixel panorama height).
**`id` is a noun number**: it is not a 1..n index (only 1 of 155 records is numbered consecutively), the same ids recur in the sibling views of a
room (records 2000-2003 share 27, 30, 32, 33, 70, 63, ...) and they are the nouns of the room's **context tree** (the tree the room DLL passes to `QGGame_SetRoomContext`, `qgRoomContextTree()` in `src/rooms.h`, usually room+5; 2068 of 2170 FTR nouns have look text there under verb 1, cond 0, seq 1, room 200 -> tree 205), so each polygon is the **outline of a
clickable noun on the panorama** (hit testing: bounding box first, then the polygon). The room's own list is loaded by the panorama class
(`sub_49C550` -> `sub_456A10(roomResourceId)`, kept at view `+0xB8`); **Global record 9000 is the world map**: `sub_4D36F0` (the map screen setup, called from `QGRoom_Create`) loads it into `[this+0x25C]` next to message tree 900 (`+0x258`), and the map's click handler `sub_4D26B0` does `FTR.HitTest(point)` then `Say(tree900, noun, verb 1, cond 0)`: its 43 polygons are the islands and regions (tree 900 describes each). Its y values (up to 1558) are map coordinates, not panorama rows. `flag` (1 in 138 of 2965 polygons) is not understood. The list's vtable (`off_50A320`): `+4 FindById(id)`, `+8 HitTest(point*) -> id` (newest polygon first = the last one in the file wins), `+0xC HitTestFlagged(point*)` (only polygons with flag bit 0). The point test (`sub_456860`) is a bounding box check (max exclusive) followed by an even-odd crossing test; a polygon with `+0x2C != 0` or fewer than 3 points never hits. C++: `src/ftr.h/.cpp`, `ftrdump` (all 155 lists parse; 2756/2756 bounding-box centres that lie inside their polygon hit).
**Coordinate convention (verified by overlaying the outlines on the rendered panorama, rooms 2000 and 2100 with `picktest <CDN.SPK> <pano> <heading> out.png`:
windows, doors, statues, waterfall and buildings are traced exactly):** x is image local and **mirrored**: absolute cylinder column = `firstColumn + columns - x`
(rows are the plain panorama rows 0..399; 19463 of 19482 points lie in 0..400; only the global record 9000 has other y values). `pickNoun()` in `src/roomview.cpp` applies it.

## Clicking nouns (event handling) - **partly decoded**

* Events reach a handler as a message struct: `+0x00` message tree (0 = use the context tree, `QGGame+0x69C`), `+0x0C` noun (u16), `+0x0E` verb
  (u16), `+0x10` cond (u16), `+0x14` event type (9..16). The hero's handler `sub_457080` dispatches on the type; for types 10 and 16 it calls
  `Say(tree, noun, verb, cond)` with the message's own fields and only if that fails speaks a fallback `(noun 2, verb 4)`; type 9 speaks
  `(noun 4, verb 1)`, type 12 `(noun 4, verb 0x25)` (nouns/trees of the hero himself). The noun of a panorama click is the FTR id, the tree the
  context tree and the verb the cursor's verb (see the next section).
* `QGCharacter_UseItemOn` uses context-tree lines with noun 0 (verb 174) when an item is used on the hero, and verb 30 for item 0x18C87.
* `QGGame_SetRoomContext(tree, roomIndex, data, flag)` stores the tree at `+0x69C` (and the room index at `+0x28`), and on entry, if `flag == 0`,
  the hero exists and bit 12 of `QGGame+0xB8` is set, shows `(noun 0, verb 209, cond 0, seq 1)` of the context tree through the talk manager
  (the room's arrival narration; 23 of the 65 room trees have one).
* The panorama's own hit test is called from the big event handler `sub_4585F0` (`[view+0xB8]` list, vtable +8), which puts the id into the message's noun field.

### Clicking characters

A character under the cursor gets the click instead of the room. `QGClick_Dispatch` (`sub_4585F0`) fills the message with the character's own
tree and noun (vtable +0x3C / +0x40 of the `+0x10` subobject, set by `SetMessageTree(tree, noun)`, slot +0x38) and calls its slot +0x68
(`QGCharacter_OnClickEvent`, 0x422480) **twice**: at once with `event - 8` (1 look, 5 act, ...), and, if that returns nonzero, again with the event
through `QGClick_Deliver` (`sub_459980`) once the hero is in place. The handler first calls the callback the room passed to `NewCharacter*`
(`cb(this, event, msg)`, kept at `+0xD0` of the subobject; 0 = the click is taken). A click nobody takes speaks `Say(msg.tree, noun, verb, cond)`;
for look (event 9) a failed line falls back to a generic one (noun 3 or 7, verb 1), for talk (13) nothing else happens.
`tools/room_cast.py` runs each callback in the trace host and records the first line of each click (`look_*` / `talk_*` in
`docs/room_cast.tsv`); what is said before a conversation menu appears counts as the talk line.

### Conversation menus

A room opens one with `NewQGPage(tree, 1, graphic, graphic)` + `RunDialogPage(page, noun, verb, cond)`, or from a script with step
`ShowDialogPage(time, delay, tree, noun, verb, cond, function, 1)`; many talk handlers only do so from a `CallFn` step after a greeting.
The menu is made of message lines (`QGDialogPage_BuildNodes` 0x43C750):

* the line `(noun, verb, cond)` the page is run for is only a root. Its **names** (the 13 byte strings of the record) are voice-file names,
  `a` + tree(3) + noun(2) + verb(2) + `.` + cond(2) + seq(1) in base 36, and each stands for a **choice**: a line whose text is the menu entry.
* a choice's first name is the **reply**, spoken when it is picked, and the reply's names are the **next choices**.
* record flag bit 0 marks a line that ends the conversation.

The page's **room function** (`page+0x54`, or the script step's argument) is `f(msg {+0 tree, +0xC noun, +0xE verb, +0x10 cond}, phase)`:
phase 1 returns whether a choice is offered; phase 2 runs when it is picked, and returning 0 means it has done everything itself (opened the
next menu or a trade dialog, said something). `QGDialogPage_Choose` (0x43BCB0) speaks the reply only when phase 2 returns nonzero.

`tools/room_menus.py` (run by `tools/room_cast.py`) walks each menu with the trace host, replaying the choices that lead to it
(`QFG5_PICK`) and asking which of the next ones are offered (`QFG5_ASK`), and writes keys only to `docs/room_menus.tsv` and
`src/room_menu_data.inc`: 51 menus with 225 choices, for 21 characters in 11 rooms. This is the state of a first visit: choices that later
story flags would add are missing, and the flags a choice sets are not kept. Choices that open a trade dialog just close the menu.

### Cursor, verbs and event types (from `sub_4585F0`)

The cursor mode is `g_talkMgr+0x70` (0 = look, 1 = act); a selected inventory item (`g_talkMgr` vtable +0x28) overrides it. The message's verb
word and event type are then:

| situation | verb | event |
|---|---|---|
| look cursor | 1 | 9 |
| act cursor | 4 | 13 (talk to people, use things) |
| act cursor on a character whose `+0x270` object answers its vtable +0x0C (fight) | 4 | 12 |
| item of type 10 (key item) selected | item noun | 15 (after `sub_456C10` accepts it) |
| item given to a character (the check `call [..+0xE8](item)` succeeds) | item noun | 10 (16 if the item noun is 72); a fallback line `Say(.., noun 1, verb 8, cond 0x4C)` |
| weapon (type 2) on a fighting character | item noun | 12 |
| item on anything else | item noun | 14 |

The **item verb is the item's noun number**: the word at `+8` of the item table record (`0x50ACA8`: u16 type, flags, power, price, noun, ...), so an
"use item on X" line is `(noun X, verb itemNoun, cond)` of the context tree. The `+0xE8` and `+0x270` checks are not decoded.
* Data check: of the 4566 context-tree lines on outlined nouns, 3654 use verb 1 or 4, 378 an item noun and 448 verb 8 (conversation topics,
  inferred from the data). The `Say(tree 0, ...)` calls seen at the end of `sub_4585F0` / in `sub_457080` are special cases for particular items and
  the hero (tree 0 = QGGame slot +0x120, lazily `NewMessageTree(0)`), not a fallback for scenery.

In the port, `Game::clickNoun(tree, noun, verb)` offers the click to `roomClickHandler` and otherwise speaks the context tree's line, and
`Game::enterRoom(tree)` speaks the arrival narration. No room handler is translated yet for hotspots (see `docs/room_click_probe.tsv`).

## QGF (type 14) fonts - **verified** (`src/font.cpp`, `tools/qgf.py`; all 5 records parse with no gap or tail)

`HDNW.SPK` ids 0..4; the font manager (`sub_4CCC80`) loads all five. `ReadResource` kind 12.

```
s32 height, baseline, spacing
s32 unknown          -3, -2 or 0; the drawing code does not read it
s32 shaded           1 for fonts 0 and 1 (anti-aliased), 0 for 2..4
s32 hasShadow        same values
s8  widths[512]      only the first 256 are used
u32 offsets[256]     file offset of each glyph, 0 = none (first glyph at 2584)
u32 table2[256]      all zero
glyph data
```

A glyph is `height` rows of byte pairs `(s8 a, s8 b)` covering `width` pixels: `a < 0` skips `-a` pixels, otherwise one pixel. In a shaded font
`a` is the opacity (0..31) of the text colour and `b` shades the background first (> 0 lighter, `c += c*b/31`; < 0 darker), which is how the
shadow / relief look is made; in the other fonts every such pixel is drawn solid. All arithmetic is on 5-bit channels. Drawing (`sub_4CBB80`)
takes the baseline position; the string width is the sum of `width + spacing` less one spacing (`sub_4CBAC0`).

## Captions (`QGTalkMgr` ShowText 0x473A70, draw in `sub_472230`; port in `src/caption.cpp`)

Spoken lines are shown with text style 7 (font 4; the font manager maps styles 0..7 to fonts 0,0,1,1,2,2,3,4) in white.

* Line height = header `height + leading`. Box width `w = (int)(3 * sqrt(textWidth * lineHeight))`, rounded up to a multiple of 4.
* Text rectangle: `x = 320 -/+ w/2`, `y0 = 8`, `y1 = lines * lineHeight + 12`; lines are centred, the first baseline at `y0 + lineHeight`.
* Lines break after the last space, `-` or newline that fits (`sub_4CCE00`); a line keeps its trailing space.
* Box: a 1 pixel frame at (x0-3, y0-1, x1+3, y1+1) with `c = c/2 + 16` (5-bit channels), inside it `c = c/2` (x0-2..x1+2, y0..y1).
* Not ported: the solid grey frame used outside rooms, the vertical centring when `g_app+0x124` is set, and the 5 s time-out condition.
