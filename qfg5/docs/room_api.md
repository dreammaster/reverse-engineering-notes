# Room DLL ⇄ engine interface

Every `WData\Rooms\RoomNNN.dll` exports one function:

```c
RoomObject *__cdecl Constructor(QGGame *game);     // game == QfG5.exe global g_game (0x568088)
```

Both directions of the contract go through vtables, so a port has to provide (a) a `QGGame` object whose vtable the
room code can call, and (b) the calling sequence the engine uses on the returned room object. Header:
[`src/qfg5_game_api.h`](../src/qfg5_game_api.h) (generated, see "Tools" below). Raw tables: `game_vtable.tsv`,
`room_slot_usage.tsv`, `room_field_usage.tsv`, `room_vtables.tsv`.

Calling convention for both vtables is MSVC `__thiscall`: `this` in ECX, arguments on the stack, callee pops.

## Engine → room: the room object  (**verified in all 65 DLLs**)

`Constructor` allocates the room object with the DLL's own heap (60 B – 1.6 KB; it differs per room), the object's
first dword is its vtable (14 slots), the second dword is the saved `QGGame *`. The DLL also keeps the engine pointer
in a global. The engine stores the returned pointer in `QGRoom+0x14` (`QGRoom_ctor`, 0x49ED20) and the current `QGRoom`
is at `g_app+0xBC`.

| Offset | Meaning | In how many DLLs |
|---|---|---|
| +0x00 | scalar deleting destructor | all |
| +0x04 | `GetObjectIds(int **table, int *bytes)`: returns `this+8` and `0xA0` – a 40-entry array of object ids | all (22-byte stub, identical) |
| +0x08 | `Init(restoring)` – builds the room (message trees, characters, scripts, regions). `QGRoom_ctor` passes 0, the saved-game loader (0x4616F0) 1; `retn 4` | all |
| +0x0C | `Cleanup()` – `~QGRoom` calls it; destroys the 40 tracked objects via `game->FindObject(id)` | all |
| +0x10, +0x14 | optional hooks (empty stubs in most rooms) | partly |
| +0x18 | view shown, 1 arg: `QGRoom_SetView` (0x49F4C0) calls it after switching views; the room puts up the graphics of what has changed there | partly |
| +0x1C | every frame (`QGRoom_Update`, 0x49F840) | partly |
| +0x20 | `OnEvent(type, data)` – engine caller `sub_4CB810` passes type `0x0F` | all |
| +0x24 | `(walker, id)` as the player crosses a script spot (`QGApp_RoomTrigger`); the walker is the player's second base, and rooms look before they act | partly |
| +0x28 … +0x34 | always empty | none |

`docs/room_vtables.tsv` has the per-DLL pattern (`R` = method body, `.` = empty stub).

Room `Init()` as seen in Room791 (sub_100017F0): `game->vtbl[0xC4](1000)`, `game->vtbl[0xC0](2,1000,1000)`, reads a
value from `game->config+0xD0` (0�100 thresholds at 25/50/75, so a percentage; difficulty?), then `game->vtbl[0x11C](791)`, `(792)`, `(199)` to load message trees
and stores the results in globals. Objects the room creates are tracked by id in its 40-slot table.

## Room → engine: the QGGame object (**vtable layout verified; slot semantics partly guessed**)

`g_game` is a 0x6A8 byte object created in `QGApp_Run` by `QGGame_ctor` (0x47B010), vtable `QGGame_vtbl` (0x50D718,
162 slots, 0x000–0x284). Its constructor copies pointers to the other engine singletons into the object:

| Field | Source global | What (confidence) |
|---|---|---|
| +0x54 | `g_app` | the QGApp (window, DirectX, `+0xBC` current QGRoom, `+0x144`…) |
| +0x58 | `g_config` | QGConfig (config / difficulty values, e.g. `+0xD0`) |
| +0x5C | `g_talkMgr` | `QGTalkMgr`: 0xCB8 bytes, conversation/caption UI, target of `Say` (see classes.md) |
| +0x60 | `g_inventory` (?) | 0x30-byte object (near `QGInventoryItem` code – inventory?) |
| +0x64 | `g_net` | 0xE4 bytes, multiplayer session (QGNet) |
| +0x68 | `g_fontMgr` (?) | 0x458 bytes |
| +0x6C | `g_sys_5687A0` | 0x1810 bytes, 37 virtual slots |
| +0x70 | `g_resMgr` | 0x24 bytes; resource/effect list head (+0x10) |
| +0x74 | `g_soundMgr` (?) | 0x80 bytes (sound, `4Cxxxx`) |
| +0x78 | `g_moviePlayer` (?) | `QG_PlayMovie` is called on it |
| +0x7C | `g_worldMgr` | 0x640 bytes (`QGWorldMgr`) |
| +0x84 | `g_navMgr` | 0x1020 bytes: regions, entry points, path finding |
| +0x88 | `g_sys_566540` | 0x50 bytes, reset on every room change |
| +0x80 | `QGHeroChar` | the hero character (0x448 bytes, owned by the `QGPlayer` at `g_app+0x144`); 210 accesses in 27 DLLs, `UseSkill` is slot +0x98 |
| +0x24 | *(set later)* | the current music `QGSound`, created by slot +0xC0 (StartMusic) and released by +0xC4 (StopMusic) |
| +0x690 | | current room number |

### The vtable is mostly factories

Of the 162 slots (`docs/game_vtable.tsv`): 15 allocate a `QGPage` (UI/dialog pages), 10 a `QGElement` (UI widgets),
13 a `QGEffect`, 5 a `QGScript`, one each `QGGraphic`, `QGFreeModel`, `QGMessageTree`, `QGTimer`; 15 `operator_new`
factories (characters, sounds, …); 17 thin forwarders into `g_navMgr` / other singletons; the rest are implementations.
The room code therefore never allocates engine objects itself – it asks `game->vtbl[slot](…)` and gets an object
whose own vtable it then calls (the object slots `+0x2C, +0x40, +0x44, +0x48` etc. are visible in the survey under the
`E+nn` paths in `ida_engine_uses.py` output).

Rooms call **64** of the 162 slots. The ones that matter most (`room_slot_usage.tsv`, 65 DLLs, 11 of which the survey
could not follow, so counts are lower bounds):

| Slot | Name (confidence) | Calls | DLLs | Notes |
|---|---|---|---|---|
| +0x02C | `NewScript(arg)` (verified) | 296 | 28 | 0x3C-byte `QGScript` from `g_heap_QGScript` |
| +0x134 | `Say(tree, noun, verb, cond, …)` (guess) | 169 | 23 | 9 args; looks the line up in a `QGMessageTree` and plays it |
| +0x004 | `FindObject(id)` (verified) | 149 | 31 | world manager lookup by object id |
| +0x01C | `GetEntryPoint(entry, pos*, orient*, region*)` (verified) | 99 | 20 | nav manager |
| +0x0BC / +0x0B4 | `GetSound(id)` / `NewSound(a,b)` (guess) | 71 / 69 | 14 / 20 | sound manager |
| +0x11C | `NewMessageTree(id)` (verified) | 62 | 26 | `Init` loads trees for room id and neighbours |
| +0x0C0 / +0x0C4 | `StartMusic(track,a,b)` / `StopMusic(fadeMs)` (verified) | 61 / 30 | 22 | |
| +0x0DC, +0x0D4, +0x0D8 | `NewCharacter…` (verified creation, naming guess) | 38/25/24 | 7/12/12 | 0x620-byte character objects |
| +0x13C | `RunDialogPage` (verified forwarder) | 34 | 13 | → `sub_43C590` ("Dialog page interrupted talker(s)") |
| +0x184 | `SetRoomContext(a,b,c,d)` | 21 | 21 | called with zeros from `QGRoom_ctor` |
| +0x020 / +0x024 / +0x028 | `EnableRegion / DisableRegion / SetRegionFlag(index)` (verified) | 27 / 11 / 22 | | `g_navMgr` region table: stride 0x48 at +0x54, count at +0x50 |

Resource ids are `roomNumber*1000 + n` (see `QGRoom_ctor`, which preloads `QGEffect(200088…)` for room 200).

## What this means for the port

* The engine object and ~64 slots (plus the objects those slots return) must be implemented to run *any* room.
* Rooms are native code, but they need not be translated: the port interprets their x86 and answers their calls
  (`src/x86.cpp`, `src/roomvm.cpp`, `src/roomengine.cpp`; see room_trace.md "Running the room code without an x86
  processor").
* The classes behind the top factory slots (`QGScript`, `QGMessageTree`, `QGSound`, `QGCharacter`) are described in
  [`classes.md`](classes.md) (vtables named, step types in `script_step_types.tsv`).
* The next effort should be: (1) decode the target-object command codes (`PostCmd*` step types, `target->vtbl[0x70]`) and the
  `FindObject()` world-object class; name the remaining ~60 step types; (2) the same survey for `E+0x54` (`g_app`), `E+0x6C` and `E+0x74`; (3) decode the SPK payloads these objects load.

## Tools

* `tools/ida_engine_uses.py` (per room DLL): follows the engine pointer and writes `eu_<dll>.tsv`
* `tools/ida_room_vtable.py` (per room DLL): vtable of the returned room object → `rv_<dll>.tsv`
* `tools/aggregate_room_survey.py <dir>`: writes `docs/room_*.tsv`
* `tools/ida_gen_vtable_ann.py`: classifies the QGGame vtable → `annotations/21_game_vtable.tsv`, `docs/game_vtable.tsv`
* `tools/gen_game_api.py`: writes `src/qfg5_game_api.h`
* `tools/survey_rooms.py <script> <outdir>`: runs one of the survey scripts over all 65 DLLs (6 in parallel, about 5 min)
* `tools/ida_obj_uses.py` + `tools/aggregate_object_survey.py`: second-level survey (objects returned by factory slots) -> `room_object_usage.tsv`
* `tools/gen_class_ann.py`: names the class vtables -> `annotations/23_classes.tsv`, `src/qfg5_classes.h`; `tools/exec_cases.py`: `script_step_types.tsv`

## Rooms and the RGD walk data (decoded, see formats.md "RGD")

* `GetEntryPoint(entry, double3 *pos, double *orient, int *region)` (slot +0x1C, `sub_48AFE0`) indexes the RGD **entry-point table** of the current room set
  (`entry >= count` prints "... is greater than the number of entry points", negative prints "is negative"): `pos` = the 24-byte position record, `orient` = heading in radians, `region` = region index.
  Rooms pass small constants (0x1A, 0xB, 0x3 ...) - the same ids that `NewCharacterD4` uses to place characters through `g_navMgr`.
* `EnableRegion(i)` / `DisableRegion(i)` / `SetRegionFlag(i)` (slots +0x20/+0x24/+0x28) and the QGScript steps `SetRegionState` flip bits of the **flags word of region `i`** (72-byte record, +0x40):
  bit 0 enabled, 0x1000 temporary flag. The room traces show scripts enabling regions that the RGD stores as disabled (39 of 56 calls; 0x241, 0x573-0x575 in room 210, 0x34-0x36 ...), so a room starts with only its base walk mesh and
  quest scripts open or close doors and areas by region index.
* Region indices are plain table indices (`< RgdFile::numRegions`), so a port can run these calls against `RgdFile::regions[i].flags` directly; `rgd_find_region` + the neighbour links give the point-in-mesh and adjacency
  queries the path finder (`sub_4850D0`'s neighbours `sub_488500` / `sub_488B30`, which skip regions whose bit 1 is set and that are in the link list at nav `+0x38/+0x3C`) is built on.

### `Nav` (src/nav.h, src/nav.cpp) - the port of `g_navMgr`

`Nav::load(rgd)` builds the room's navigation state from the RGD (`rgd.h`): `getEntryPoint` (slot +0x1C), `enableRegion` / `disableRegion` / `setRegionFlag` (slots +0x20/+0x24/+0x28, exact flag semantics of the original code),
`findRegion(x, y, z, maxStep)` (enabled regions only, highest floor not above `z + maxStep`), `neighbour`, and `findPath` (A* over the region adjacency graph through enabled regions, waypoints at the midpoints of the crossed
edges). `navtest CDN.SPK [rgdId [entryA entryB]]` exercises it. Findings:
* Most entry points sit in regions that are **disabled** (63 of 69 entry regions in set 200 have bit 0 clear), and this does *not* change in `Init`: applying the `EnableRegion`/`DisableRegion` calls the
  traces recorded for the 30 rooms that finish `Init()`, still only 0-10 of the 15-73 entry points per room are in an enabled region (all 65 rooms: a few percent). So disabled regions are not "floors a script opens later"
  but zones the player's walk logic treats as closed (NPC stand positions, arrival spots, trigger/doorway areas); scripts enable a few of them for quest events (the 56 traced `EnableRegion` calls).
* The engine's own use (`sub_48B450` at 0x48CFC3, a loop over a region list): a region **passes** if bit 0 is set **or** the temporary bit 0x1000 is set (`SetRegionFlag`), otherwise the check fails - i.e. bit 0 = open,
  0x1000 = "open for now" override. `Nav::findRegion` / `findPath` therefore use only enabled regions; entry-point lookup (`getEntryPoint`) is independent of flags.
* With all regions enabled (`ENABLE_ALL=1`), 2501 of 2628 entry points (all 111 sets) lie in a region and 2142 are reachable from entry 0 (room 200: 66 of 69). The unreachable ones in room 200 (entries 1 and 4, and
  one on a raised platform) are **isolated regions without any neighbour link** (a connected-component count over the adjacency graph gives 1180 of 1192 regions in one component and 11 singletons) - doorway/exit pads that
  are entered by script, not by walking.
* Room 200's `Init` traces to the end and makes no `EnableRegion`/`DisableRegion` call, so its regions change through QGScript
  `SetRegionState` steps or other rooms' code.

### Correction: region flag bit 0 CLOSES a region (verified with `navtrace`, 2026-12)
The earlier reading "bit 0 = enabled" was inverted. The original `FindRegion`, `PathTo` and `StraightPathTo` (sub_48A500) skip regions whose flag word has **bit 0 set** (and 0x1000), and with the original RGD flags the engine
finds paths between all 870 hub pairs of set 200; forcing bit 0 on every region makes every region-crossing walk fail. So: bit 0 clear = walkable (all entry points, hubs, normal floor), bit 0 set = closed (990 of 1192 regions in set 200,
flag value 0x61/0x51: blockers/scenery volumes that scripts can toggle), `EnableRegion` sets bit 0 (closes), `DisableRegion` clears it (opens), 0x1000 = temporary override that also removes a region from walking.
`Nav` now uses `FLAG_CLOSED`, `regionOpen`, `openAll` (OPEN_ALL=1 in navtest); the "entries are in disabled regions" puzzle above is just this. With default flags 2415 of 2628 entry points lie in open regions and 2317 are reachable from entry 0.
Edges can have 2-3 neighbour regions (801 of ~110k edges); `RgdRegion::neighbours` holds them all.
