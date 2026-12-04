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
* [`script_step_types.tsv`](script_step_types.tsv) names the types verified so far (helper names in the asm are
  `QGScript_<Name>`; source of truth `tools/script_types.py`). Execution model of `QGScriptAtom_Execute`: each case either
  acts directly or builds a *command* `{code, params}` and posts it to the target object (`target->vtbl[0x70](&cmd, 0)`,
  completion handler `sub_4BB630` stored in `target+0x318/+0x31C`) and returns status `0xB0000000` (pending) until that
  handler finishes the atom. Direct cases: `Say` (0x28, calls `QGGame_Say`), `CallFn1/CallFn2` (0x37/0x38: **call a function
  pointer in the room DLL**, 1 = done), `SetFlag/ClearFlag/ToggleFlag` (0x3D-0x3F), `SetVar` (0x40), `SetRegionState`
  (0x5E, navMgr), `GameLock` (0x33), `LockControls/UnlockControls` (0x31/0x32), `NewCharacter` (0x49/0x4A), `ShowDialogPage` (0x47).
  Only about 12 helper slots are used by rooms (see `room_object_usage.tsv`); the other helpers are used by the engine itself.
* **Story flags**: `SetFlag` etc. show that flag *n* is bit `n & 31` of the dword at `g_game + 0x90 + (n >> 5) * 4`.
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
each posts `(objectId = this+0x24, cmd, size, payload)` to `g_stateLog` (`QGStateLog_Post`, `sub_4963C0`) which
builds a record `{short room (g_app+0xBC)->+8, short obj, short cmd, short len, data[]}` and queues it. So
`g_stateLog` is a **state-change log** (savegame/replay or multiplayer sync - `Sierra Network` is in the exe;
purpose not yet verified). Commands seen: 0x0A, 0x0C..0x10, 0x12..0x14, 0x1A, 0x1C.

## QGTalkMgr (`g_talkMgr`, QGGame+0x5C) - the target of `Say`

0xCB8 bytes, vtbl 0x50AC68 (13 slots), ctor `sub_46F180`. It is the **conversation/caption UI**: a set of `QGGraphic` panels
(`+0xC..+0x28`, caption area 0x1A0 pixels high), lists of active nodes (`+0x9C`, `+0xA8`, `+0xB4`), the *current message
node* (`+0xA48`) and *speaker* (`+0xA4C`), and a table of **9 talkers** at `+0xC7C` (current index `+0xCA0`).

`QGGame_Say` (slot +0x134) is a wrapper: `g_talkMgr->sub_471FB0()` then `QGGame_SayImpl` (0x47DC40), which finds the
node in the `QGMessageTree` (noun/verb/cond/seq), maps the speaker code letters `F..I` (0x46..0x49), stores node and
speaker in the manager, shows the line (`Reset` slot +0x00, `Show` slot +0x04, `ShowText` slot +0x14) and starts the
voice-over `QGSound`. `ShowText(text, double rgb[3])` measures the string with the font manager (`g_fontMgr`,
QGGame+0x68, 0x458 bytes), centres the rectangle at `+0xF8..+0x104` and keeps the text at `+0x548`.
Slots +0x24/+0x28/+0x2C: find talker slot / current talker / clear current talker. This matches the engine's own message
"Dialog page interrupted talker(s)" (`RunDialogPage`, +0x13C).

## QGPlayer and QGHeroChar (the hero)

* `g_app+0x144` is a **QGPlayer** (0x5B0 bytes, ctor `QGPlayer_ctor` 0x4AFA30, base `sub_4AB280`): input-lock counters
  `+0x58C/+0x590` (what `QGScript_LockControls` bumps), the hero's name at `+0xC0`, and at `+0x588` the character object.
  Its secondary vtable (at `+0x10`) slot +0xD8 simply returns that object.
* **`QGGame+0x80`** (the field rooms use most: 210 accesses in 27 DLLs) is that object, a **QGHeroChar**
  (0x448 bytes, ctor `sub_4C2D90`, vtbl 0x50A420, 57 slots; set in `sub_4305C0`). Room usage
  ([`room_engine_subobjects.tsv`](room_engine_subobjects.tsv), path `E+80`): slots +0x98 (65), +0x68 (43), +0x94 (29), +0x80 (23),
  +0x90 (18), +0xC0 (9).
  * **+0x98 `UseSkill(id)`** (verified): looks `id` up in the 0x10-byte-stride table `g_skillTable` (0x50F510), uses a game
    flag bit (`g_game+0x90` bitfield) to detect first use, adds the table's points to the running skill total at `+0x3A0`
    (capped at 1000), calls slot +0x78 and plays a sound. This is QfG's "learn by doing" mechanic. +0xC0 wraps it and
    notifies the state log.
  * +0x80 allocates a `QGInventoryItem` and appends it to `g_inventory` (QGGame+0x60) - probably `AddInventoryItem`.
  * +0x68 is a 16-case random-roll routine on another object (combat/stat check?), not decoded yet.
  * +0x8C/+0x90/+0x94 are tiny base-class (`QGActor`, ctor `sub_4C1E40`) predicates over the state word at `+0x160`.

## Objects whose class is still open

* `FindObject()` results (`R4` in `room_object_usage.tsv`): slot +0x3C (35 uses), fields +0xE0, +0x334, +0x33C.
* `QGGame+0x54` (`g_app`), `+0x6C` (`g_sys_5687A0`, 0x1810 bytes, 37 slots) and `+0x74` (`g_soundMgr`) sub-objects used by rooms
  (see `room_engine_subobjects.tsv`).
* `QGGame+0x24` (the effect object created by slot +0xC0).
