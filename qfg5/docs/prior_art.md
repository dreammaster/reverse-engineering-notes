# Prior art: "QfG5RE" posts on codecs.multimedia.cx (Kostya, Nov 2023 - Mar 2024)

18 posts in https://codecs.multimedia.cx/category/qfg5re/ (no code or tools are published). Collected here, cross-checked against our own findings, so nothing is analysed twice.
Status tags: **AGREES** (matches what we found independently), **NEW** (not in our notes yet), **CONFLICT** (differs; our decoder is verified against the real data unless stated), **TODO** (check/use).

## Posts (title, date)
A new project (11-21) / engine overview (11-21) / SPK format (11-22) / resource formats (11-23) / room image formats (11-23) / messages (11-24) / GUI (11-30) / model format (12-12) /
cut content (12-19) / leftover formats (12-23) / savegame format (01-01) / words about rendering (01-04) / now with some code (01-16) / panorama projection (02-03) / design notes (02-21) /
QfG formulae (03-12) / RGD revisited (03-14) / the end (03-16, stopped: x87 code decompiled badly in Ghidra, everything hardcoded in C++ classes and room DLLs).

## Container and resources
* SPK = "hacked ZIP", header tables magic `0xFFAACCEE` (category table: size 144, 16 entries, flags 0x200/0x10200) and `0xFFEEFFEE` (entry table), ZIP signatures with the high byte changed (`0x05034b50`, `0x03014b50`, `0x07054b50`), stored uncompressed. **AGREES** (src/spk.*).
* 16 resource types, listed in their order: MDL ANM ROM NOD IMG ZZZ GRA QGM FTR WAV RGD MOV QGF STR AUD SNC (= the order `ReadResource` uses; our SPK type indices are the engine's other order, see formats.md). **AGREES**.
* NOD = 'QFG5' + size, palette 1024 bytes RGBA at +0xA8. **AGREES**. IMG header = 2 BE words + 2 BE doubles, then the LE copy. **AGREES**.
* IMG pixel data is RLE per column (s8: 0 ends, negative = |n| literals, positive = run) - **AGREES**. They state the stored height is doubled ("4000x400 decodes to 800x4000, lower part unused, maybe leftover depth"): **CONFLICT/TODO** - we decode 400 rows per column and truncate the occasional extra pixel; check whether columns really carry 800 entries.
* ZZZ: no header, same RLE as one IMG line, 0 = nearest, 255 = farthest, stored mirrored. **AGREES** (we saw bytes grow with distance; our decode `value(x,y)=o[y*columns+x]`).
* GRA modes 0-4. **AGREES** except mode 1: they say **interleaved (palette index, depth) byte pairs** - we treat it as "raw + index map" (formats.md). **TODO: verify; a per-pixel depth channel would give sprites occlusion against the 3-D scene.**
* Room sprites are stored rotated (column-major), GUI sprites (1xxxxx) are not. **AGREES** (our `columnMajor` for ids >= 200000). Room sprite ids = `room*1000 + n`, up to 100 per view (room 260: torches 260000/1, chests 260095/6).
* GUI sprite id map (**NEW**, useful): 100000-100006 main window; 100010-100181 portraits (+expressions); 100100, 100200-101001, 101003 dialogue window; 101002 small item/spell/ability icons; 101101-101607 animated inventory views;
  120000-130001 custom GUI (bulletin board, throw power, main menu background); 140000-140048 safe-cracking; 143000-144005 cut Wizard's Whirl minigame; 150000-155000 telescope views (Erasmus's castle);
  156000-157002 pizza diagrams (Scientific Isle); 160000 save/load background; 161000 map (= 900099, rotated); 199909-199913 Wheel of Fortune (wheels/arm/knives are 3-D models). Room 900 = global map (plain BMP background, points of interest are sprites).
* QGM: magic ' MGQ', version 3/4, 16-bit file id; message names built in base 36 `A` + tree(3) + id1(2) + id2(2) + `.` + id3(2) + id4(1) (lip sync `S...`). **AGREES** (`qgm_voice_name`). Obfuscation constant `0x0F1ACC1D` **AGREES**;
  they write "XOR, then rotate **left** 15" for decoding, ours is "xor then rotate **right** 15" - our reader decodes real text, so the exact order must be as in `qgm_decode_text`; **CONFLICT (wording only)**.
  They name the four header u16 after the key as unknown (first maybe the speaker id); ours: mode, subCount, nameCount, flags. A dialogue option block = same record format, label points to the next block ("return" label = the question's id).
* SNC lip sync = u16 time positions in 1/60 s plus sprite ids, then an equal-sized second table of unknown use. **AGREES** (our CDA tracks); the second table is **TODO**.
* QGF fonts (decoded since: formats.md "QGF fonts"): header of u32s (max char width, char height, spacing, unknown, "complex pseudo-3D font" flag, shadow flag), 512 bytes of char widths (only 16-256 used), 512 u32 offsets, char data = byte pairs
  (negative first byte = skip pixels, else opacity; complex fonts: 31 = fully opaque; second byte ignored).
* FTR (**NEW, decoded here by inspection, see below**): array of s16: region count, then per region a 4-word header (depth?, 0, exit-portal flag, point count) and point pairs.
* ROM (**NEW**): 16 bytes = {BE copy of field 3?, float, int = number of extra resources (e.g. the battle arena has 3 alternative views), float (angle step for circular rooms?)}; floats are non-zero only for room 200.
* STR (**NEW**): u32 count then pairs of u32 = star positions of the night sky (only in 30 room variants; matches our 30 STR resources).
* MDL/ANM: MIRT (textured) vs 8XOV, header, mesh header (vertices/UV/faces/normal-ish int quads), textures with power-of-two log and mask fields, faces `{3 vertex, 3 uv, texture number, 3 floats}`. **AGREES** (they call our `material` field "texture number" - **TODO: our `material` is probably the texture index**).
  ANM: header size 36, delay word = **33 or 66 ms** (we found frame time 33/66/50/100/333/1000 ms - **AGREES**), blocks `{1, 0, translation[3], rotation[9]}`. **AGREES**. Model 063 (13 parts) all in one 512x256 texture. 013 VOX8 models have no textures.

## Rendering / projection
* Panorama = texture on a virtual cylinder; the engine builds three tables (source column per output column, column scale, step) in 16-bit fixed point; header doubles = start/end angle, also limit the visible distance; underwater rooms add a wave
  distortion table. **AGREES** with our reading of `sub_41BEE0` (`docs/formats.md`, Panorama camera). They found the acos call and fixed Ghidra's x87 mistakes in the same code. Our model is the same: `y_offset = (1 - angle*scale) * height/2` etc.
* 3-D projection: the engine uses `x / (z/k)` i.e. **without** the usual `+1` (checked in the assembly). **AGREES** with our pinhole model (no extra offset).
* Model rendering: per-mesh independent transforms, back-face culling, software triangles into an off-screen buffer **with its own Z-buffer**, paletted textures shaded through precomputed **LUTs** (special LUTs per mesh, hardcoded cases),
  two modes (opaque / blended) with variants (up to six render functions per model); glowing equipment is drawn in **three passes** with LUTs and some meshes hidden; backgrounds are blitted with the precomputed warp. **NEW** (our `scene` uses flat shading: use LUT-based lighting for fidelity).
* Scene order: cylindrical background, scene objects, night effects (darker image, blinking stars), 2-D sprites (animated water) and 3-D objects, effects. Effects: particles, auras (translucent hero glow), warps (image distortion, e.g. teleport). Spells are drawn as 3-D objects, often balls. **NEW**.

## Engine design (cross-check with our class survey)
* ~160 callable methods on the main engine class, ~10 on the room class (**AGREES**: 162 QGGame slots, 14 room slots); ~1 MB engine code, >4 MB room code (65 room DLLs). Cinepak MOV cutscenes, MS-ADPCM WAV audio.
* Main loop (**NEW**, in order): ms since last iteration; registered timer events (spell effects) and callbacks; messages / spoken lines; network (unused); audio (music, effects, speech); load a new room if requested; main-window key presses;
  room lighting update; sub-window key presses (inventory, death screen ...); update map or room view (debug overlay: hero position/orientation/memory); mouse + GUI drawing (inventory, health/stamina/magic).
* Hero, NPCs, some static objects and projectiles share one C++ base class (3-D object). Interaction is by **messages** (32-bit type + type-dependent payload, "like SCI / Smalltalk-80"), network-capable but the network DLL is missing,
  "dozens" of types (our `net_messages.tsv` has 29). Engine cutscenes (Elsa running to the hero in the Hydra fight) are hardcoded command queues = our QGScript atoms / character commands.
* GUI: window stack over the 3-D view; windows = rectangle + optional GRA background + widgets (buttons with QGM captions in QGF fonts, labels, radio buttons, input boxes, model view); tooltips; drag-and-drop item combining;
  many hardcoded windows (Adventurers Guild board, Scientific Island crane, Wheel of Fortune); dialogue window with up to 4 buttons. **NEW** (needed for the UI layer).
* Per-character integer/float tables that influence actions (not decoded by them); item ids are hardcoded, item properties live in a table with sound ids for view/equip/use and the message id3 (e.g. id3=18 -> message `1,18,1,1` = "Basket", `1,18,5,1` = long description) - compare our `GetItemInfo` table at 0x50ACA8.

## RGD (their numbering is 1-based over the 22 header words; ours is `hdr[i]`, i = their number - 1)
Their header list vs ours (**AGREES** wherever both exist): 3 = region count; 4 = region records (each: 3-D vector index = our plane index, offset to a segment/edge list); 5 = offset list to the vector index lists; 7 = region positioning (entry points); 8 = region count again;
9 = list of all region ids; 11 = data start 0x5C (= 92); 12/13 = segment (edge) count/offset (2 point indices + offset to the neighbour list); 14/15 = points (2 doubles); 16/17 = vectors (3 doubles); 18 = flag "following fields valid";
**19 = number of special ("walkable?") regions (30 in set 200); 20 and 21 = two connectivity matrices over those regions (n x n, -1 / -2 = none); 22 = list of special region ids**. 
**Checked on set 200 (new):** `hdr[18]` = 30, `hdr[19]`/`hdr[20]` = two 30x30 int32 matrices (3600 bytes), `hdr[21]` = 30 region ids (2, 4, 20, 39, ... 1191). Matrix 1: `M1[i][i] = i` and every entry is an index 0..29 -> a **next-hop routing table**
(Floyd-Warshall style: from special region i towards j go through special region M1[i][j]). Matrix 2: -1 on the diagonal, -2 for 858 pairs, and small non-negative values for 11 pairs -> directly connected pairs (probably the connecting edge/portal index).
So the planner's "basis tables" (`sub_487FB0`, "No valid basis tables!!") are these two matrices over the 30 major zones; the region route search is zone-to-zone via M1, then polygon-to-polygon inside a zone. Their remark: Arcane Island has ~900 regions, only 15 special.
Their later claims (RGD revisited): regions are a Doom-like 3-D surface of raised polygons (we found the plane equation: **normal = vector table entry, floor = A, ceiling = B**), edges have types (colour-coded), uses: mouse -> destination region, path planning, enemy line of sight, projectiles.
Text inside 251.RGD: "ctile Only. Region 448 contains entry point(s)" (debug strings left in the file). They did not identify the height property - we did (plane), see formats.md.

## FTR decoded by inspection (CDN type 1, 155 files, one per panorama)
First s16 = region count (room 2000: 81); region = `s16 depth(?), s16 0, s16 exitPortalFlag, s16 pointCount, then pointCount x (s16 x, s16 y)`; first region of 2000: header (27, 0, 0, 9), points (3105,352) (2999,342) (2997?,289) ... i.e. **2-D polygons in panorama pixel coordinates (x up to 4000, y < 400)**.
Interpretation (unverified): screen-space hot-spot / walk-area polygons of the first design (they carry a depth and an "exit" flag), probably overlaid on the picture; the 3-D RGD took over the walking role. **TODO:** overlay on the panorama to see what they cover.

## Savegame format (**NEW**, needed for save/load)
Header: ASCII `QG5P1.000 `, u16 0xDE89, u16 inventory count ^ 0xBEAD, u16 noise byte count (50..150) ^ 0xFACE, u16 0xA8A5, u32 player type, then the noise bytes. Player state: 1096-byte dump of the player class, each byte XORed with the following byte (stats).
Inventory: per item 4 x u32 {sprite id (101xxx, = item type), amount, unique flag, "zap spell applied to weapon" flag}. Dialogue state: u32 rooms; per room u32 room number, u32 count, 2 x u32 flags per message ("said", "gone"). Object state: u32; per room (133 rooms) u32 object count then
objects {u32 size, type, id, data[size]}. Engine state: 1536 bytes (puzzle flags, time, bank account ...; compare our story flags at `g_game+0x90`, 64 dwords = 256 bytes). Hero: generic object (u32 size + bytes). Equipment: 9 belt item ids, selected belt index, belt-selected flag,
5 equipped ids (sword, shield, helmet, armour, amulet). Map state: u32 size + bytes. Last: u32 current room id, u32 room data size + data (omitted for room 0 and 900).

## Gameplay formulae (**NEW**; only needed when the rules engine is ported)
Max stamina = (Agility + Vitality)/2; max mana = (Intelligence + 2 Magic)/3; max weight = (Strength + 80) * 30; spell strength = (Magic*2 + spell skill)/15. Stat gains: damage taken -> Vitality +1/8 damage; healing -> Vitality +1/8 (halved when poisoned);
casting -> Intelligence +1/8 mana used, Magic +1/4; stamina used -> Vitality +1/8; mana regenerates 1 point / 5 h; event victories raise Intelligence by 3x score (10x network); overload (excess weight clamped to 384..1536) costs excess/128 stamina and gives Strength +2;
swimming without the amulet: -51 stamina, Vitality +1. Resting (12 h per night): stamina = (Agility+Vitality)/2 * nights * 8, health = (Strength + 2 Vitality)/3 * nights, mana = (Intelligence + 2 Magic)/3 * nights.
Skill check: threshold default random 100..500; skill value (+amulets) +/- bonus; base 400 (Agility, Defence, Magic, Stealth), 200 (Offence, Throwing, Swimming), else 100; stamina cost `threshold*3/(base*2) + 1` (not for Luck); luck bonus 0..50 for Magic, Climbing, Acrobatics,
Throwing, Stealth, Lock-picking, Pickpocket, Swimming; skill XP mechanics, per-skill update table (Offence: Str 20 Agi 12 Off 20; Defence: Agi 20 Int 6 Def 30; Stealth: Agi 20 Int 6 Ste 40; Climbing/Swimming: Str 20 Vit 15 skill 40; Acrobatics: Str 15 Agi 25 Vit 8 skill 40;
Throwing: Agi 30 Str 15 skill 40; Lock-picking: Agi 25 Int 10 skill 100; Pickpocket: Agi 25 Int 10 skill 60; Magic +20; Luck +30; others 40), skill values clamped 100..500 (some 550). Dagger throwing at the Dead Parrot Inn = Throwing check at 350, spell scroll = Magic check at 100.

## Cut content (**NEW**, for completeness)
~10 spells beyond the ~30 known (probably Glide, a "Dragon Frost" with a blue dragon head); spell ids: normal from 101500, paladin abilities from 101600, unknown attack-only spells from 101700 (multiplayer?); model 98 "Sparkles" (stone woman), roaches (we have the ROACH model, nUVs = 0), a blue dragon (loot 20-50 drachmas);
Wizard's Whirl minigame (sprites 143000-144005, whirlpool "lips" sprites, bkg.png); censored Nawar lines, disabled multiplayer (room 260 = multiplayer start room = Gnome Ann's bedroom).
