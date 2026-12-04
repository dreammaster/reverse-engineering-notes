# Engine classes behind the top QGGame slots

Second-level survey: for every object a room DLL obtains from a `QGGame` factory slot, which of *its* vtable slots and
fields the room uses (`tools/ida_obj_uses.py` per DLL, `tools/survey_rooms.py` runs all 65, aggregated into
[`room_object_usage.tsv`](room_object_usage.tsv) by `tools/aggregate_object_survey.py`). Names and vtables are applied
by `tools/gen_class_ann.py` (`annotations/23_classes.tsv`) and exported to [`src/qfg5_classes.h`](../src/qfg5_classes.h).
`(?)` marks unverified names.

| Game slot | Object | Class | Room uses of the object's slots |
|---|---|---|---|
| +0x2C `NewScript(n)` | 0x3C bytes, vtbl 0x50F0E0, 135 slots | **QGScript** | +0xD0 (182 uses), +0x28 (146), +0x3C (46), +0x08 (42), +0x54, +0x1F8, +0x118, +0x13C … |
| +0xB4 `NewSound(a,b)` | 0x28 bytes, vtbl 0x50F468, 23 slots | **QGSound** | +0x48 (66), +0x2C (60), +0x44 (45), +0x40 (31), +0x00 (14), +0x58 (14); also reads `impl+0x4A` directly (50×) |
| +0x11C `NewMessageTree(id)` | vtbl 0x510BE8, 3 slots | **QGMessageTree** | +0x04 (65), +0x00 (60) |
| +0x04 `FindObject(id)` | various | world objects | +0x3C (35), +0xE8, +0x38; fields +0xE0, +0x334, +0x33C, +0x50, +0x10 |
| +0xD4/+0xD8/+0xDC `NewCharacter` | 0x620 bytes, vtbl 0x508C58 | **QGCharacter** | +0x3C (19), +0xE8, +0x38; fields +0x2EC, +0x33C, +0x10 |

## G2Node – common base

`QGScript`, `QGSound` and `QGCharacter` start with the same header: `+0 vtbl`, `+4 prev`, `+8 next`, `+0xC owner`
(owner = list header with `+4 head`, `+8 tail`). Vtable slot 1 (`sub_45EC00`, `G2Node_Unlink`) removes the node from its
list. The list of *active scripts* is at `g_app+0x158` (QGScript_Start appends to it).

## QGScript / QGScriptAtom – the room script engine

A `QGScript` is a list of up to `n` **atoms** (0x78 bytes each, array at `+0x28`, capacity `+0x30`, count `+0x34`).
Atoms are timed commands; `QGScript_Update` (slot +0x24) fires every due atom and then calls the **callback** installed
with `SetCallback` (slot +0x28, the most used slot after +0xD0): a plain function pointer
`int (*)(QGScriptAtom *)` that lives in the room DLL, so room logic is a state machine driven by script callbacks.

* Slot +0x3C `AddAtom(time, delay, type, p48, p50, p58, p68, p70)` creates an atom; the other ~120 slots are thin
  typed helpers that call it with a constant `type` (0x00..0x62) – see [`script_step_types.tsv`](script_step_types.tsv),
  which also lists, per type, what `QGScriptAtom_Execute` (0x4B9910, a 99 case switch) touches.
* Verified: type 0x31 (slot +0xD0, `LockControls`) increments the input-lock counter at `*(g_app+0x144)+0x58C`
  and type 0x32 (+0xD4, `UnlockControls`) decrements it. Rooms bracket every cutscene with them.
* `QGScriptAtom_Cancel` (0x4BB8A0) undoes an atom that never ran (input locks, objects it created).
* Field `+0x08` of an atom is the remaining time; `0x80000000` means finished and `0x88/0x90/0x98/0xA0/0xA8/0xB0/0xC0/0xE0..`
  select special timing modes in `QGScript_Update`.

## QGMessageTree – dialog text index (.QGM)

A binary search tree. Node = 0x2E4 bytes, left child `+0x2DC`, right child `+0x2E0`, key = four shorts
`(noun, verb, cond, seq)` (compared by `sub_4D6460`), value at `+0x2D8`. `+0xC` is the selection mode (0 = sequential
wrapping to 0, 1 = sequential wrapping to 1, 2 = random), `+0xE` the entry count, `+0x2C8` the current index.
`GetValue(noun, verb, cond, seq)` (slot +4) returns the value, `NextIndex(noun, verb, cond, short *mode)` (slot +8)
advances/picks the sub-message. This is what `QGGame_Say` (+0x134) uses to look up conversation lines.

## QGSound

0x28 bytes: G2Node base, `+0x1C` pointer to an *impl* (0x200 bytes via `sub_4BEE00`, or 0x174 via `sub_4BED10`; DirectSound
buffer wrapper) whose byte `+0x4A` is the playing flag – rooms test it directly. Most slots forward to the impl:
+0x2C `Load` (reads the resource through `QGFile`), +0x34 `Play`, +0x40 `SetLoop` (?), +0x44 `SetPosition` (?),
+0x48 `FadeTo(double, int, bool)` (?), +0x14 `IsPlaying`.

## QGCharacter and the state log

`QGCharacter` (0x620 bytes, ctor `sub_42DFC0`) setters in slots +0x2C..+0x64 do not change anything locally first:
each posts `(objectId = this+0x24, cmd, size, payload)` to `g_sys_5684BC` (`QGStateLog_Post`, `sub_4963C0`) which
builds a record `{short room (g_app+0xBC)->+8, short obj, short cmd, short len, data[]}` and queues it. So
`g_sys_5684BC` is a **state-change log** (savegame/replay or multiplayer sync - `Sierra Network` is in the exe;
purpose not yet verified). Commands seen: 0x0A, 0x0C..0x10, 0x12..0x14, 0x1A, 0x1C.

## Objects whose class is still open

* `g_app+0x144`: 0x5B0 byte object (ctor `sub_4AFA30`, base `sub_4AB280`); `+0x58C`/`+0x590` are input-lock counters;
  game+0x80 is derived from it in `sub_4305C0`. Probably the player/hero; named `QGHero_ctor (?)`.
* `g_sys_567394` (0xCB8 bytes, vtbl 0x50AC68, 13 slots) – target of the `Say`-style slots; role not yet pinned down.
* Second-level objects in `room_object_usage.tsv` such as `RB4+1C`, `R138`, `R14`, `R118+144`.
